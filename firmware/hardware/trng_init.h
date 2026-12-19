/* SPDX-License-Identifier: MIT */
#pragma once
#include "trng_read.h"

typedef void (*suf_trng_write_fn)(void *, unsigned, uint32_t);

/* RT1061 only. Values checked by running MCUXpresso TRNG_GetDefaultConfig
 * and TRNG_Init over a zeroed register bank (SDK 8a289764). Bit 6 is a
 * reset strobe, bit 12 W1C. Never alter SEC_CFG or any lock. */
static inline bool suf_trng_configure(suf_trng_read_fn rd, suf_trng_write_fn wr, void *ctx) {
    enum { PROGRAM = 1u << 16, RESET_DEFAULTS = 1u << 6, ERROR = 1u << 12,
           RAW_SAMPLE = 1, LOCKED = 2, TEST_OUTPUT = 1u << 11 };
    if (!rd || !wr || (rd(ctx, 0xa0) & LOCKED) || (rd(ctx, 0) & TEST_OUTPUT)) return false;
    wr(ctx, 0, PROGRAM | RESET_DEFAULTS | ERROR);
    if (!(rd(ctx, 0) & PROGRAM)) return false;
    /* SCMISC, poker range/max, sample delay+size, sparse limit, frequency
       min/max, monobit and the six run length checks. STATUS is read-only. */
    static const uint32_t limits[] = {
        0x10020u, 570u, 1600u, (3200u<<16) | 512u, 63u, 1600u, 30000u,
        (122u<<16) | 317u, (80u<<16) | 107u, (55u<<16) | 62u,
        (39u<<16) | 39u, (26u<<16) | 26u, (18u<<16) | 18u, (17u<<16) | 17u
    };
    for (unsigned i=0; i<sizeof(limits)/sizeof(limits[0]); ++i)
        wr(ctx, 4u*(i+1), limits[i]);
    wr(ctx, 0, PROGRAM | RAW_SAMPLE);
    if ((rd(ctx, 0) & (ERROR | PROGRAM | TEST_OUTPUT | 3u)) != (PROGRAM | RAW_SAMPLE))
        return false;
    wr(ctx, 0, RAW_SAMPLE);
    (void)rd(ctx, 0x7c);
    (void)rd(ctx, 0x40);
    return (rd(ctx, 0) & (ERROR | PROGRAM | TEST_OUTPUT | 3u)) == RAW_SAMPLE;
}
