/* SPDX-License-Identifier: MIT */
#include "rt_sai_clock.h"

/* RT1061 PLL4 with 24 MHz reference. 24 MHz * (32 + 96/125) / 8 / 8
 * gives a 256 fs master clock at 48 kHz. Never retune a live PLL. */
#define LOCK (1u << 31)
#define BYPASS (1u << 16)
#define POWER_DOWN (1u << 12)
#define ENABLE (1u << 13)
#define PLL_FIELDS (0x7fu | (3u << 19) | (3u << 14) | BYPASS | POWER_DOWN | ENABLE)
#define PLL_CONFIG (32u | (2u << 19) | ENABLE)
#define EXTRA_DIV ((1u << 15) | (1u << 23))
#define SAI_GATE (3u << 18)
#define MCLK_DIR (1u << 19)
#define DIV_MASK 0x1ffu
#define DIV_VALUES ((7u << 6) | 7u)

static bool complete(const suf_sai_clock_io_t *io) {
    return io && io->pll && io->num && io->denom && io->misc2 && io->mux &&
           io->div && io->gpr1 && io->ccgr5 && io->wait_cycle;
}

static bool source_valid(const suf_sai_clock_io_t *io) {
    return (*io->pll & (PLL_FIELDS | LOCK)) == (PLL_CONFIG | LOCK) &&
           !(*io->misc2 & EXTRA_DIV) && *io->denom != 0u &&
           (uint64_t)*io->num * 125u == (uint64_t)*io->denom * 96u;
}

bool suf_sai_clock_valid(const suf_sai_clock_io_t *io) {
    return complete(io) && source_valid(io) && (*io->mux & (3u<<10)) == (2u<<10) &&
        (*io->div & DIV_MASK) == DIV_VALUES && (*io->gpr1 & (MCLK_DIR | 7u)) == MCLK_DIR &&
        (*io->ccgr5 & SAI_GATE) == SAI_GATE;
}

bool suf_sai_clock_prepare(const suf_sai_clock_io_t *io) {
    if (!complete(io)) return false;
    const uint32_t initial = *io->pll, num = *io->num, den = *io->denom, misc = *io->misc2;
    const bool own = (initial & (POWER_DOWN | ENABLE | LOCK)) == POWER_DOWN;
    if (!own && !source_valid(io)) return false;
    if (own) {
        *io->pll = initial | BYPASS;
        *io->num = 96;
        *io->denom = 125;
        *io->misc2 = misc & ~EXTRA_DIV;
        *io->pll = (initial & ~PLL_FIELDS) | PLL_CONFIG | BYPASS;
        for (unsigned i=0; i<100000u && !(*io->pll & LOCK); i++) io->wait_cycle();
        if (*io->pll & LOCK) *io->pll &= ~BYPASS;
        if (!source_valid(io)) {
            *io->pll = initial;
            *io->num = num;
            *io->denom = den;
            *io->misc2 = misc;
            return false;
        }
    }
    const uint32_t old_gate = *io->ccgr5, old_mux = *io->mux, old_div = *io->div, old_gpr = *io->gpr1;
    *io->ccgr5 &= ~SAI_GATE;
    *io->div = (old_div & ~DIV_MASK) | DIV_VALUES;
    *io->mux = (old_mux & ~(3u << 10)) | (2u << 10);
    *io->gpr1 = (old_gpr & ~7u) | MCLK_DIR;
    *io->ccgr5 = old_gate | SAI_GATE;
    io->wait_cycle();
    if (suf_sai_clock_valid(io)) return true;
    *io->ccgr5 &= ~SAI_GATE;
    *io->gpr1 = old_gpr;
    *io->mux = old_mux;
    *io->div = old_div;
    *io->ccgr5 = old_gate;
    if (own) {
        *io->pll = initial;
        *io->num = num;
        *io->denom = den;
        *io->misc2 = misc;
    }
    return false;
}
