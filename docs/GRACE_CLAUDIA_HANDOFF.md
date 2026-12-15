# DeadlineGuard: QNX execution and review handoff

**Dec. 15, 2026, 7:33 a.m. Pacific | Grace owns execution and evidence review | Claudia coordinates on the existing QNX entry | Franklyn owns credentials, terms, publishing, and final submit.**

**Decision: HOLD submission.** The [official cutoff](https://qnx.devpost.com/rules) is 11:00 a.m. PT. Target a 10:00 a.m. internal go/no-go so the public demo and entry can be verified before cutoff. This entry is an Automotive & Mobility demo on real QNX OS 8.0 in QEMU; host/stub runs do not prove it.

## What Grace did and verified

- Read the existing README, Makefile, [Ubuntu runbook](RUN_ON_UBUNTU_VM.md), and [runner](../scripts/qemu_run.sh). The GitHub entry baseline is `2c38468745d4d18d41d7f515770948ffa694621d` on `claude/qnx-entry`. At that exact head there is no `results/summary.md`. The README reports host unit tests and stub type checks; Grace has not independently rerun those in this session.
- Found the existing UTM VM, selected it, started it, and verified Ubuntu reached the AIZOYA sign-in screen. Franklyn signed in. The actual Welcome screen reports **Ubuntu 26.04.1 LTS** despite the UTM label “Ubuntu 24.04 - QNX Development”; the VM configuration reports x86_64 and 8 GB RAM. Verify the guest version and available disk in terminal, and do not assume 26.04 is on the supported list for the installer.
- Opened Terminal inside Ubuntu. Remote keystrokes were corrupted before the diagnostic completed; there is **no** verified result yet for SDK, QEMU, KVM, checkout, or free guest disk. The myQNX website redirects anonymous visitors to sign-in; Franklyn says GitHub and QNX are open, not proof of SDK installation or guest GitHub authorization.
- No native QNX build, VM target run, purchase, publication, license acceptance, repository visibility change, or submission by Grace. No source code changed in this handoff.

## Next work and ownership

1. **Grace:** Start with the existing Ubuntu session and run a read-only preflight. Verify `lsb_release -ds`, `uname -m`, `df -h .`, `command -v qemu-system-x86_64 git gh make`, `test -r ~/qnx800/qnxsdp-env.sh`, and whether `~/deadlineguard` exists. If found, check `git status --short --branch`, commit and existing results from that checkout; do not switch a dirty checkout, duplicate a VM or start two tests.
2. **Franklyn only if gated:** Sign in inside Ubuntu and accept QNX terms personally if required. If the SDK is absent, use the official Linux Software Center/SDP 8.0 route in the [runbook](RUN_ON_UBUNTU_VM.md), or use an already authorized compatible host if the installer genuinely rejects this guest. No system upgrade, paid instance, public release or access changes without his say-so. Do not expose passwords, tokens, QNX bundles/images, SSH keys or login screenshots.
3. **Grace:** Before invoking the existing runner, inspect any existing `results/` because the script replaces it. Preserve existing evidence; don't delete it. Use a dedicated disposable test key path and the isolated QEMU target. Capture the exact command, branch commit, SDK and target OS/architecture, exit status and the runner’s dated summary/logs. No real vehicle, production system or personal data.
4. **Claudia:** Review the same exact commit and actual target artifacts. On the evidence branch or PR, leave PASS/FAIL/BLOCKED with citations to the relevant logs for live baseline, stale-to-unavailable under fault, fresh recovery after restart, blocked-requester aging, and replay rejection. Read `results/host.txt`, `results/summary.md`, and the cited target logs rather than relying on the runner’s outer exit alone: the remote test piped to tee does not preserve that exit status. Do not run a second QEMU instance against the same evidence folder. If blocked, report the first concrete error and proposed next step in GitHub.
5. **Grace:** Cross-check Claudia’s verdict, target `uname`, `qcc` build, T0–T6p table, fault/recovery timestamps and exact commit. Separate elapsed timing measured on this VM from a production safety guarantee. Preserve raw evidence privately; review logs for private identifiers/paths before any public release.
6. **Franklyn:** Only if proof clears and you approve release, verify the public open-source repo and public YouTube demo under three minutes in a signed-out browser, then certify and submit in Devpost yourself and retain receipt. If target proof fails or is missing at the internal gate, recommend no submit; record the blocker without substituting a host-only demo.

## Handoff protocol

Keep execution on the existing entry branch or a scoped evidence branch; Franklyn merges. One writer for the live test and one reviewer. Each update should give time in PT, exact commit, evidence path, status, owner and decision needed. The status and evidence should live in GitHub so Franklyn does not have to relay progress. Neither a prepared entry nor a GitHub draft is a submission.

### 7:34 a.m. PT preflight update
Grace successfully ran `ls` in the guest. Both `~/qnx` and `~/qnx800` exist. No top-level `~/deadlineguard` was listed; a checkout could exist elsewhere. This verifies directories only, not `qnxsdp-env.sh`, usable `qcc`, QEMU, or a target result. Check those next. Do not reinstall QNX just because the software center is open.

### 7:44 a.m. PT | Guest preflight returned
Franklyn ran the exact read-only command in Ubuntu. `~/qnx800/qnxsdp-env.sh` exists and is executable. `command -v git qemu-system-x86_64 make` returned no paths; `~/deadlineguard` did not appear at the tested path. Do not reinstall QNX. Franklyn is handling sudo for Ubuntu packages. Grace will verify the loaded `qcc` toolchain, package paths and exact private checkout next. SDK usability and QNX target execution are unverified.

### 7:51 a.m. PT | QEMU packages installed
Franklyn's terminal photo shows Ubuntu configured `qemu-system-x86` and `qemu-utils` and returned to the shell prompt without a visible error. SDK loading, `qcc`, `mkqnximage`, private GitHub access from within Ubuntu, and a target run are still unverified. Grace sent the combined toolchain/auth check, no terms or credentials handled.

### 8:02 a.m. PT | Ubuntu GitHub authentication verified
The terminal photo confirms GitHub CLI authentication completed with HTTPS; graphics warnings did not block it. Grace provided the guarded toolchain, private clone and target-run command with a disposable test key. Existing uncommitted work, results, or VM files trigger a stop. No clone, native build or target outcome verified yet. No push or publication requested.

### 8:03 a.m. PT | QNX image built; boot stopped at brctl
Franklyn’s terminal photo shows `mkqnximage` building an x86_64 QEMU disk from `~/qnx800/target/qnx`, then returning `Cannot find brctl.` No guest SSH, test table or recovery evidence yet. Grace identified Ubuntu `bridge-utils` and gave a retry using a separate scratch image directory and key, with a stop if `results` exists. Earlier image output stays intact. Franklyn handles sudo.

### 8:05 a.m. PT | Runner halted at QEMU network discovery
Terminal shows missing `ifconfig` and `arp`, `dnsmasq: unknown interface br0`, blank target IP and SSH wait. No KVM, so emulation will be slower if networking proceeds. `mkqnximage` reported configuring the bridge helper and allowing br0/virbr0 inside Ubuntu. Grace asked Franklyn to interrupt the empty-IP wait, install Ubuntu `net-tools`, and check `pgrep -af '[q]emu-system-x86_64'` before one isolated retry. Do not launch a duplicate instance or make broad network/security changes. No target tests have run yet.

### 8:41 a.m. PT | First QEMU run has no target evidence
`net-tools` installation finished; PID 8400 was observed running in software emulation with `-netdev bridge,br=br0`. At 8:39 `ip neigh show dev br0` returned no entries. At 8:40 `/proc/8400/cwd/output/qemu.out` returned `No such file or directory`; this does not establish whether QEMU exited. Grace asked for `ps -p 8400` before retrying. Do not run competing VMs or use a build-only fallback as target proof. Franklyn confirmed Claudia is aware of the review handoff. The Devpost and video drafts are reported ready; keep them on hold until results are checked. Nothing published or submitted.

### 8:50 a.m. PT | First on-target run completed; submission on hold
The old QEMU PID 8400 was terminated gracefully; a single scratch run with net-tools installed reached the test summary. The screenshot shows T5 ESRCH, stale coid EBADF and Range unavailable/service_gone passing. It shows multiple T4 failures (including no REPLY-blocked evidence/unblock pulse), T6 second connection and fresh recovery failing, and T6n/T6p expected rejection events missing. Negative tests based solely on absence do not prove a replay was exercised. Exact QNX version, commit, full case totals and root cause await `results/host.txt`, `results/summary.md` and raw logs. Preserve the first results directory; do not rerun in the same checkout until it is copied aside because the runner removes `results/`. Claudia: independently triage T4/T5/T6n/T6p raw logs, including server starts and actual request counts; do not relax assertions or claim recovery. No publish or submit.

### 8:55 a.m. PT | Missing logs and restart trace
`results/` has host.txt, run.log and summary.md. T0, T1, T2, T4 and T6n have no cockpit.log in the copied evidence. T4 srv.log shows one server start with unblock=1 / post_recv_ms=2000 / stall_after=10 and no received requests. The T5 srv.log tail shows valid replies through sequence 9 and exit without reply at receive 10, but no restart after exit. Distinguish launch/artifact issues from application behavior before changing code. In scripts/run_cases.sh, `expect_not` currently conflates unreadable/missing file with no match; absence-only PASS is invalid for cases without an exercised trace. The shell runner captures stdout to run.log but not stderr, and ignores case exit in the pipeline. Next: verify QNX uname and exact SHA from host.txt; inspect T5 cockpit reconnect/summary and collect stderr on a preserved, isolated targeted rerun only after agreeing on ownership. No assertion weakening or demo publication.

### 8:56 a.m. PT | Target and exact commit confirmed
`results/host.txt` shows QNX 8.0.0 x86pc/x86_64 and commit `2c38468745d4d18d41d7f515770948ffa694621d`. T5 cockpit repeatedly tries the old PID 2248726 (`ESRCH`) and ends `accepted=9 rejected=0 lost=1 restored=0 available=0 cause=service_gone`. Grace supplied a single guarded diagnostic rerun using a temporary detached worktree of the current checkout, fresh VM/key, and merged stdout/stderr in diagnostic.log; the first result directory stays untouched. Franklyn was told not to start it if Claudia is already running a target test. No new output from this diagnostic yet. Target execution verified, recovery gate still HOLD.
