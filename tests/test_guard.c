/*
 * Host unit tests for the freshness guard. They replay, with explicit
 * timestamps, the same sequences the on-target cases T0-T6n produce.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <stdio.h>
#include <stdlib.h>

#include "dg_guard.h"

#define MS(x) ((uint64_t)(x) * 1000000ULL)

static int failures;
#define CHECK(cond)                                                            \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                        \
        }                                                                      \
    } while (0)

static struct dg_guard fresh(uint64_t t0)
{
    struct dg_guard g;
    dg_guard_init(&g, MS(300), t0);
    return g;
}

/* Request seq at time t, reply arrives at t+lat with a sample taken at t+s. */
static enum dg_verdict roundtrip(struct dg_guard *g, uint32_t seq, uint64_t t,
                                 uint64_t s, uint64_t lat, uint32_t range)
{
    dg_guard_on_request(g, seq);
    return dg_guard_on_reply(g, t + lat, seq, t + s, range, 500);
}

static void t0_baseline(void)
{
    struct dg_guard g = fresh(MS(1000));
    CHECK(!g.available && g.cause == DG_CAUSE_STARTUP);
    CHECK(roundtrip(&g, 1, MS(1010), MS(1), MS(2), 3870) == DG_ACCEPT);
    CHECK(g.available && g.range_km_x10 == 3870);
    /* Steady 100 ms polling never trips the 300 ms age limit. */
    for (uint32_t i = 2; i < 50; i++) {
        uint64_t t = MS(1010) + MS(100) * (i - 1);
        CHECK(dg_guard_tick(&g, t) == 0);
        CHECK(roundtrip(&g, i, t, MS(1), MS(2), 3870 - i) == DG_ACCEPT);
    }
    CHECK(g.n_loss == 0 && g.n_accept == 49);
}

static void t1_send_timeout(void)
{
    struct dg_guard g = fresh(0);
    CHECK(roundtrip(&g, 1, MS(10), MS(1), MS(2), 3800) == DG_ACCEPT);
    dg_guard_on_request(&g, 2);
    /* MsgSend returns ETIMEDOUT after 200 ms. */
    dg_guard_on_error(&g, MS(312), DG_CAUSE_TIMEOUT);
    CHECK(!g.available && g.cause == DG_CAUSE_TIMEOUT);
    CHECK(g.loss_detected_ns == MS(312));
}

static void t2_age_flip_while_blocked(void)
{
    /* The requester is stuck in the kernel and reports nothing; only the
     * display tick runs. The value must disappear right after 300 ms. */
    struct dg_guard g = fresh(0);
    CHECK(roundtrip(&g, 1, MS(10), MS(1), MS(2), 3800) == DG_ACCEPT);
    dg_guard_on_request(&g, 2);
    CHECK(dg_guard_tick(&g, MS(11) + MS(300)) == 0); /* exactly at the limit */
    CHECK(g.available);
    CHECK(dg_guard_tick(&g, MS(11) + MS(320)) == 1); /* one 20 ms tick later */
    CHECK(!g.available && g.cause == DG_CAUSE_AGE);
}

/* T3 note: on a real QNX channel MsgSend() only ever returns the reply to
 * the send in progress, so a reply for an older seq cannot reach the guard.
 * The seq check is defence in depth (e.g. a future async transport). */
static void t3_late_reply_rejected(void)
{
    struct dg_guard g = fresh(0);
    CHECK(roundtrip(&g, 1, MS(10), MS(1), MS(2), 3800) == DG_ACCEPT);
    dg_guard_on_request(&g, 2);
    dg_guard_on_error(&g, MS(211), DG_CAUSE_TIMEOUT);
    dg_guard_on_request(&g, 3);
    /* A reply for request 2 shows up while 3 is outstanding. */
    CHECK(dg_guard_on_reply(&g, MS(300), 2, MS(110), 3799, 500) == DG_REJECT_SEQ);
    CHECK(!g.available);
    /* Request 3 is still open and a fresh reading restores the value. */
    CHECK(dg_guard_on_reply(&g, MS(305), 3, MS(304), 3798, 500) == DG_ACCEPT);
    CHECK(g.available && g.range_km_x10 == 3798);
    /* A reply with no request outstanding is never shown. */
    CHECK(dg_guard_on_reply(&g, MS(320), 3, MS(319), 1, 1) == DG_REJECT_NO_REQUEST);
    CHECK(g.range_km_x10 == 3798);
}

static void t4_unblock_flag_reply_too_old(void)
{
    /* With _NTO_CHF_UNBLOCK the requester stays REPLY-blocked until the
     * service answers 2 s later. The display has already flipped by age,
     * and the eventual reply carries a 2 s old reading. */
    struct dg_guard g = fresh(0);
    CHECK(roundtrip(&g, 1, MS(10), MS(1), MS(2), 3800) == DG_ACCEPT);
    dg_guard_on_request(&g, 2);
    CHECK(dg_guard_tick(&g, MS(340)) == 1);
    CHECK(dg_guard_on_reply(&g, MS(2112), 2, MS(112), 3790, 500) == DG_REJECT_TOO_OLD);
    CHECK(!g.available && g.cause == DG_CAUSE_AGE);
}

static void t5_service_exit(void)
{
    struct dg_guard g = fresh(0);
    CHECK(roundtrip(&g, 1, MS(10), MS(1), MS(2), 3800) == DG_ACCEPT);
    dg_guard_on_request(&g, 2);
    dg_guard_on_error(&g, MS(113), DG_CAUSE_SERVICE_GONE);
    CHECK(!g.available && g.cause == DG_CAUSE_SERVICE_GONE);
    /* Reconnect attempts fail while no service exists: cause stays. */
    dg_guard_on_error(&g, MS(400), DG_CAUSE_NO_SERVICE);
    CHECK(g.cause == DG_CAUSE_SERVICE_GONE && g.n_loss == 1);
}

static void t6_recovery_fresh_only(void)
{
    struct dg_guard g = fresh(0);
    CHECK(roundtrip(&g, 1, MS(10), MS(1), MS(2), 3800) == DG_ACCEPT);
    dg_guard_on_request(&g, 2);
    dg_guard_on_error(&g, MS(113), DG_CAUSE_SERVICE_GONE);
    /* Restarted service answers with a reading taken after the loss. */
    CHECK(roundtrip(&g, 3, MS(900), MS(1), MS(2), 3795) == DG_ACCEPT);
    CHECK(g.available && g.n_restore == 1 && g.cause == DG_CAUSE_NONE);
}

static void t6n_stale_replay_rejected(void)
{
    struct dg_guard g = fresh(0);
    CHECK(roundtrip(&g, 1, MS(10), MS(1), MS(2), 3800) == DG_ACCEPT);
    dg_guard_on_request(&g, 2);
    dg_guard_on_error(&g, MS(113), DG_CAUSE_SERVICE_GONE);
    /* Restarted service replays the pre-outage reading (sample at 11 ms)
     * quickly enough that it is still inside the age limit. */
    dg_guard_on_request(&g, 3);
    CHECK(dg_guard_on_reply(&g, MS(200), 3, MS(11), 3800, 500) == DG_REJECT_PRE_OUTAGE);
    CHECK(!g.available);
    /* Replayed much later it is simply too old. */
    dg_guard_on_request(&g, 4);
    CHECK(dg_guard_on_reply(&g, MS(5000), 4, MS(11), 3800, 500) == DG_REJECT_TOO_OLD);
    CHECK(!g.available && g.n_restore == 0);
}

static void edge_cases(void)
{
    struct dg_guard g = fresh(MS(100));
    /* Nothing measured before start-up may be shown. */
    dg_guard_on_request(&g, 1);
    CHECK(dg_guard_on_reply(&g, MS(150), 1, MS(90), 1, 1) == DG_REJECT_PRE_OUTAGE);
    /* A reading from the future is rejected. */
    dg_guard_on_request(&g, 2);
    CHECK(dg_guard_on_reply(&g, MS(150), 2, MS(151), 1, 1) == DG_REJECT_FUTURE);
    /* Time never steps backwards while available. */
    CHECK(roundtrip(&g, 3, MS(200), MS(5), MS(6), 10) == DG_ACCEPT);
    dg_guard_on_request(&g, 4);
    CHECK(dg_guard_on_reply(&g, MS(210), 4, MS(201), 11, 1) == DG_REJECT_PRE_OUTAGE);
    CHECK(g.range_km_x10 == 10);
    CHECK(dg_guard_tick(&g, MS(150)) == 0); /* clock earlier than sample: no flip */
}

/* A too-old reply while a value is shown must not extend how long it shows. */
static void r1_old_reply_does_not_extend(void)
{
    struct dg_guard g = fresh(MS(1000));
    CHECK(roundtrip(&g, 1, MS(1010), MS(1), MS(2), 3800) == DG_ACCEPT); /* sample 1011 */
    /* At 1200 the value is still shown; a reply carrying a 400 ms old
     * sample arrives and must be rejected without touching the value. */
    dg_guard_on_request(&g, 2);
    CHECK(dg_guard_on_reply(&g, MS(1200), 2, MS(800), 2, 2) == DG_REJECT_TOO_OLD);
    CHECK(g.available && g.accepted_sample_ns == MS(1011) && g.range_km_x10 == 3800);
    CHECK(dg_guard_tick(&g, MS(1011) + MS(301)) == 1); /* still expires on time */
    CHECK(!g.available && g.cause == DG_CAUSE_AGE);
}

/* A sample taken exactly at the moment the loss was detected is not after it. */
static void r2_equal_to_loss_rejected(void)
{
    struct dg_guard g = fresh(0);
    CHECK(roundtrip(&g, 1, MS(10), MS(1), MS(2), 3800) == DG_ACCEPT);
    dg_guard_on_error(&g, MS(100), DG_CAUSE_TIMEOUT);
    dg_guard_on_request(&g, 2);
    CHECK(dg_guard_on_reply(&g, MS(150), 2, MS(100), 3799, 500) == DG_REJECT_PRE_OUTAGE);
    CHECK(!g.available);
    dg_guard_on_request(&g, 3);
    CHECK(dg_guard_on_reply(&g, MS(160), 3, MS(100) + 1, 3798, 500) == DG_ACCEPT);
}

/* Recovery after an age loss needs a sample taken after the age flip. */
static void r3_recover_after_age_loss(void)
{
    struct dg_guard g = fresh(0);
    CHECK(roundtrip(&g, 1, MS(10), MS(1), MS(2), 3800) == DG_ACCEPT); /* sample 11 */
    CHECK(dg_guard_tick(&g, MS(320)) == 1);                           /* lost at 320 */
    dg_guard_on_request(&g, 2);
    CHECK(dg_guard_on_reply(&g, MS(330), 2, MS(300), 3799, 500) == DG_REJECT_PRE_OUTAGE);
    dg_guard_on_request(&g, 3);
    CHECK(dg_guard_on_reply(&g, MS(340), 3, MS(335), 3798, 500) == DG_ACCEPT);
    CHECK(g.available && g.n_loss == 1 && g.n_restore == 1);
}

/* Two outages: counters, and the cause of the second is its own. */
static void r4_two_outages(void)
{
    struct dg_guard g = fresh(0);
    CHECK(roundtrip(&g, 1, MS(10), MS(1), MS(2), 3800) == DG_ACCEPT);
    dg_guard_on_error(&g, MS(50), DG_CAUSE_TIMEOUT);
    CHECK(g.cause == DG_CAUSE_TIMEOUT);
    CHECK(roundtrip(&g, 2, MS(60), MS(1), MS(2), 3799) == DG_ACCEPT);
    CHECK(g.cause == DG_CAUSE_NONE);
    dg_guard_on_error(&g, MS(100), DG_CAUSE_SERVICE_GONE);
    dg_guard_on_error(&g, MS(150), DG_CAUSE_NO_SERVICE); /* first cause kept */
    CHECK(g.cause == DG_CAUSE_SERVICE_GONE);
    CHECK(roundtrip(&g, 3, MS(200), MS(1), MS(2), 3798) == DG_ACCEPT);
    CHECK(g.n_loss == 2 && g.n_restore == 2 && g.n_accept == 3);
}

int main(void)
{
    t0_baseline();
    t1_send_timeout();
    t2_age_flip_while_blocked();
    t3_late_reply_rejected();
    t4_unblock_flag_reply_too_old();
    t5_service_exit();
    t6_recovery_fresh_only();
    t6n_stale_replay_rejected();
    edge_cases();
    r1_old_reply_does_not_extend();
    r2_equal_to_loss_rejected();
    r3_recover_after_age_loss();
    r4_two_outages();
    if (failures) {
        fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    printf("all guard tests passed\n");
    return 0;
}
