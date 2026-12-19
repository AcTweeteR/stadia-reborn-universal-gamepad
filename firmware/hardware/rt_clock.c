/* SPDX-License-Identifier: MIT */
#include "rt_clock.h"

#define XTAL 24000000u
#define BYPASS (1u << 16)
#define LOCK (1u << 31)

static uint32_t pll(uint32_t control, uint32_t multiplier) {
    if (control & BYPASS)
        return (control & (3u << 14)) ? 0u : XTAL;
    return (control & LOCK) ? XTAL * multiplier : 0u;
}

bool suf_rt_clock_decode(const suf_rt_clock_regs_t *r, suf_rt_clocks_t *out) {
    if (!out) return false;
    *out = (suf_rt_clocks_t){0};
    if (!r) return false;
    uint32_t rate = 0;
    if (r->cbcdr & (1u << 25)) {
        switch ((r->cbcmr >> 12) & 3u) {
        case 0: rate = pll(r->usb, (r->usb & 2u) ? 22u : 20u); break;
        case 1: rate = XTAL; break;
        case 2: rate = pll(r->sys | BYPASS, 0); break;
        default: return false;
        }
        rate /= 1u + ((r->cbcdr >> 27) & 7u);
    } else {
        unsigned sel = (r->cbcmr >> 18) & 3u;
        if (sel == 3u) {
            uint32_t div = r->arm & 127u;
            if (!(r->arm & BYPASS) && (div < 54u || div > 108u)) return false;
            rate = pll(r->arm, div);
            if (!(r->arm & BYPASS)) rate /= 2u;
            rate /= 1u + (r->cacrr & 7u);
        } else {
            rate = pll(r->sys, (r->sys & 1u) ? 22u : 20u);
            if (!rate) return false;
            if (!(r->sys & BYPASS) && r->num) {
                if (r->num >= r->denom || r->denom > 0x3fffffffu) return false;
                rate += (uint32_t)(((uint64_t)XTAL * r->num) / r->denom);
            }
            if (sel) {
                uint32_t pfd = r->pfd >> (sel == 1u ? 16u : 0u);
                uint32_t frac = pfd & 63u;
                if ((pfd & 128u) || frac < 12u || frac > 35u) return false;
                rate = (uint32_t)(((uint64_t)rate * 18u) / frac);
            }
        }
    }
    rate /= 1u + ((r->cbcdr >> 10) & 7u);
    if (rate < 1000000u || rate > 600000000u) return false;
    out->core = rate;
    out->ipg = rate / (1u + ((r->cbcdr >> 8) & 3u));
    return true;
}
