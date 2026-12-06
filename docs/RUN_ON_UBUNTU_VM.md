# Run DeadlineGuard on real QNX from the Ubuntu VM on the Mac

Goal: one recorded run of `scripts/qemu_run.sh` on QNX OS 8.0, with `results/`
pushed to `claude/qnx-entry`. Every step is copy-paste. Steps marked **(you)**
need Franklyn: a password, a sign-in, or an install approval.

## 0. Check what's already there (read-only, safe to approve)

On the Mac, in Terminal:

```sh
ls /Applications | grep -iE 'utm|virtualbox|vmware|parallels|multipass|orbstack'; for t in multipass limactl orb prlctl VBoxManage utmctl; do command -v $t; done; multipass list 2>/dev/null; limactl list 2>/dev/null; VBoxManage list vms 2>/dev/null
```

Inside the Ubuntu VM (once it's running):

```sh
lsb_release -ds; uname -m; nproc; free -h | head -2; df -h ~ | tail -1; ls -d ~/qnx800 ~/qnx 2>/dev/null; for t in qemu-system-x86_64 git gh make gcc; do printf '%s: ' $t; command -v $t || echo missing; done; grep -cE 'vmx|svm' /proc/cpuinfo; ls /dev/kvm 2>/dev/null
```

What we need: Ubuntu 22.04 or 24.04 on x86_64, 4 GB RAM or more, 20 GB free.
`/dev/kvm` present makes QNX boot fast. Without it the run still works, but
slowly (that's why the script waits up to 5 minutes for the target).

## 1. Install QNX SDP 8.0 (you, about 20 minutes, once)

1. In the Ubuntu VM's browser, sign in at <https://www.qnx.com/getqnx> with your
   myQNX account (license already active since Nov 10).
2. Download **QNX Software Center for Linux** and run it:
   ```sh
   chmod +x ~/Downloads/qnx-setup-*-linux.run && ~/Downloads/qnx-setup-*-linux.run
   ```
3. In Software Center: sign in, **Add Installation → QNX Software Development
   Platform 8.0**, install to `~/qnx800`, accept the license there yourself.

## 2. Host packages (you approve the install; asks for the Ubuntu password)

```sh
sudo apt-get update && sudo apt-get install -y qemu-system-x86 git make openssh-client
```

`mkqnximage --run` may also ask for the sudo password to set up QEMU networking.

## 3. Get the code (private repo, so sign GitHub in once)

```sh
command -v gh >/dev/null || sudo apt-get install -y gh
gh auth login --web --git-protocol https
git clone -b claude/qnx-entry https://github.com/aizoya/deadlineguard ~/deadlineguard
```

## 4. Run it

```sh
cd ~/deadlineguard && source ~/qnx800/qnxsdp-env.sh && ./scripts/qemu_run.sh 2>&1 | tee ~/dg-run.txt
```

Expect `results/summary.md` with T0–T6p rows and a final line with 0 FAIL.
If the target is slow to boot: `SSH_WAIT=600 ./scripts/qemu_run.sh`.

## 5. Send the evidence back

```sh
cd ~/deadlineguard && git add results && git commit -m "On-target run: QNX OS 8.0 QEMU x86_64" && git push origin claude/qnx-entry
```

Claude then checks every case against the expected result, records the
video from the same run, and gets the final review.

## If the VM can't do it

Every route still needs QNX SDP 8.0 for `qcc`, installed with the myQNX
sign-in. Each fallback starts only with Franklyn's yes on the cost.

| Fallback | What it takes | Cost (checked Dec 5, 2026) |
|---|---|---|
| Small AWS Ubuntu x86_64 machine, SDP installed there, QEMU without KVM | his myQNX sign-in in the install; stopped after the run | a few dollars of EC2 time |
| QNX OS 8.0 AMI on AWS Marketplace (Arm, c7g/c8g) as the target, built with `QARCH=gcc_ntoaarch64le` | Marketplace subscription and terms (his); SDP on any Linux host to cross-build | AWS Marketplace listing showed about $0.43 to $0.45 an hour for the QNX software, plus EC2 (recheck before any yes) |
| Raspberry Pi 5 with the QNX 8.0 Quick Start image | a Pi 5 and an SD card; the rules accept it as a target | hardware only |

The x86_64 QEMU run in this guide stays the default: it is free and the
README's instructions are written for it.
