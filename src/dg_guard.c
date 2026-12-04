/*
 * DeadlineGuard - freshness guard. See include/dg_guard.h for the rules.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright 2026 AIZOYA
 */
#include "dg_guard.h"

#include <string.h>

static void lose(struct dg_guard *g, uint64_t now_ns, enum dg_cause cause)
{
    if (g->available) {
        g->available = 0;
        g->loss_detected_ns = now_ns;
        g->n_loss++;
    }
    /* Keep the first cause of an outage unless we are still in startup. */
    if (g->cause == DG_CAUSE_NONE || g->cause == DG_CAUSE_STARTUP)
        g->cause = cause;
}

void dg_guard_init(struct dg_guard *g, uint64_t max_age_ns, uint64_t now_ns)
{
    memset(g, 0, sizeof *g);
    g->max_age_ns = max_age_ns;
    g->available = 0;
    g->cause = DG_CAUSE_STARTUP;
    g->loss_detected_ns = now_ns; /* nothing taken before start-up counts */
}

void dg_guard_on_request(struct dg_guard *g, uint32_t seq)
{
    g->request_outstanding = 1;
    g->outstanding_seq = seq;
}

enum dg_verdict dg_guard_on_reply(struct dg_guard *g, uint64_t now_ns,
                                  uint32_t seq_echo, uint64_t sample_ns,
                                  uint32_t range_km_x10, uint16_t soc_pct_x10)
{
    enum dg_verdict v;

    if (!g->request_outstanding)
        v = DG_REJECT_NO_REQUEST;
    else if (seq_echo != g->outstanding_seq)
        v = DG_REJECT_SEQ;
    else if (sample_ns > now_ns)
        v = DG_REJECT_FUTURE;
    else if (now_ns - sample_ns > g->max_age_ns)
        v = DG_REJECT_TOO_OLD;
    else if (!g->available && sample_ns <= g->loss_detected_ns)
        v = DG_REJECT_PRE_OUTAGE;
    else if (g->available && sample_ns < g->accepted_sample_ns)
        v = DG_REJECT_PRE_OUTAGE; /* never step backwards in time */
    else
        v = DG_ACCEPT;

    /* A matching reply closes the request whatever the verdict. A reply for
     * some other request leaves the current one open. */
    if (v != DG_REJECT_SEQ && v != DG_REJECT_NO_REQUEST)
        g->request_outstanding = 0;

    if (v == DG_ACCEPT) {
        if (!g->available && g->n_accept > 0)
            g->n_restore++; /* shown before, lost, now back */
        g->available = 1;
        g->cause = DG_CAUSE_NONE;
        g->accepted_sample_ns = sample_ns;
        g->range_km_x10 = range_km_x10;
        g->soc_pct_x10 = soc_pct_x10;
        g->n_accept++;
    } else {
        g->n_reject++;
    }
    return v;
}

void dg_guard_on_error(struct dg_guard *g, uint64_t now_ns, enum dg_cause cause)
{
    g->request_outstanding = 0;
    lose(g, now_ns, cause);
}

int dg_guard_tick(struct dg_guard *g, uint64_t now_ns)
{
    if (g->available && now_ns > g->accepted_sample_ns &&
        now_ns - g->accepted_sample_ns > g->max_age_ns) {
        lose(g, now_ns, DG_CAUSE_AGE);
        return 1;
    }
    return 0;
}

const char *dg_verdict_name(enum dg_verdict v)
{
    switch (v) {
    case DG_ACCEPT: return "accept";
    case DG_REJECT_SEQ: return "reject_seq";
    case DG_REJECT_NO_REQUEST: return "reject_no_request";
    case DG_REJECT_PRE_OUTAGE: return "reject_pre_outage";
    case DG_REJECT_TOO_OLD: return "reject_too_old";
    case DG_REJECT_FUTURE: return "reject_future";
    }
    return "unknown";
}

const char *dg_cause_name(enum dg_cause c)
{
    switch (c) {
    case DG_CAUSE_NONE: return "none";
    case DG_CAUSE_STARTUP: return "startup";
    case DG_CAUSE_AGE: return "age";
    case DG_CAUSE_TIMEOUT: return "timeout";
    case DG_CAUSE_SERVICE_GONE: return "service_gone";
    case DG_CAUSE_NO_SERVICE: return "no_service";
    case DG_CAUSE_OTHER: return "other";
    }
    return "unknown";
}
