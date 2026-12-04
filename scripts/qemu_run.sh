#!/bin/sh
# Build DeadlineGuard with QNX SDP 8.0, boot an x86_64 QNX OS 8.0 image in
# QEMU, run the on-target test cases and copy the evidence back.
#
# Run on the development host (Linux; QNX SDP 8.0 hosts are Linux or
# Windows) from the repository root, after:
#
#   source ~/qnx800/qnxsdp-env.sh
#
# Output: results/ (logs, pidin snapshots, summary.md) plus results/host.txt
#
# SPDX-License-Identifier: Apache-2.0
set -eu

: "${QNX_TARGET:?source qnxsdp-env.sh from your QNX SDP 8.0 install first}"
ROOT=$(pwd)
VM=${VM:-$ROOT/.qnx-vm}
KEY=${KEY:-$HOME/.ssh/id_ed25519}
[ -f "$KEY.pub" ] || ssh-keygen -t ed25519 -N "" -f "$KEY"

echo "== build (qcc, x86_64)"
make qnx

echo "== image"
mkdir -p "$VM"
cd "$VM"
mkqnximage --type=qemu --arch=x86_64 --ssh-ident="$KEY.pub" --run=-h
IP=$(mkqnximage --getip)
cd "$ROOT"
echo "target ip: $IP"

SSH="ssh -i $KEY -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null root@$IP"
SCP="scp -i $KEY -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null"

echo "== wait for target ssh"
i=0
until $SSH true 2>/dev/null; do
  i=$((i+1))
  [ "$i" -ge "${SSH_WAIT:-300}" ] && { echo "target never answered ssh at $IP after ${SSH_WAIT:-300}s (raise SSH_WAIT if QEMU runs without KVM)" >&2; exit 1; }
  sleep 1
done

echo "== deploy"
$SSH "mkdir -p /data/dg"
$SCP build/dg_range_srv build/dg_cockpit scripts/run_cases.sh "root@$IP:/data/dg/"

echo "== run cases on target"
$SSH "cd /data/dg && chmod +x dg_range_srv dg_cockpit run_cases.sh && ./run_cases.sh" | tee run.log || true

echo "== collect evidence"
rm -rf results && mkdir -p results
$SCP -r "root@$IP:/data/dg/results/." results/
mv run.log results/
{
  echo "host: $(uname -a)"
  echo "qcc: $(qcc -V 2>&1 | head -3 | tr '\n' ' ')"
  echo "qemu: $(qemu-system-x86_64 --version 2>/dev/null | head -1)"
  echo "QNX_TARGET: $QNX_TARGET"
  echo "git: $(git rev-parse HEAD 2>/dev/null || echo n/a)"
  echo "target: $($SSH 'uname -a')"
} > results/host.txt

echo "== stop image"
(cd "$VM" && mkqnximage --stop) || true

echo
cat results/summary.md
