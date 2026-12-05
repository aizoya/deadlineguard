# QNX Global Hackathon 2026: submission checklist

**Deadline: Tuesday Dec 15, 2026, 2:00 PM ET = 11:00 AM PT** (Devpost lists EST only).
Our own cutoff: submitted by **Mon Dec 14, 6:00 PM PT**, so a broken link or upload can still be fixed.

Rules below were read on <https://qnx.devpost.com/> on Dec 5, 2026. Track: **Automotive & Mobility**.

## What the rules require

| Item | Rule (Devpost) | Status |
|---|---|---|
| Runs on QNX 8.0 | "must show that the project genuinely builds for or runs on QNX 8.0"; QEMU or Raspberry Pi 5, no hardware required | **not yet run**; myQNX account and free license exist since Nov 2026; needs QNX SDP 8.0 on a Linux host |
| Public repo with all source, assets, build and run instructions | GitHub, GitLab or Bitbucket | code ready in private `aizoya/deadlineguard`; made public only on Franklyn's yes |
| Open-source license detectable in the repo's About section | required | Apache-2.0 `LICENSE` at the root (GitHub detects it once public) |
| Instructions name QNX version, target and toolchain | required | done in README (QNX OS 8.0, x86_64 QEMU via `mkqnximage`, `qcc -Vgcc_ntox86_64`) |
| Demo video under 3 minutes, public on YouTube | judges need not watch past 3:00; no third-party trademarks or copyrighted music without permission | script ready (`submission/VIDEO_SCRIPT.md`); recorded from the on-target run |
| Text description, incl. how it uses QNX with relevant files, functions, output | required | draft ready (`submission/WRITEUP.md`); on-target numbers filled in after the run |
| Codelab URL in its own form field | needed for the Best Codelab / Tutorial bonus ($3,500) | done (`docs/CODELAB.md`); URL works once the repo is public |

## How it is judged (no weights published)

| Criterion (Devpost wording) | Where DeadlineGuard answers it |
|---|---|
| Technological Implementation: "how effectively does it use QNX 8.0?" | raw channels, `TimerTimeout()` on SEND and REPLY, `_NTO_CHF_UNBLOCK` pulses, `MsgInfo()`, `SCHED_FIFO` display thread, `pidin` evidence of blocked states |
| Design: "a complete, coherent product experience, not just a technical proof of concept" | the cockpit panel (`--tui`), seven scripted cases with a PASS/FAIL table, a codelab a new QNX developer can follow |
| Potential Impact: "solving a real problem in a market QNX serves" | WRITEUP "Who needs this": instrument clusters and cockpit software, the market QNX already leads |
| Innovation & AI Creativity: "a creative, non-obvious use of QNX" | T4: the display stays honest while the client is still blocked in the kernel under `_NTO_CHF_UNBLOCK` |

Bonus prizes we aim at as well: **Best Codelab / Tutorial** ($3,500) and **Best use of QNX-specific Technologies** ($3,500).

## Plan to the deadline

| By | Step | Who |
|---|---|---|
| Dec 5 | rules verified, plan, write-up impact section (this PR) | Claude |
| when home at the Mac | install QNX SDP 8.0 in the Ubuntu VM with the myQNX sign-in (`docs/RUN_ON_UBUNTU_VM.md` step 1) | Franklyn |
| right after | `scripts/qemu_run.sh`, push `results/` | Franklyn runs one paste block; Claude reads the results |
| **Thu Dec 10** | on-target run recorded, every case checked against the expected table, fixes if any case fails | Claude |
| Dec 11 | demo video recorded from the real run, narration and quiet licensed music, thumbnail | Claude prepares; Franklyn approves before it goes public |
| Dec 12 | independent review of the final repo and write-up | separate Claude reviewer |
| Dec 13 | repo made public, `main` set as the reviewed baseline, YouTube video public | Franklyn's yes |
| **Mon Dec 14** | Devpost form filled (a draft project already exists), submitted | Franklyn submits |

If the Ubuntu VM can't run QEMU: the fallbacks in `docs/RUN_ON_UBUNTU_VM.md`, each only with Franklyn's yes on cost.

## Our own QA bar

| Item | Status |
|---|---|
| Host unit tests (gcc, clang, ASan/UBSan) and QNX type check, local and CI | pass |
| Independent code review | done Dec 4; fixes applied |
| On-target evidence in `results/` | waits on the target run |
| Final external review before submit | after the target run |
| Never change the repo or video after submitting | rule |

## Steps once a QNX host exists

```sh
git clone -b claude/qnx-entry https://github.com/aizoya/deadlineguard && cd deadlineguard
source ~/qnx800/qnxsdp-env.sh
./scripts/qemu_run.sh
git add results && git commit -m "On-target results, QNX OS 8.0 x86_64 QEMU" && git push
```
