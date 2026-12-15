# DeadlineGuard: a cockpit value that knows when it can no longer be trusted

## Inspiration

A driver plans the next charging stop around the range on the dashboard. When the software behind that number hangs, crashes or restarts, most displays keep showing the last value. A frozen number looks exactly like a correct one. Functional-safety thinking says a value you cannot vouch for should not be shown at all.

## What it does

DeadlineGuard is a pattern and a working reference on QNX OS 8.0. A range service and a cockpit talk over QNX message passing. The cockpit shows **"Range unavailable"** within a fixed bound (300 ms age limit plus one 20 ms display tick) whenever the reading cannot be vouched for, and brings the range back only from a reading taken after the fault. A restarted service that replays an old number is rejected.

## How we built it

- **QNX message passing:** raw `ChannelCreate()`, `ConnectAttach()` with `_NTO_SIDE_CHANNEL`, `MsgSend()` / `MsgReceive()` / `MsgReply()`.
- **Kernel deadlines:** `TimerTimeout(_NTO_TIMEOUT_SEND | _NTO_TIMEOUT_REPLY)` armed immediately before every `MsgSend()`.
- **Separation of concerns:** a `SCHED_FIFO` display thread that never touches messaging, so it flips on time even when the requester is stuck in the kernel.
- **A tiny, testable core:** the freshness rules are pure C with host unit tests; the QNX code is a thin layer around them.
- **Fault injection:** flags make the service stall before receive, stall before reply, exit mid-request, or replay stale data. `run_cases.sh` runs seven cases on the target and records `pidin` snapshots of the blocked threads as evidence.

## The QNX-specific insight

With `_NTO_CHF_UNBLOCK`, which careful servers use, a client timeout does not free a REPLY-blocked client. Many designs quietly assume it does. Our case T4 shows the display flipping to "Range unavailable" while the requester is still blocked in the kernel. On QNX OS 8.0 the display flipped 318.0 ms after the last good sample with `requester_blocked=1`, `pidin` showed the cockpit thread REPLY-blocked, and the server logged the unblock pulse (`results/summary.md`, T4).

## Who needs this

QNX already runs in more than 275 million vehicles ([QNX, Dec 2025](https://www.accessnewswire.com/newsroom/en/electronics-and-engineering/qnx-embedded-technology-now-powering-more-than-275-million-vehicles-on-1117036)), and the instrument cluster and digital cockpit are where its software meets the driver. Every value there (range, state of charge, speed, a driver-assist warning) comes from a service that can stall, crash or restart. The teams who build those cockpits, at carmakers and their software suppliers, already have to show that a frozen or replayed value is caught: functional-safety work under ISO 26262 and end-to-end protection schemes both treat a stale signal as a fault to detect, not a number to keep showing.

DeadlineGuard gives those teams a small, reusable piece for that job on QNX 8.0: a pure-C freshness guard (`src/dg_guard.c`, about 120 lines, host-tested) plus a reference client that shows how to keep it on time with QNX's own kernel tools. The same three rules apply to any driver-facing value, not only range.

## Where to look (files, functions, output)

| What | Where |
|---|---|
| Freshness rules, no OS calls | `src/dg_guard.c`: `dg_guard_on_reply()`, `dg_guard_tick()` |
| Kernel deadline before every request | `src/dg_cockpit.c`: requester thread, `TimerTimeout()` then `MsgSend()` |
| Display that never waits on messaging | `src/dg_cockpit.c`: `display()` thread at `SCHED_FIFO` 20 |
| Service with fault injection, unblock pulses, `MsgInfo()` check | `src/dg_range_srv.c` |
| Seven cases on the target with PASS/FAIL and `pidin` snapshots | `scripts/run_cases.sh`, output in `results/summary.md` (25 of 25 pass) |
| Host unit tests mirroring every case | `tests/test_guard.c` (`make test`) |
| Step-by-step codelab | `docs/CODELAB.md` |

## Challenges

`TimerTimeout()` is one-shot and cleared by any intervening kernel call, so its placement matters. Receive IDs are reused, so the server checks `MsgInfo()` for `_NTO_MI_UNBLOCK_REQ` before failing a request on an unblock pulse. Output is printed after releasing the lock, so a slow terminal cannot delay the safety flip.

## Accomplishments

All 25 checks in the seven cases pass on QNX OS 8.0 in QEMU (x86_64). Detection times measured on target: 309.5 ms (SEND stall), 314.0 ms (REPLY stall), 318.0 ms (requester still blocked in the kernel), all inside the configured 300 ms age limit plus one 20 ms tick, and 115.2 ms when the service died. After a restart the cockpit reconnected and restored the range only from a fresh reading; replayed old readings were rejected as too old or as pre-outage.

## What we learned

How QNX's SEND and REPLY blocked states behave under timeouts, and that the honest display has to be designed independently of the messaging path.

## What's next

`name_attach()` discovery, rejecting readings older than the current service instance, QNX Screen rendering, and applying the guard to other driver-facing values.

## Built with

QNX OS 8.0, QNX SDP 8.0 (`qcc`), QEMU via `mkqnximage`, C11, POSIX threads.

**Repo:** https://github.com/aizoya/deadlineguard · **Codelab:** docs/CODELAB.md · **License:** Apache-2.0
