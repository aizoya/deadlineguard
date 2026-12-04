# QNX Global Hackathon 2026: submission checklist (deadline Dec 15, 11 AM PT)

| Item | Rule | Status |
|---|---|---|
| Runs on QNX OS 8.0 | required | not yet run; myQNX account and free license already exist (Nov 2026); needs a Linux host with QNX SDP 8.0 |
| Public repo with open-source license | required | code ready, Apache-2.0; public repo not yet created |
| Repo names QNX version, target, toolchain | required | done in README |
| Video under 3 min on YouTube, showing it running | required | script ready (submission/VIDEO_SCRIPT.md); not recorded |
| Write-up on the submission form | required | draft ready (submission/WRITEUP.md) |
| Codelab (Best Codelab bonus) | optional | done (docs/CODELAB.md) |
| Host tests and QNX type check | our QA bar | pass |
| Independent code review | our QA bar | done; fixes applied |
| On-target evidence in results/ | our QA bar | waits on the target run |
| Final external review before submit | our QA bar | after the target run |

## Steps once a QNX host exists

```sh
git clone <repo> && cd deadlineguard
source ~/qnx800/qnxsdp-env.sh
./scripts/qemu_run.sh
git add results && git commit -m "On-target results, QNX OS 8.0 x86_64 QEMU"
```
