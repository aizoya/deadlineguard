# DeadlineGuard on-target results

```
QNX noname 8.0.0 2026/10/30-09:10:05EDT x86pc x86_64
Tue Dec 15 17:05:38 UTC 2026
```

| Case | Check | Result | Evidence |
|---|---|---|---|
| T0 | range shown | PASS | `21159625649 cockpit DISPLAY range=387.1 km soc=92.1% sample_age_ms=15.8` |
| T0 | no send failures | PASS | absent from cockpit.log |
| T0 | no loss in 4 s | PASS | `25141388312 cockpit summary accepted=38 rejected=0 lost=0 restored=0 available=1 cause=none` |
| T1 | MsgSend unblocked by kernel timeout (ETIMEDOUT) | PASS | `28078823669 cockpit send_fail seq=11 errno=260 (Connection timed out) elapsed_ms=204.4` |
| T1 | display flipped to Range unavailable | PASS | `28084572385 cockpit DISPLAY Range unavailable cause=timeout detect_ms_after_sample=309.5 requester_blocked=0` |
| T1 | range restored after the stall | PASS | `32806395429 cockpit summary accepted=38 rejected=0 lost=1 restored=1 available=1 cause=none` |
| T1 | pidin saw a SEND-blocked thread | PASS | `  901143   3 ./dg_cockpit                  10r SEND           888854                      ` |
| T2 | MsgSend unblocked by kernel timeout (ETIMEDOUT) while REPLY-blocked | PASS | `35965782510 cockpit send_fail seq=11 errno=260 (Connection timed out) elapsed_ms=201.9` |
| T2 | display flipped to Range unavailable | PASS | `34667109726 cockpit DISPLAY Range unavailable cause=startup` |
| T3 | late MsgReply refused by kernel (ESRCH) | PASS | `37771962353 srv late_reply seq=11 MsgReply errno=3 (No such process)` |
| T3 | range restored later by a fresh reading | PASS | `40670091437 cockpit summary accepted=37 rejected=0 lost=1 restored=1 available=1 cause=none` |
| T4 | display flipped while requester still blocked in kernel | PASS | `43784067672 cockpit DISPLAY Range unavailable cause=age detect_ms_after_sample=318.0 requester_blocked=1` |
| T4 | requester saw no early ETIMEDOUT | PASS | `45577980418 cockpit reply seq=11 echo=11 verdict=reject_too_old range_x10=3870 sample_age_ms=2007.4 elapsed_ms` |
| T4 | server got the unblock pulse | PASS | `45578430820 srv pulse unblock rcvid=4614500772489592833 already answered` |
| T4 | pidin saw a REPLY-blocked thread | PASS | ` 1982487   3 ./dg_cockpit                  10r REPLY          1970198                     ` |
| T5 | MsgSend failed with ESRCH when the service died | PASS | `51307710674 cockpit send_fail seq=10 errno=3 (No such process) elapsed_ms=6.2` |
| T5 | stale coid result recorded (EBADF expected) | PASS | `51309238054 cockpit probe_stale_coid seq=11 rc=-1 errno=9 (Bad file descriptor)` |
| T5 | display flipped, cause service_gone | PASS | `51317109447 cockpit DISPLAY Range unavailable cause=service_gone detect_ms_after_sample=115.2 requester_blocke` |
| T6 | reconnected to the restarted service (2nd connect) | PASS | 2 matching lines (need 2) |
| T6 | range restored from a fresh reading | PASS | `57340691324 cockpit summary accepted=44 rejected=0 lost=1 restored=1 available=1 cause=none` |
| T6n | replayed reading rejected | PASS | `61601499223 cockpit reply seq=12 echo=12 verdict=reject_too_old range_x10=3870 sample_age_ms=1388.1 elapsed_ms` |
| T6n | range never restored from stale data | PASS | absent from cockpit.log |
| T6p | replayed reading rejected as pre-outage | PASS | `69089579936 cockpit reply seq=12 echo=12 verdict=reject_pre_outage range_x10=3875 sample_age_ms=1383.3 elapsed` |
| T6p | not rejected for age | PASS | absent from cockpit.log |
| T6p | range never restored from stale data | PASS | absent from cockpit.log |
