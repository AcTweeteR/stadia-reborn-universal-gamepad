/* SPDX-License-Identifier: MIT */
#ifndef SUF_TRNG_READ_H
#define SUF_TRNG_READ_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
/* Precondition: board has configured and validated the generator.
 * Nonblocking: never use stale entropy, software substitutes or partial data.
 * RT1061 MCUXpresso 8a289764: MCTL, ENT[0..15], last-read workaround. */
typedef uint32_t (*suf_trng_read_fn)(void *, unsigned);
static inline bool suf_trng_take(suf_trng_read_fn read_reg, void *ctx,
                                 uint8_t *dst, size_t len) {
    enum { VALID=0x400, ERROR_BITS=0x10000 | 0x1000 | 0x800 | 0x100 };
    if (!dst || !len || len > 64u) return false;
    for (size_t i=0; i<len; ++i) dst[i]=0;
    if (!read_reg || (read_reg(ctx,0) & (VALID | ERROR_BITS)) != VALID) return false;
    for (unsigned i=0; i<16u; ++i) {
        uint32_t word = read_reg(ctx,0x40u + 4u*i);
        for (unsigned j=0; j<4 && 4u*i+j<len; ++j)
            dst[4u*i+j]=(uint8_t)(word >> (8u*j));
    }
    (void)read_reg(ctx,0x40u);
    if (read_reg(ctx,0) & ERROR_BITS) {
        for (size_t i=0; i<len; ++i) dst[i]=0;
        return false;
    }
    return true;
}
#endif
