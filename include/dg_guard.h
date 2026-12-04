/*
 * DeadlineGuard - freshness guard for a safety-relevant cockpit value.
 *
 * Pure C, no OS calls: the same logic runs in the QNX cockpit and in the
 * host unit tests. Every function takes "now" from the caller.
 *
 * Rules:
 *  1. A value is shown only while the last accepted reading is younger than
 *     max_age_ns. The age check runs on its own (dg_guard_tick), so the
 *     display does not depend on a blocked MsgSend() ever returning.
 *  2. A reply is accepted only if it echoes the sequence number of the
 *     request currently outstanding. Late replies to older requests are
 *     rejected.
 *  3. After the value is lost, it is restored only by a reading taken after
 *     the moment the loss was detected. A restarted service that replays a
 *     cached, pre-outage reading cannot bring the value back.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright 2026 AIZOYA
 */
#ifndef DG_GUARD_H
#define DG_GUARD_H

#include <stdint.h>

enum dg_verdict {
    DG_ACCEPT = 0,
    DG_REJECT_SEQ,         /* reply does not match the outstanding request */
    DG_REJECT_NO_REQUEST,  /* reply arrived when no request was outstanding */
    DG_REJECT_PRE_OUTAGE,  /* reading was taken before the loss was detected */
    DG_REJECT_TOO_OLD,     /* reading is already older than max age */
    DG_REJECT_FUTURE       /* reading claims a time later than now */
};

enum dg_cause {
    DG_CAUSE_NONE = 0,
    DG_CAUSE_STARTUP,      /* no reading accepted yet */
    DG_CAUSE_AGE,          /* last reading exceeded max age */
    DG_CAUSE_TIMEOUT,      /* MsgSend() returned ETIMEDOUT */
    DG_CAUSE_SERVICE_GONE, /* MsgSend() returned ESRCH or EBADF */
    DG_CAUSE_NO_SERVICE,   /* could not connect to the service */
    DG_CAUSE_OTHER
};

struct dg_guard {
    uint64_t max_age_ns;
    int available;
    enum dg_cause cause;          /* why the value is unavailable */
    uint64_t loss_detected_ns;    /* when the value was last lost */
    uint64_t accepted_sample_ns;  /* sample time of the shown reading */
    uint32_t range_km_x10;        /* the shown reading */
    uint16_t soc_pct_x10;
    int request_outstanding;
    uint32_t outstanding_seq;
    /* counters for the evidence log */
    uint32_t n_accept, n_reject, n_loss, n_restore;
};

void dg_guard_init(struct dg_guard *g, uint64_t max_age_ns, uint64_t now_ns);

/* Call just before sending request number seq. */
void dg_guard_on_request(struct dg_guard *g, uint32_t seq);

/* Call when a reply arrives. Returns the verdict; on DG_ACCEPT the value is
 * shown. The outstanding request is cleared either way. */
enum dg_verdict dg_guard_on_reply(struct dg_guard *g, uint64_t now_ns,
                                  uint32_t seq_echo, uint64_t sample_ns,
                                  uint32_t range_km_x10, uint16_t soc_pct_x10);

/* Call when a send fails. Hides the value immediately. */
void dg_guard_on_error(struct dg_guard *g, uint64_t now_ns, enum dg_cause cause);

/* Call periodically, independent of messaging. Returns 1 if this call
 * caused the value to be hidden. */
int dg_guard_tick(struct dg_guard *g, uint64_t now_ns);

const char *dg_verdict_name(enum dg_verdict v);
const char *dg_cause_name(enum dg_cause c);

#endif /* DG_GUARD_H */
