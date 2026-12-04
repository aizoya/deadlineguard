/*
 * dg_cockpit - EV range display guarded by deadlines, for QNX OS 8.0.
 *
 * Two threads:
 *   requester  asks dg_range_srv for the range over a QNX channel, with a
 *              kernel timeout (TimerTimeout) armed on every MsgSend().
 *   display    runs at a higher priority, ages the last accepted reading
 *              every tick and shows "Range unavailable" the moment it is
 *              too old, even while the requester is still blocked in the
 *              kernel. It never waits on messaging.
 *
 * The requester reconnects after the service dies and the freshness guard
 * (dg_guard.c) restores the range only from a reading taken after the loss.
 *
 * Options:
 *   --timeout-ms N     kernel timeout for SEND+REPLY (default 200)
 *   --period-ms N      request period (default 100)
 *   --max-age-ms N     oldest reading the display may show (default 300)
 *   --tick-ms N        display tick (default 20)
 *   --reconnect-ms N   wait between reconnect attempts (default 250)
 *   --duration-s N     exit after N seconds and print a summary (default 0 = run)
 *   --addr-file PATH   where the service publishes "pid chid"
 *   --probe-stale-coid after ESRCH, send once more on the same coid and log
 *                      the result before detaching (evidence for EBADF)
 *   --tui              draw a full-screen cockpit panel on stdout
 *   --log PATH         write the event log here (default stdout; with --tui,
 *                      default /tmp/dg_cockpit.log)
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright 2026 AIZOYA
 */
#include <errno.h>
#include <inttypes.h>
#include <pthread.h>
#include <sched.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <sys/neutrino.h>

#include "dg_guard.h"
#include "dg_proto.h"

struct opts {
    long timeout_ms, period_ms, max_age_ms, tick_ms, reconnect_ms, duration_s;
    const char *addr_file;
    const char *log_path;
    int probe_stale_coid;
    int tui;
};

static struct opts O;
static FILE *LOG;
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static struct dg_guard G;

/* Link state for the panel, protected by mu. */
static int link_connected;
static int link_blocked;            /* requester is inside MsgSend() */
static uint64_t link_send_start_ns;
static int last_errno;
static uint32_t last_seq;
static pid_t srv_pid;
static int srv_chid = -1;

static uint64_t now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static void sleep_ms(long ms)
{
    struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };
    while (nanosleep(&ts, &ts) == -1 && errno == EINTR)
        ;
}

static void ev(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void ev(const char *fmt, ...)
{
    va_list ap;
    flockfile(LOG); /* keep each event on one line across threads */
    fprintf(LOG, "%" PRIu64 " cockpit ", now_ns());
    va_start(ap, fmt);
    vfprintf(LOG, fmt, ap);
    va_end(ap);
    fputc('\n', LOG);
    fflush(LOG);
    funlockfile(LOG);
}

static int read_addr(const char *path, pid_t *pid, int *chid)
{
    FILE *f = fopen(path, "r");
    if (!f)
        return -1;
    int p = 0, c = -1;
    int n = fscanf(f, "%d %d", &p, &c);
    fclose(f);
    if (n != 2)
        return -1;
    *pid = (pid_t)p;
    *chid = c;
    return 0;
}

static enum dg_cause cause_for(int err)
{
    switch (err) {
    case ETIMEDOUT: return DG_CAUSE_TIMEOUT;
    case ESRCH:
    case EBADF: return DG_CAUSE_SERVICE_GONE;
    default: return DG_CAUSE_OTHER;
    }
}

static void *requester(void *arg)
{
    (void)arg;
    int coid = -1;
    uint32_t seq = 0;

    for (;;) {
        if (coid == -1) {
            pid_t pid;
            int chid;
            if (read_addr(O.addr_file, &pid, &chid) == 0) {
                coid = ConnectAttach(0, pid, chid, _NTO_SIDE_CHANNEL, _NTO_COF_CLOEXEC);
                if (coid != -1) {
                    pthread_mutex_lock(&mu);
                    link_connected = 1;
                    srv_pid = pid;
                    srv_chid = chid;
                    pthread_mutex_unlock(&mu);
                    ev("connect pid=%d chid=%d coid=%d", (int)pid, chid, coid);
                } else {
                    int e = errno;
                    ev("connect_fail pid=%d chid=%d errno=%d (%s)", (int)pid, chid,
                       e, strerror(e));
                }
            }
            if (coid == -1) {
                pthread_mutex_lock(&mu);
                link_connected = 0;
                dg_guard_on_error(&G, now_ns(), DG_CAUSE_NO_SERVICE);
                pthread_mutex_unlock(&mu);
                sleep_ms(O.reconnect_ms);
                continue;
            }
        }

        struct dg_request req = { DG_MSG_GET_RANGE, 0, ++seq };
        struct dg_reply rep;
        memset(&rep, 0, sizeof rep);

        pthread_mutex_lock(&mu);
        dg_guard_on_request(&G, seq);
        last_seq = seq;
        link_blocked = 1;
        link_send_start_ns = now_ns();
        pthread_mutex_unlock(&mu);

        /* The kernel timeout is one-shot and is cleared by any other kernel
         * call, so it is armed immediately before MsgSend() every time. */
        struct sigevent unblock_ev;
        SIGEV_UNBLOCK_INIT(&unblock_ev);
        uint64_t timeout_ns = (uint64_t)O.timeout_ms * 1000000ULL;
        uint64_t t0 = now_ns();
        long rc;
        if (TimerTimeout(CLOCK_MONOTONIC, _NTO_TIMEOUT_SEND | _NTO_TIMEOUT_REPLY,
                         &unblock_ev, &timeout_ns, NULL) == -1) {
            rc = -1; /* errno set by TimerTimeout */
        } else {
            rc = MsgSend(coid, &req, sizeof req, &rep, sizeof rep);
        }
        int e = (rc == -1) ? errno : 0;
        uint64_t t1 = now_ns();
        double ms = (double)(t1 - t0) / 1e6;

        pthread_mutex_lock(&mu);
        link_blocked = 0;
        last_errno = e;
        if (rc == -1) {
            dg_guard_on_error(&G, t1, cause_for(e));
            pthread_mutex_unlock(&mu);
            ev("send_fail seq=%u errno=%d (%s) elapsed_ms=%.1f", seq, e, strerror(e), ms);
            if (e == ESRCH || e == EBADF) {
                if (O.probe_stale_coid) {
                    struct dg_request probe = { DG_MSG_GET_RANGE, 0, ++seq };
                    struct sigevent pev;
                    SIGEV_UNBLOCK_INIT(&pev);
                    uint64_t pto = timeout_ns;
                    long prc = TimerTimeout(CLOCK_MONOTONIC,
                                            _NTO_TIMEOUT_SEND | _NTO_TIMEOUT_REPLY,
                                            &pev, &pto, NULL);
                    if (prc != -1)
                        prc = MsgSend(coid, &probe, sizeof probe, &rep, sizeof rep);
                    int pe = prc == -1 ? errno : 0;
                    ev("probe_stale_coid seq=%u rc=%ld errno=%d (%s)", probe.seq, prc,
                       pe, pe ? strerror(pe) : "ok");
                }
                ConnectDetach(coid);
                coid = -1;
                pthread_mutex_lock(&mu);
                link_connected = 0;
                pthread_mutex_unlock(&mu);
                ev("detach reason=%s", strerror(e));
                sleep_ms(O.reconnect_ms);
                continue;
            }
        } else {
            enum dg_verdict v = dg_guard_on_reply(&G, t1, rep.seq_echo, rep.sample_ns,
                                                  rep.range_km_x10, rep.soc_pct_x10);
            uint64_t age = t1 > rep.sample_ns ? t1 - rep.sample_ns : 0;
            pthread_mutex_unlock(&mu);
            ev("reply seq=%u echo=%u verdict=%s range_x10=%u sample_age_ms=%.1f "
               "elapsed_ms=%.1f instance_ns=%" PRIu64,
               seq, rep.seq_echo, dg_verdict_name(v), rep.range_km_x10,
               (double)age / 1e6, ms, rep.instance_ns);
        }
        sleep_ms(O.period_ms);
    }
    return NULL;
}

/* Everything the display prints, copied under mu so that no output is
 * written while the lock is held: a stalled terminal must never delay the
 * flip or the requester. */
struct snap {
    struct dg_guard g;
    int connected, blocked;
    uint64_t send_start_ns;
    uint32_t seq;
    pid_t pid;
    int chid;
};

static void take_snap(struct snap *s)
{
    s->g = G;
    s->connected = link_connected;
    s->blocked = link_blocked;
    s->send_start_ns = link_send_start_ns;
    s->seq = last_seq;
    s->pid = srv_pid;
    s->chid = srv_chid;
}

static void draw_panel(const struct snap *S, uint64_t now)
{
    /* Plain ANSI so it works on any QNX console. */
    const struct dg_guard *g = &S->g;
    const int avail = g->available;
    char big[64];
    if (avail)
        snprintf(big, sizeof big, "%5u.%u km", g->range_km_x10 / 10, g->range_km_x10 % 10);
    else
        snprintf(big, sizeof big, "RANGE UNAVAILABLE");

    double age_ms = avail && now > g->accepted_sample_ns
                        ? (double)(now - g->accepted_sample_ns) / 1e6 : 0.0;
    int bar = (int)(age_ms * 30.0 / (double)O.max_age_ms);
    if (bar > 30) bar = 30;
    char barbuf[32];
    for (int i = 0; i < 30; i++)
        barbuf[i] = i < bar ? '#' : '.';
    barbuf[30] = 0;

    double blocked_ms = S->blocked ? (double)(now - S->send_start_ns) / 1e6 : 0.0;

    printf("\033[H\033[2J");
    printf("+--------------------------------------------------+\n");
    printf("|  AIZOYA DeadlineGuard            QNX OS 8.0      |\n");
    printf("+--------------------------------------------------+\n");
    printf("|                                                  |\n");
    printf("|   %s%-24s\033[0m                       |\n",
           avail ? "\033[1;32m" : "\033[1;31m", big);
    if (avail)
        printf("|   state of charge %3u.%u %%                        |\n",
               g->soc_pct_x10 / 10, g->soc_pct_x10 % 10);
    else
        printf("|   cause: %-12s                            |\n", dg_cause_name(g->cause));
    printf("|                                                  |\n");
    printf("|   age  [%s] %6.1f ms   |\n", barbuf, age_ms);
    printf("|   limit %ld ms   timeout %ld ms                    |\n",
           O.max_age_ms, O.timeout_ms);
    printf("|   link  %-10s %-14s            |\n",
           S->connected ? "connected" : "searching",
           S->blocked ? (blocked_ms > (double)O.timeout_ms ? "STUCK IN KERNEL" : "waiting")
                        : "idle");
    printf("|   service pid %-6d chid %-4d seq %-8u      |\n",
           (int)S->pid, S->chid, S->seq);
    printf("|   ok %-6u rejected %-5u lost %-4u restored %-4u|\n",
           g->n_accept, g->n_reject, g->n_loss, g->n_restore);
    printf("+--------------------------------------------------+\n");
    fflush(stdout);
}

static void *display(void *arg)
{
    (void)arg;
    int shown = -1; /* -1 = nothing drawn yet */
    uint64_t last_draw = 0;
    const uint64_t tick_ns = (uint64_t)O.tick_ms * 1000000ULL;
    struct timespec next;
    clock_gettime(CLOCK_MONOTONIC, &next);
    for (;;) {
        uint64_t now = now_ns();
        struct snap S;
        pthread_mutex_lock(&mu);
        dg_guard_tick(&G, now);
        take_snap(&S);
        pthread_mutex_unlock(&mu);

        const struct dg_guard *g = &S.g;
        int avail = g->available;
        int changed = avail != shown;
        if (changed) {
            if (avail)
                ev("DISPLAY range=%u.%u km soc=%u.%u%% sample_age_ms=%.1f",
                   g->range_km_x10 / 10, g->range_km_x10 % 10, g->soc_pct_x10 / 10,
                   g->soc_pct_x10 % 10, (double)(now - g->accepted_sample_ns) / 1e6);
            else if (shown == 1)
                ev("DISPLAY Range unavailable cause=%s detect_ms_after_sample=%.1f "
                   "requester_blocked=%d",
                   dg_cause_name(g->cause),
                   (double)(g->loss_detected_ns - g->accepted_sample_ns) / 1e6,
                   S.blocked);
            else
                ev("DISPLAY Range unavailable cause=%s", dg_cause_name(g->cause));
            shown = avail;
        }
        /* Redraw at once on a change, so the panel never lags the guard. */
        if (O.tui && (changed || now - last_draw > 100000000ULL)) {
            draw_panel(&S, now);
            last_draw = now;
        }

        /* Absolute deadlines: the tick does not drift with the work above. */
        uint64_t nn = (uint64_t)next.tv_nsec + tick_ns;
        next.tv_sec += (time_t)(nn / 1000000000ULL);
        next.tv_nsec = (long)(nn % 1000000000ULL);
        while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL) == EINTR)
            ;
    }
    return NULL;
}

static int parse(int argc, char **argv)
{
    O.timeout_ms = 200;
    O.period_ms = 100;
    O.max_age_ms = 300;
    O.tick_ms = 20;
    O.reconnect_ms = 250;
    O.addr_file = DG_ADDR_FILE_DEFAULT;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        const char *v = (i + 1 < argc) ? argv[i + 1] : NULL;
        if (!strcmp(a, "--timeout-ms") && v) { O.timeout_ms = atol(v); i++; }
        else if (!strcmp(a, "--period-ms") && v) { O.period_ms = atol(v); i++; }
        else if (!strcmp(a, "--max-age-ms") && v) { O.max_age_ms = atol(v); i++; }
        else if (!strcmp(a, "--tick-ms") && v) { O.tick_ms = atol(v); i++; }
        else if (!strcmp(a, "--reconnect-ms") && v) { O.reconnect_ms = atol(v); i++; }
        else if (!strcmp(a, "--duration-s") && v) { O.duration_s = atol(v); i++; }
        else if (!strcmp(a, "--addr-file") && v) { O.addr_file = v; i++; }
        else if (!strcmp(a, "--log") && v) { O.log_path = v; i++; }
        else if (!strcmp(a, "--probe-stale-coid")) O.probe_stale_coid = 1;
        else if (!strcmp(a, "--tui")) O.tui = 1;
        else {
            fprintf(stderr, "usage: %s [--timeout-ms N] [--period-ms N] [--max-age-ms N] "
                    "[--tick-ms N] [--reconnect-ms N] [--duration-s N] [--addr-file P] "
                    "[--log P] [--probe-stale-coid] [--tui]\n", argv[0]);
            return -1;
        }
    }
    if (O.timeout_ms < 1 || O.period_ms < 1 || O.max_age_ms < 1 || O.tick_ms < 1 ||
        O.reconnect_ms < 1) {
        fprintf(stderr, "all times must be >= 1 ms\n");
        return -1;
    }
    return 0;
}

static void start_display_thread(pthread_t *t)
{
    /* The display outranks the requester so a busy or blocked requester
     * cannot delay the flip to "Range unavailable". */
    pthread_attr_t at;
    struct sched_param sp;
    pthread_attr_init(&at);
    pthread_attr_setinheritsched(&at, PTHREAD_EXPLICIT_SCHED);
    pthread_attr_setschedpolicy(&at, SCHED_FIFO);
    sp.sched_priority = 20;
    pthread_attr_setschedparam(&at, &sp);
    int rc = pthread_create(t, &at, display, NULL);
    pthread_attr_destroy(&at);
    if (rc != 0) {
        ev("display_priority_fallback rc=%d (%s)", rc, strerror(rc));
        pthread_create(t, NULL, display, NULL);
    } else {
        ev("display_thread policy=SCHED_FIFO priority=20");
    }
}

int main(int argc, char **argv)
{
    if (parse(argc, argv) != 0)
        return 2;
    if (!O.log_path && O.tui)
        O.log_path = "/tmp/dg_cockpit.log";
    LOG = O.log_path ? fopen(O.log_path, "w") : stdout;
    if (!LOG) {
        perror("log");
        return 1;
    }

    dg_guard_init(&G, (uint64_t)O.max_age_ms * 1000000ULL, now_ns());
    ev("start timeout_ms=%ld period_ms=%ld max_age_ms=%ld tick_ms=%ld addr_file=%s",
       O.timeout_ms, O.period_ms, O.max_age_ms, O.tick_ms, O.addr_file);

    pthread_t td, tr;
    start_display_thread(&td);
    if (pthread_create(&tr, NULL, requester, NULL) != 0) {
        perror("pthread_create requester");
        return 1;
    }

    if (O.duration_s > 0) {
        sleep((unsigned)O.duration_s);
        pthread_mutex_lock(&mu);
        ev("summary accepted=%u rejected=%u lost=%u restored=%u available=%d cause=%s",
           G.n_accept, G.n_reject, G.n_loss, G.n_restore, G.available,
           dg_cause_name(G.cause));
        pthread_mutex_unlock(&mu);
        fflush(LOG);
        _exit(0);
    }
    pthread_join(tr, NULL);
    return 0;
}
