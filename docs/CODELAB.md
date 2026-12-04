# Codelab: a cockpit value that knows when it is stale, on QNX OS 8.0

**What you build:** two QNX processes. A range service answers requests over a QNX channel. A cockpit shows the range and replaces it with "Range unavailable" within a fixed deadline when the service stalls, dies or restarts with old data.

**What you learn:**

- QNX synchronous message passing: `ChannelCreate()`, `ConnectAttach()`, `MsgSend()`, `MsgReceive()`, `MsgReply()`
- kernel timeouts on a blocking call with `TimerTimeout()`, and why it must be armed right before the call
- the SEND-blocked and REPLY-blocked states, seen live with `pidin`
- what `_NTO_CHF_UNBLOCK` changes, and how to keep a display honest even when a client cannot leave the kernel
- a freshness rule that stops a restarted service from bringing back a pre-outage number

**Time:** about 45 minutes. **You need:** a Linux (or Windows) host with QNX SDP 8.0 installed (the free non-commercial license from [qnx.com/getqnx](https://www.qnx.com/getqnx)), QEMU, and this repository.

---

## 1. Check the logic on your host (5 min)

The freshness rules have no OS dependency, so they run anywhere:

```sh
make test
```

You should see `all guard tests passed`. Open `include/dg_guard.h`: the three rules are written at the top.

1. Show a value only while the reading is younger than the age limit.
2. Accept a reply only if it echoes the outstanding request's sequence number.
3. After a loss, accept only a reading taken after the loss was detected.

## 2. Build for QNX OS 8.0 (5 min)

```sh
source ~/qnx800/qnxsdp-env.sh
make qnx
file build/dg_cockpit        # ELF 64-bit, x86-64, for QNX
```

## 3. Boot a QNX target in QEMU (5 min)

```sh
mkdir -p ~/qnxvm && cd ~/qnxvm
mkqnximage --type=qemu --arch=x86_64 --ssh-ident=$HOME/.ssh/id_ed25519.pub --run=-h
mkqnximage --getip
```

Copy the binaries over (replace `<ip>`):

```sh
cd -   # back to the repo
ssh root@<ip> mkdir -p /data/dg
scp build/dg_range_srv build/dg_cockpit scripts/run_cases.sh root@<ip>:/data/dg/
```

## 4. Watch it work (5 min)

Open two ssh sessions to the target as root (a public channel needs the `PROCMGR_AID_PUBLIC_CHANNEL` ability).

```sh
# terminal 1
cd /data/dg && ./dg_range_srv
# terminal 2
cd /data/dg && ./dg_cockpit --tui
```

The panel shows a live range with an age bar that never gets near the limit.

## 5. Make the service hang (10 min)

Stop the service with Ctrl-C and restart it with a 2-second stall between receiving and replying, starting at request 30:

```sh
./dg_range_srv --post-recv-ms 2000 --stall-after 30 --stall-every 50
```

In the cockpit, the range turns red: **RANGE UNAVAILABLE, cause: timeout**. In a third terminal:

```sh
pidin -p dg_cockpit
```

Look for a thread in the **REPLY** state: the requester is blocked inside `MsgSend()` until the kernel timeout frees it with `ETIMEDOUT`. When the server finally calls `MsgReply()`, its log shows `late_reply ... No such process`: the kernel refuses to deliver a reply nobody is waiting for.

**Why `TimerTimeout()` is armed right before `MsgSend()`:** the timeout is one-shot and any other kernel call clears it. See `src/dg_cockpit.c`, the block that starts with `SIGEV_UNBLOCK_INIT`.

## 6. The hard case: `_NTO_CHF_UNBLOCK` (10 min)

Well-behaved QNX servers create their channel with `_NTO_CHF_UNBLOCK`. Then a client timeout does **not** free a REPLY-blocked client; the server only gets an unblock pulse and decides.

```sh
./dg_range_srv --unblock --post-recv-ms 2000 --stall-after 30 --stall-every 50
```

This time the requester stays stuck in the kernel for the full 2 seconds, yet the cockpit still flips to **cause: age** within 320 ms. That is the point of the design: the display thread runs at `SCHED_FIFO` priority 20, never calls `MsgSend()`, and only ages the last accepted reading. When the late reply finally arrives, the guard rejects it as too old.

## 7. Crash and restart with old data (5 min)

```sh
./dg_range_srv &          # note the pid
kill -9 <pid>
./dg_range_srv --replay-stale
```

The restarted service replays its predecessor's last reading as if it were current. The cockpit rejects it (`reject_too_old`, or `reject_pre_outage` if you run it with `--max-age-ms 5000`) and stays on "Range unavailable": rule 3 in action.

## 8. Run the full scripted suite

```sh
./run_cases.sh
cat results/summary.md
```

Every case T0 to T6p writes its logs and `pidin` snapshots under `results/` and gets a PASS or FAIL line. Or do steps 2 to 8 in one go from the host with `./scripts/qemu_run.sh`.

## Where to take it next

- Replace the address file with `name_attach()`, and check `instance_ns` so a service that re-stamps old data is caught too.
- Drive a real display through QNX Screen instead of the ANSI panel.
- Apply the same guard to any value a driver acts on: speed limit, battery temperature, tyre pressure.
