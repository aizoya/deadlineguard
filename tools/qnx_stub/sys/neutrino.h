/*
 * HOST-ONLY STUB. Not part of the QNX build.
 *
 * Declares the QNX OS 8.0 kernel calls DeadlineGuard uses, with the
 * signatures from the QNX 8.0 C Library Reference, so CI on Linux can
 * type-check the target sources with `gcc -fsyntax-only`. It provides no
 * behaviour. The real header comes from QNX SDP 8.0 (qcc).
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef DG_QNX_STUB_NEUTRINO_H
#define DG_QNX_STUB_NEUTRINO_H
#include <stdint.h>
#include <stddef.h>
#include <signal.h>
#include <sys/types.h>
#include <time.h>

typedef long rcvid_t;
#define EOK 0

union dg_stub_sigval { int sival_int; void *sival_ptr; long sival_long; unsigned long sival_ulong; };
struct _pulse {
    uint16_t type;
    uint16_t subtype;
    int8_t code;
    uint8_t zero[3];
    union dg_stub_sigval value;
    int32_t scoid;
};
struct _msg_info {
    uint32_t nd, srcnd;
    pid_t pid;
    int32_t tid, chid, scoid, coid;
    int16_t priority;
    int16_t flags;
    size_t msglen, srcmsglen, dstmsglen;
};
#define _NTO_MI_UNBLOCK_REQ 0x0100

#define _NTO_CHF_UNBLOCK 0x0002u
#define _NTO_SIDE_CHANNEL 0x40000000u
#define _NTO_COF_CLOEXEC 0x0001
#define _NTO_TIMEOUT_SEND (1u << 6)
#define _NTO_TIMEOUT_REPLY (1u << 7)
#define _PULSE_CODE_UNBLOCK (-32)
#define SIGEV_UNBLOCK_INIT(e) ((e)->sigev_notify = SIGEV_NONE)

int ChannelCreate(unsigned flags);
int ConnectAttach(uint32_t reserved, pid_t pid, int chid, unsigned index, int flags);
int ConnectDetach(int coid);
long MsgSend(int coid, const void *smsg, size_t sbytes, void *rmsg, size_t rbytes);
rcvid_t MsgReceive(int chid, void *msg, size_t bytes, struct _msg_info *info);
int MsgReply(rcvid_t rcvid, long status, const void *msg, size_t bytes);
int MsgError(rcvid_t rcvid, int error);
int MsgInfo(rcvid_t rcvid, struct _msg_info *info);
int TimerTimeout(clockid_t id, uint32_t flags, const struct sigevent *notify,
                 const uint64_t *ntime, uint64_t *otime);
#endif
