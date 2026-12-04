/*
 * DeadlineGuard - wire format shared by the range service and the cockpit.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright 2026 AIZOYA
 */
#ifndef DG_PROTO_H
#define DG_PROTO_H

#include <stdint.h>

#define DG_MSG_GET_RANGE 0x4447u /* "DG" */
#define DG_ADDR_FILE_DEFAULT "/tmp/dg_range.addr"
#define DG_SAMPLE_CACHE_DEFAULT "/tmp/dg_range.last"

/* Request: the cockpit asks for the current range, tagged with a sequence
 * number so a reply can be matched to exactly one request. */
struct dg_request {
    uint16_t type; /* DG_MSG_GET_RANGE */
    uint16_t reserved;
    uint32_t seq;
};

/* Reply: the service echoes the sequence number and stamps the reading with
 * the CLOCK_MONOTONIC time at which it was measured. */
struct dg_reply {
    uint32_t seq_echo;
    uint32_t range_km_x10; /* range in tenths of a kilometre */
    uint64_t sample_ns;    /* CLOCK_MONOTONIC when the reading was taken */
    uint64_t instance_ns;  /* CLOCK_MONOTONIC when this service instance started */
    uint16_t soc_pct_x10;  /* state of charge, tenths of a percent */
    uint16_t reserved;
    uint32_t reserved2;
};

#endif /* DG_PROTO_H */
