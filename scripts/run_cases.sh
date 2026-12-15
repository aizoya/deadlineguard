#!/bin/sh
# DeadlineGuard on-target test cases T0-T6p. Run ON the QNX OS 8.0 target, as root,
# (QEMU or hardware) from the directory that holds dg_range_srv and dg_cockpit:
#
#   ./run_cases.sh            all cases
#   ./run_cases.sh T2 T4      only some
#
# Writes results/<case>/{srv.log,cockpit.log,pidin-*.txt} and results/summary.md.
# Every expectation below comes from the QNX 8.0 C Library Reference
# (MsgSend, MsgReply, TimerTimeout, ChannelCreate). Observed values are
# whatever this run prints: nothing here is pre-filled.
#
# SPDX-License-Identifier: Apache-2.0

set -u
SRV=
BIN=${BIN:-.}
OUT=${OUT:-results}
ADDR=/tmp/dg_range.addr
CACHE=/tmp/dg_range.last
mkdir -p "$OUT"
SUMMARY="$OUT/summary.md"

CASES=${*:-"T0 T1 T2 T4 T5 T6n T6p"}

{
  echo "# DeadlineGuard on-target results"
  echo
  echo '```'
  uname -a
  date
  echo '```'
  echo
  echo "| Case | Check | Result | Evidence |"
  echo "|---|---|---|---|"
} > "$SUMMARY"

row() { # case check result evidence
  echo "| $1 | $2 | $3 | $4 |" >> "$SUMMARY"
  echo "$1  $3  $2"
}

expect() { # case check file pattern
  if grep -qiE "$4" "$3" 2>/dev/null; then
    row "$1" "$2" PASS "\`$(grep -iE "$4" "$3" | head -1 | cut -c1-110)\`"
  else
    row "$1" "$2" FAIL "pattern not found in $(basename "$3")"
  fi
}

expect_min() { # case check file pattern min-count
  n=$(grep -ciE "$4" "$3" 2>/dev/null)
  n=${n:-0}
  if [ "$n" -ge "$5" ]; then
    row "$1" "$2" PASS "$n matching lines (need $5)"
  else
    row "$1" "$2" FAIL "$n matching lines in $(basename "$3") (need $5)"
  fi
}

expect_not() { # case check file pattern
  if grep -qiE "$4" "$3" 2>/dev/null; then
    row "$1" "$2" FAIL "\`$(grep -iE "$4" "$3" | head -1 | cut -c1-110)\`"
  else
    row "$1" "$2" PASS "absent from $(basename "$3")"
  fi
}

snap() { # dir label
  { echo "--- $(date)"; pidin -p dg_cockpit; pidin -p dg_range_srv; } >> "$1/pidin-$2.txt" 2>&1
}

snaps() { # dir label count: several snapshots 0.1 s apart (a blocked state
          # lasts only part of each cycle, one snapshot can miss it)
  i=0
  while [ "$i" -lt "$3" ]; do snap "$1" "$2"; sleep 0.1 2>/dev/null || :; i=$((i+1)); done
}

cleanup() {
  [ -n "${SRV:-}" ] && kill "$SRV" >/dev/null 2>&1
  # best effort for a service started outside this script; slay may be absent
  command -v slay >/dev/null 2>&1 && slay -f dg_range_srv >/dev/null 2>&1
  SRV=
  rm -f "$ADDR"
}

start_srv() { # dir args...
  # ${1+"$@"}: under set -u, some ksh-derived shells treat an empty "$@" as
  # an unset parameter and abort the call before the program starts.
  d=$1; shift
  "$BIN/dg_range_srv" ${1+"$@"} >> "$d/srv.log" 2>&1 &
  SRV=$!
  sleep 1 # let it publish its address
}

cockpit() { # dir duration args...
  d=$1; s=$2; shift 2
  "$BIN/dg_cockpit" --duration-s "$s" --log "$d/cockpit.log" ${1+"$@"} &
  CK=$!
}

case_T0() {
  d="$OUT/T0"; mkdir -p "$d"; cleanup; rm -f "$CACHE"
  start_srv "$d"
  cockpit "$d" 4
  sleep 2; snap "$d" steady
  wait $CK; cleanup
  expect T0 "range shown" "$d/cockpit.log" "DISPLAY range="
  expect_not T0 "no send failures" "$d/cockpit.log" "send_fail"
  expect T0 "no loss in 4 s" "$d/cockpit.log" "summary .* lost=0 "
}

case_T1() { # SEND timeout: service stalls 2 s before MsgReceive()
  d="$OUT/T1"; mkdir -p "$d"; cleanup; rm -f "$CACHE"
  start_srv "$d" --pre-recv-ms 2000 --stall-after 10 --stall-every 100000
  cockpit "$d" 6
  sleep 2; snaps "$d" stall 10
  wait $CK; cleanup
  expect T1 "MsgSend unblocked by kernel timeout (ETIMEDOUT)" "$d/cockpit.log" "send_fail .*timed out"
  expect T1 "display flipped to Range unavailable" "$d/cockpit.log" "DISPLAY Range unavailable cause=(timeout|age)"
  expect T1 "range restored after the stall" "$d/cockpit.log" "summary .* restored=[1-9]"
  expect T1 "pidin saw a SEND-blocked thread" "$d/pidin-stall.txt" "SEND"
}

case_T2() { # REPLY timeout + late reply (T3): stall 2 s between receive and reply
  d="$OUT/T2"; mkdir -p "$d"; cleanup; rm -f "$CACHE"
  start_srv "$d" --post-recv-ms 2000 --stall-after 10 --stall-every 100000
  cockpit "$d" 6
  sleep 2; snaps "$d" stall 10
  wait $CK; cleanup
  expect T2 "MsgSend unblocked by kernel timeout (ETIMEDOUT) while REPLY-blocked" "$d/cockpit.log" "send_fail .*timed out"
  expect T2 "display flipped to Range unavailable" "$d/cockpit.log" "DISPLAY Range unavailable"
  expect T3 "late MsgReply refused by kernel (ESRCH)" "$d/srv.log" "late_reply .*No such process"
  expect T3 "range restored later by a fresh reading" "$d/cockpit.log" "summary .* restored=[1-9]"
}

case_T4() { # _NTO_CHF_UNBLOCK: client cannot leave REPLY; display must still flip
  d="$OUT/T4"; mkdir -p "$d"; cleanup; rm -f "$CACHE"
  start_srv "$d" --unblock --post-recv-ms 2000 --stall-after 10 --stall-every 100000
  cockpit "$d" 6
  sleep 2; snaps "$d" stall 10
  wait $CK; cleanup
  expect T4 "display flipped while requester still blocked in kernel" "$d/cockpit.log" "DISPLAY Range unavailable cause=age .*requester_blocked=1"
  expect T4 "requester saw no early ETIMEDOUT" "$d/cockpit.log" "reply .*verdict=reject_too_old"
  expect T4 "server got the unblock pulse" "$d/srv.log" "pulse unblock"
  expect T4 "pidin saw a REPLY-blocked thread" "$d/pidin-stall.txt" "REPLY"
}

case_T5() { # service exits after a receive without replying, then T6 recovery
  d="$OUT/T5"; mkdir -p "$d"; cleanup; rm -f "$CACHE"
  start_srv "$d" --exit-after-recv 10
  cockpit "$d" 7 --probe-stale-coid
  sleep 3
  start_srv "$d"          # T6: controlled restart
  wait $CK; cleanup
  expect T5 "MsgSend failed with ESRCH when the service died" "$d/cockpit.log" "send_fail .*No such process"
  expect T5 "stale coid result recorded (EBADF expected)" "$d/cockpit.log" "probe_stale_coid"
  expect T5 "display flipped, cause service_gone" "$d/cockpit.log" "DISPLAY Range unavailable cause=service_gone"
  expect_min T6 "reconnected to the restarted service (2nd connect)" "$d/cockpit.log" "connect pid=.*coid=.*" 2
  expect T6 "range restored from a fresh reading" "$d/cockpit.log" "summary .* restored=[1-9] available=1"
}

case_T6n() { # restart that replays a pre-outage reading must NOT restore range
  d="$OUT/T6n"; mkdir -p "$d"; cleanup; rm -f "$CACHE"
  start_srv "$d"
  cockpit "$d" 6
  sleep 1
  kill -9 $SRV 2>/dev/null; rm -f "$ADDR"
  sleep 1
  start_srv "$d" --replay-stale
  wait $CK; cleanup
  expect T6n "replayed reading rejected" "$d/cockpit.log" "verdict=reject_(pre_outage|too_old)"
  expect_not T6n "range never restored from stale data" "$d/cockpit.log" "summary .* restored=[1-9]"
}

case_T6p() { # as T6n, but with a 5 s age limit the replayed reading is still
             # young enough, so only rule 3 (taken before the loss) can reject it
  d="$OUT/T6p"; mkdir -p "$d"; cleanup; rm -f "$CACHE"
  start_srv "$d"
  cockpit "$d" 6 --max-age-ms 5000
  sleep 1
  kill -9 $SRV 2>/dev/null; rm -f "$ADDR"
  sleep 1
  start_srv "$d" --replay-stale
  wait $CK; cleanup
  expect T6p "replayed reading rejected as pre-outage" "$d/cockpit.log" "verdict=reject_pre_outage"
  expect_not T6p "not rejected for age" "$d/cockpit.log" "verdict=reject_too_old"
  expect_not T6p "range never restored from stale data" "$d/cockpit.log" "summary .* restored=[1-9]"
}

for c in $CASES; do
  echo "== $c"
  "case_$c"
done
echo
echo "Summary written to $SUMMARY"
n=$(grep -c '| FAIL |' "$SUMMARY")
echo "Failures: $n"
[ "$n" -eq 0 ]
