# Demo video script (target 2:40, hard limit under 3:00)

Voiced narration, quiet instrumental music well under the voice (a royalty-free track we have the right to use; the rules bar copyrighted music without permission), 1080p screen capture of the QNX target in QEMU. Thumbnail: `submission/thumbnail.png` (1280x720, AIZOYA logo and brand navy/blue/gold, green range vs red "UNAVAILABLE").

| Time | Screen | Narration |
|---|---|---|
| 0:00-0:15 | Title card, then the green cockpit panel | "A driver plans the next charge around this number. But what if the software behind it just froze? This is DeadlineGuard, running on QNX OS 8.0." |
| 0:15-0:35 | `uname -a` on the target, then both processes starting | "Two QNX processes. A range service, and a cockpit that asks it for the range over QNX message passing, with a kernel deadline on every request." |
| 0:35-1:05 | Restart service with `--post-recv-ms 2000`; panel turns red; `pidin` shows REPLY | "Now the service hangs mid-request. QNX's TimerTimeout frees the cockpit after 200 milliseconds, and the driver sees Range unavailable instead of a frozen number. Here's pidin showing the thread blocked on the reply." |
| 1:05-1:45 | Restart with `--unblock`; requester stuck, panel still flips; log line `requester_blocked=1` | "The hard case. Careful QNX servers set unblock-on-request, so the timeout can't free the client. Our requester is still stuck in the kernel, but the display flips anyway, because a high-priority display thread never waits on messaging." |
| 1:45-2:15 | `kill -9` the service, restart with `--replay-stale`; panel stays red | "Crash and restart, and the new service replays the old reading as if it were current. DeadlineGuard rejects it. Only a reading taken after the fault can bring the range back." |
| 2:15-2:35 | `cat results/summary.md` scrolling the PASS table | "Seven scripted cases run on the target and record their own evidence." |
| 2:35-2:45 | Repo page and codelab | "It's open source under Apache 2.0, with a step-by-step codelab. DeadlineGuard: show the truth, or show nothing." |

Recording notes: record after `scripts/qemu_run.sh` has passed, use the real terminal output only, and keep text large enough to read on a phone.
