# DeadlineGuard: a cockpit value that knows when it can no longer be trusted

*Draft for the QNX Global Hackathon 2026 submission form. Replace the bracketed parts after the on-target run.*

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

With `_NTO_CHF_UNBLOCK`, which careful servers use, a client timeout does not free a REPLY-blocked client. Many designs quietly assume it does. Our case T4 shows the display flipping to "Range unavailable" while the requester is still blocked in the kernel. [Observed on target: fill in from results/summary.md.]

## Challenges

`TimerTimeout()` is one-shot and cleared by any intervening kernel call, so its placement matters. Receive IDs are reused, so the server checks `MsgInfo()` for `_NTO_MI_UNBLOCK_REQ` before failing a request on an unblock pulse. Output is printed after releasing the lock, so a slow terminal cannot delay the safety flip.

## Accomplishments

[Fill in from the on-target run: number of cases passing, measured detection time.]

## What we learned

How QNX's SEND and REPLY blocked states behave under timeouts, and that the honest display has to be designed independently of the messaging path.

## What's next

`name_attach()` discovery, rejecting readings older than the current service instance, QNX Screen rendering, and applying the guard to other driver-facing values.

## Built with

QNX OS 8.0, QNX SDP 8.0 (`qcc`), QEMU via `mkqnximage`, C11, POSIX threads.

**Repo:** [public repo link] · **Codelab:** docs/CODELAB.md · **License:** Apache-2.0
