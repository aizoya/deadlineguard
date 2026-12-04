/*
 * dg_range_srv - synthetic EV range service for QNX OS 8.0.
 *
 * Receives DG_MSG_GET_RANGE on a raw QNX channel and replies with a
 * synthetic range reading stamped with CLOCK_MONOTONIC. Fault-injection
 * flags reproduce the failures DeadlineGuard must survive:
 *
 *   --pre-recv-ms N     stall N ms before MsgReceive() (client SEND-blocked)
 *   --post-recv-ms N    stall N ms between receive and reply (REPLY-blocked)
 *   --stall-every K     apply the stall only to every K-th request (default 1)
 *   --stall-after N     serve N requests normally before the first stall
 *   --exit-after-recv N exit after receiving request N, without replying
 *   --replay-stale      reply with the reading cached by a previous instance
 *   --unblock           create the channel with _NTO_CHF_UNBLOCK
 *   --addr-file PATH    where to publish "pid chid" (default /tmp/dg_range.addr)
 *
 * The channel is raw (ChannelCreate) rather than name_attach(), because
 * name_attach() always sets _NTO_CHF_UNBLOCK and the test needs to compare
 * both behaviours.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright 2026 AIZOYA
 */
#include <errno.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <sys/neutrino.h>

#include "dg_proto.h"

struct opts {
    long pre_recv_ms;
    long post_recv_ms;
    long stall_every;
    long stall_after;
    long exit_after_recv;
    int replay_stale;
    int unblock;
    const char *addr_file;
    const char *cache_file;
};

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

static void logf_ts(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void logf_ts(const char *fmt, ...)
{
    va_list ap;
    printf("%" PRIu64 " srv ", now_ns());
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    putchar('\n');
    fflush(stdout);
}

/* Synthetic drive cycle: a 420 km pack that loses range slowly, with a
 * small ripple so successive readings are visibly different. */
static void synth_reading(uint64_t t_ns, uint64_t start_ns,
                          uint32_t *range_x10, uint16_t *soc_x10)
{
    uint64_t s = (t_ns - start_ns) / 1000000000ULL; /* seconds since start */
    uint32_t base = 3870;                           /* 387.0 km */
    uint32_t drop = (uint32_t)(s / 2);              /* 0.1 km every 2 s */
    uint32_t ripple = (uint32_t)((t_ns / 100000000ULL) % 7);
    uint32_t r = base > drop ? base - drop : 0;
    *range_x10 = r + ripple;
    *soc_x10 = (uint16_t)((uint64_t)(*range_x10) * 1000 / 4200);
}

static int parse(int argc, char **argv, struct opts *o)
{
    memset(o, 0, sizeof *o);
    o->stall_every = 1;
    o->addr_file = DG_ADDR_FILE_DEFAULT;
    o->cache_file = DG_SAMPLE_CACHE_DEFAULT;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        const char *v = (i + 1 < argc) ? argv[i + 1] : NULL;
        if (!strcmp(a, "--pre-recv-ms") && v) { o->pre_recv_ms = atol(v); i++; }
        else if (!strcmp(a, "--post-recv-ms") && v) { o->post_recv_ms = atol(v); i++; }
        else if (!strcmp(a, "--stall-every") && v) { o->stall_every = atol(v); i++; }
        else if (!strcmp(a, "--stall-after") && v) { o->stall_after = atol(v); i++; }
        else if (!strcmp(a, "--exit-after-recv") && v) { o->exit_after_recv = atol(v); i++; }
        else if (!strcmp(a, "--addr-file") && v) { o->addr_file = v; i++; }
        else if (!strcmp(a, "--cache-file") && v) { o->cache_file = v; i++; }
        else if (!strcmp(a, "--replay-stale")) o->replay_stale = 1;
        else if (!strcmp(a, "--unblock")) o->unblock = 1;
        else {
            fprintf(stderr, "usage: %s [--pre-recv-ms N] [--post-recv-ms N] "
                    "[--stall-every K] [--stall-after N] [--exit-after-recv N] "
                    "[--replay-stale] [--unblock] [--addr-file P] [--cache-file P]\n",
                    argv[0]);
            return -1;
        }
    }
    if (o->stall_every < 1)
        o->stall_every = 1;
    return 0;
}

static int publish_addr(const char *path, pid_t pid, int chid)
{
    char tmp[256];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f)
        return -1;
    fprintf(f, "%d %d\n", (int)pid, chid);
    if (fclose(f) != 0)
        return -1;
    return rename(tmp, path); /* atomic for readers */
}

static void cache_reading(const char *path, const struct dg_reply *r)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        return;
    fwrite(r, sizeof *r, 1, f);
    fclose(f);
}

static int load_cached(const char *path, struct dg_reply *r)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return -1;
    size_t n = fread(r, sizeof *r, 1, f);
    fclose(f);
    return n == 1 ? 0 : -1;
}

int main(int argc, char **argv)
{
    struct opts o;
    if (parse(argc, argv, &o) != 0)
        return 2;

    const uint64_t start_ns = now_ns();
    struct dg_reply cached;
    int have_cached = o.replay_stale && load_cached(o.cache_file, &cached) == 0;
    if (o.replay_stale && !have_cached)
        logf_ts("warn replay_stale requested but no cache at %s", o.cache_file);

    int chid = ChannelCreate(o.unblock ? _NTO_CHF_UNBLOCK : 0);
    if (chid == -1) {
        perror("ChannelCreate");
        if (errno == EPERM)
            fprintf(stderr, "a public channel needs the PROCMGR_AID_PUBLIC_CHANNEL "
                            "ability: run dg_range_srv as root\n");
        return 1;
    }
    if (publish_addr(o.addr_file, getpid(), chid) != 0) {
        perror("publish addr");
        return 1;
    }
    logf_ts("start pid=%d chid=%d unblock=%d pre_recv_ms=%ld post_recv_ms=%ld "
            "stall_every=%ld stall_after=%ld exit_after_recv=%ld replay_stale=%d",
            (int)getpid(), chid, o.unblock, o.pre_recv_ms, o.post_recv_ms,
            o.stall_every, o.stall_after, o.exit_after_recv, o.replay_stale);

    long n_recv = 0;
    for (;;) {
        /* Stall before receiving: the next client stays SEND-blocked. */
        long next = n_recv + 1;
        int stall_this = next > o.stall_after &&
                         ((next - o.stall_after - 1) % o.stall_every) == 0;
        if (o.pre_recv_ms > 0 && stall_this) {
            logf_ts("stall pre_recv %ld ms", o.pre_recv_ms);
            sleep_ms(o.pre_recv_ms);
        }

        union {
            struct dg_request req;
            struct _pulse pulse;
        } msg;
        struct _msg_info info;
        rcvid_t rcvid = MsgReceive(chid, &msg, sizeof msg, &info);
        if (rcvid == -1) {
            logf_ts("error MsgReceive errno=%d (%s)", errno, strerror(errno));
            sleep_ms(10); /* never spin on a failing channel */
            continue;
        }
        if (rcvid == 0) {
            /* A pulse. With _NTO_CHF_UNBLOCK the kernel tells us a
             * REPLY-blocked client wants out; its rcvid is in the value. */
            if (msg.pulse.code == _PULSE_CODE_UNBLOCK) {
                rcvid_t who = (rcvid_t)msg.pulse.value.sival_long;
                /* rcvids are reused: only fail the request if it is still
                 * the one that asked to be unblocked. */
                struct _msg_info wi;
                if (MsgInfo(who, &wi) == -1 || !(wi.flags & _NTO_MI_UNBLOCK_REQ)) {
                    logf_ts("pulse unblock rcvid=%ld already answered", (long)who);
                    continue;
                }
                int rc = MsgError(who, ETIMEDOUT);
                logf_ts("pulse unblock rcvid=%ld MsgError=%d errno=%d (%s)",
                        (long)who, rc, rc == -1 ? errno : 0,
                        rc == -1 ? strerror(errno) : "ok");
            } else {
                logf_ts("pulse code=%d ignored", msg.pulse.code);
            }
            continue;
        }

        n_recv++;
        if (info.msglen < sizeof msg.req || msg.req.type != DG_MSG_GET_RANGE) {
            MsgError(rcvid, ENOSYS);
            logf_ts("bad request type=%u", msg.req.type);
            continue;
        }

        /* The reading is taken now; any stall below makes it older. */
        struct dg_reply rep;
        memset(&rep, 0, sizeof rep);
        uint64_t t = now_ns();
        rep.seq_echo = msg.req.seq;
        rep.sample_ns = t;
        rep.instance_ns = start_ns;
        synth_reading(t, start_ns, &rep.range_km_x10, &rep.soc_pct_x10);

        if (have_cached) {
            /* Faulty restart: replay the last reading of a previous
             * instance as if it were current. */
            uint32_t seq = rep.seq_echo;
            rep = cached;
            rep.seq_echo = seq;
            rep.instance_ns = start_ns;
        } else {
            cache_reading(o.cache_file, &rep);
        }

        logf_ts("recv seq=%u n=%ld", msg.req.seq, n_recv);

        if (o.exit_after_recv > 0 && n_recv >= o.exit_after_recv) {
            logf_ts("exit after_recv=%ld without reply", n_recv);
            _exit(0);
        }

        if (o.post_recv_ms > 0 && stall_this) {
            logf_ts("stall post_recv %ld ms (client REPLY-blocked)", o.post_recv_ms);
            sleep_ms(o.post_recv_ms);
        }

        if (MsgReply(rcvid, EOK, &rep, sizeof rep) == -1) {
            /* ESRCH: the client is no longer REPLY-blocked (it timed out or
             * died). The late reading is dropped by the kernel. */
            logf_ts("late_reply seq=%u MsgReply errno=%d (%s)", rep.seq_echo,
                    errno, strerror(errno));
        } else {
            logf_ts("reply seq=%u range_x10=%u sample_ns=%" PRIu64 "%s",
                    rep.seq_echo, rep.range_km_x10, rep.sample_ns,
                    have_cached ? " (replayed)" : "");
        }
    }
}
