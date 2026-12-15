# AIZOYA DeadlineGuard

**A cockpit value that knows when it can no longer be trusted, built on QNX OS 8.0 message passing.**

QNX Global Hackathon 2026 · Automotive & Mobility track

An EV range readout is safety-relevant: a driver plans the next charge around it. If the service that computes it hangs, crashes or restarts with old data, most dashboards keep showing the last number. DeadlineGuard shows **"Range unavailable"** within a fixed deadline instead, and brings the range back only from a reading taken after the fault.

| | |
|---|---|
| **QNX version** | QNX OS 8.0 (QNX SDP 8.0) |
| **Target** | x86_64 QEMU image from `mkqnximage --type=qemu` (other QNX 8.0 targets, such as aarch64le, should work but are untested) |
| **Toolchain** | `qcc -Vgcc_ntox86_64` from QNX SDP 8.0 |
| **Data** | Synthetic EV range only. No vehicle or personal data. |
| **License** | Apache-2.0 |

## How it works

Two QNX processes talk over a raw channel:

- **`dg_range_srv`** owns the range reading. It answers `MsgSend()` requests with the value, the sequence number it is answering, and the `CLOCK_MONOTONIC` time the reading was taken. Fault flags make it stall, exit or replay old data on demand.
- **`dg_cockpit`** shows the range. It has two threads:
  - a **requester** that arms a one-shot kernel timeout with `TimerTimeout(_NTO_TIMEOUT_SEND | _NTO_TIMEOUT_REPLY)` immediately before every `MsgSend()`, and reconnects with `ConnectAttach()` when the service dies;
  - a **display** thread at `SCHED_FIFO` priority 20 that ages the last accepted reading every 20 ms. It flips to "Range unavailable" on its own, so the display never depends on a blocked `MsgSend()` returning.

The freshness rules live in one small, OS-free C file (`src/dg_guard.c`) that is unit-tested on the host:

1. Show a value only while the reading is younger than the age limit (300 ms by default).
2. Accept a reply only if it echoes the sequence number of the request that is outstanding.
3. After a loss, restore the value only from a reading taken after the loss was detected, so a restarted service cannot bring back a pre-outage number.

## The QNX behaviour it is built around

| Case | Fault | What QNX 8.0 does (per the C Library Reference) | What the driver sees |
|---|---|---|---|
| T0 | none | replies in well under the deadline | live range |
| T1 | service stalls before `MsgReceive()` | `MsgSend()` fails `ETIMEDOUT` while SEND-blocked | "Range unavailable", then recovery |
| T2 | service stalls between receive and reply | `MsgSend()` fails `ETIMEDOUT` while REPLY-blocked | "Range unavailable", then recovery |
| T3 | the stalled service replies late | `MsgReply()` fails `ESRCH`; the late reading never reaches the cockpit | nothing stale is shown |
| T4 | as T2, channel created with `_NTO_CHF_UNBLOCK` | the timeout becomes an unblock pulse; the client stays REPLY-blocked until the server answers | display flips by age **while the requester is still blocked in the kernel**; the late reply is rejected as too old |
| T5 | service exits mid-request | `MsgSend()` fails `ESRCH`; a second send on the dead connection is recorded (doc says `EBADF` for a coid no longer connected) | "Range unavailable" |
| T6 | controlled restart | `ConnectAttach()` to the new channel | range returns from a fresh reading |
| T6n | restart that replays a cached reading | replies arrive normally | rejected (too old for the 300 ms limit) |
| T6p | as T6n with a 5 s age limit | replies arrive normally | rejected by rule 3 alone: the reading predates the loss |

**The bound.** A stale value disappears no later than the age limit plus one display tick after the reading was taken (300 + 20 ms by default). The display thread copies the state under a short priority-inheriting mutex and prints only after releasing it, so a slow terminal cannot hold up the flip or the requester.

T4 answers the strongest objection a QNX engineer would raise: a well-behaved server sets `_NTO_CHF_UNBLOCK`, and then a client timeout does not free the client. DeadlineGuard's display does not need it to.

## Run it

Host checks (any Linux or macOS with a C compiler):

```sh
make test        # freshness-guard unit tests, T0-T6p replayed with fixed timestamps
make check-qnx   # type-checks the QNX sources against the documented 8.0 signatures
```

On QNX OS 8.0 (Linux development host with QNX SDP 8.0):

```sh
source ~/qnx800/qnxsdp-env.sh
./scripts/qemu_run.sh     # build with qcc, boot QEMU, run T0-T6p, copy evidence to results/
```

Or by hand on any QNX 8.0 target:

```sh
make qnx
scp build/dg_range_srv build/dg_cockpit scripts/run_cases.sh root@<target>:/data/dg/
ssh root@<target>
cd /data/dg
# run as root: a public channel needs the PROCMGR_AID_PUBLIC_CHANNEL ability
./dg_range_srv &            # terminal 1
./dg_cockpit --tui          # terminal 2: full-screen cockpit panel
./run_cases.sh              # or the scripted cases with a PASS/FAIL table
```

The on-target evidence (logs with monotonic timestamps, `pidin` snapshots of the blocked threads, `results/summary.md`) is written by the run itself. See [docs/CODELAB.md](docs/CODELAB.md) for the step-by-step codelab.

## Status

- Host unit tests (gcc, clang, gcc with ASan and UBSan) and the QNX type check pass locally and in GitHub Actions CI.
- An independent review compared the kernel calls with the QNX 8.0 C Library Reference; its fixes are in.
- **On target: all 25 checks pass on QNX OS 8.0** (x86_64 QEMU image from `mkqnximage`, run Dec 15, 2026 at commit `e3ca25e`). The raw evidence is in [`results/`](results/): [`summary.md`](results/summary.md), per-case `cockpit.log` and `srv.log`, `pidin` snapshots and [`host.txt`](results/host.txt).
- Measured time from the last good sample to "Range unavailable": 309.5 ms after a SEND stall (T1), 314.0 ms after a REPLY stall (T2), 318.0 ms while the requester was still REPLY-blocked in the kernel (T4), all inside the configured 300 ms age limit plus one 20 ms display tick (observed in these runs, not a production timing guarantee); 115.2 ms when the service died (T5).
- One note on the table: for T2's "display flipped" row, the summary quotes the first matching line, which is the start-up flip. The flip caused by the stall is line 17 of `results/T2/cockpit.log` (`cause=timeout detect_ms_after_sample=314.0`).

## Limits

- The guard trusts the service's own timestamp. A faulty service that re-stamps old data as new would pass; the `instance_ns` field is sent so a later version can reject readings older than the current service instance.
- The address file in `/tmp` is for a demo. A production build would use `name_attach()` or a protected path.
- Tests on the host cover the freshness rules; the two-thread timing is covered only by the on-target cases.

## Repository map

```
include/dg_proto.h       wire format
include/dg_guard.h       freshness rules (API)
src/dg_guard.c           freshness rules (pure C, host-tested)
src/dg_range_srv.c       QNX range service with fault injection
src/dg_cockpit.c         QNX cockpit: requester + high-priority display thread
tests/test_guard.c       host unit tests mirroring T0-T6p
scripts/run_cases.sh     on-target cases T0-T6p with PASS/FAIL summary
scripts/qemu_run.sh      host script: build, boot QEMU, run, collect evidence
tools/qnx_stub/          host-only header for the type check (not used on target)
docs/CODELAB.md          codelab
```

## References

- [MsgSend()](https://qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/m/msgsend.html), [MsgReply()](https://qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/m/msgreply.html), [MsgReceive()](https://qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/m/msgreceive.html), [MsgError()](https://qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/m/msgerror.html)
- [TimerTimeout()](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/t/timertimeout.html), [ChannelCreate()](https://qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/c/channelcreate.html), [ConnectAttach()](https://qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/c/connectattach.html), [_pulse](https://qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/p/_pulse.html)
- [mkqnximage](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.utilities/topic/m/mkqnximage.html)

© 2026 AIZOYA. Apache-2.0.
