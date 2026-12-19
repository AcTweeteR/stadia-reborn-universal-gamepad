/* SPDX-License-Identifier: MIT */
#include "rt_pwm.h"

/* RT1061 FlexPWM4 SM2/3 A. GPIO enables must already be inactive.
 * Keep all fault inputs mapped. Never acknowledge or bypass a hardware fault.
 * Only these two submodules may be owned by this backend. */
#define REG(off) (p->regs[(off)/2])
#define SM(n,off) REG((n)*0x60u + (off))
enum { OUTEN=0x180, MASK=0x182, MCTRL=0x188, FSTS=0x18e,
       CHANNELS=0xc00, OWNED_OUTPUTS=0xccc, LDOK=12 };

static bool trip(suf_pwm_t *p) {
    p->failed = true;
    p->gate(0, false);
    p->gate(1, false);
    p->driving = false;
    if (p->configured) {
        REG(OUTEN) &= (uint16_t)~CHANNELS;
        REG(MCTRL) &= (uint16_t)~CHANNELS;
    }
    return false;
}

static bool ready(const suf_pwm_t *p) {
    return !(REG(FSTS) & 0x0f0fu) && !(REG(MASK) & CHANNELS) &&
        !(REG(MCTRL) & LDOK) && !p->failed;
}

bool suf_pwm_init(suf_pwm_t *p, volatile uint16_t *regs, void (*gate)(unsigned, bool), uint32_t ipg) {
    if (!p || !regs || !gate || p->configured || p->failed) return false;
    p->regs = regs;
    p->gate = gate;
    gate(0, false);
    gate(1, false);
    /* 30 kHz, IPG / 8. Reject impossible clocks instead of guessing. */
    if (ipg < 24000000u || ipg > 150000000u || !ready(p) ||
        (REG(MCTRL) & CHANNELS) || (REG(OUTEN) & OWNED_OUTPUTS)) return trip(p);
    p->period = (uint16_t)((ipg + 120000u) / 240000u);
    for (unsigned n=2; n<=3; ++n) {
        SM(n,0x04) = 1u << 13; /* independent A/B */
        SM(n,0x06) = (1u << 10) | (3u << 4) | 4u;
        SM(n,0x02) = 0;
        SM(n,0x0a) = p->period / 2;
        SM(n,0x0e) = p->period - 1;
        SM(n,0x12) = 0;
        SM(n,0x16) = 0;
        SM(n,0x22) = 0;
        SM(n,0x2c) |= 15u;
    }
    p->configured = true;
    return true;
}

bool suf_pwm_apply(suf_pwm_t *p, uint16_t left, uint16_t right, uint32_t now) {
    if (!p || !p->configured || p->failed) return false;
    if (left > 1000 || right > 1000 || !ready(p)) return trip(p);
    const uint16_t values[2] = {left,right};
    uint16_t run = 0;
    for (unsigned i=0; i<2; ++i) {
        unsigned n = 2+i;
        if ((SM(n,0x2c) & 15u) != 15u) return trip(p);
        if (!values[i]) p->gate(i,false);
        else run |= 1u << (8+n);
        /* Bound the top end, with no minimum boost for low amplitude. */
        SM(n,0x16) = (uint16_t)((uint32_t)p->period * values[i] * 9u / 10000u);
        if (!SM(n,0x16)) {
            p->gate(i,false);
            run &= (uint16_t)~(1u << (8+n));
        }
    }
    REG(MCTRL) |= LDOK;
    REG(OUTEN) = (REG(OUTEN) & ~CHANNELS) | run;
    REG(MCTRL) = (REG(MCTRL) & ~(CHANNELS | 0xffu)) | run;
    p->last_update = now;
    p->driving = run != 0;
    if (REG(FSTS) & 0x0f0fu) return trip(p);
    for (unsigned i=0; i<2; ++i)
        if (run & (1u << (10+i))) p->gate(i,true);
    if (p->failed || (REG(FSTS) & 0x0f0fu)) return trip(p);
    return true;
}

void suf_pwm_watchdog(suf_pwm_t *p, uint32_t now) {
    if (p && p->configured && p->driving &&
        ((uint32_t)(now - p->last_update) >= 50u || (REG(FSTS) & 0x0f0fu)))
        (void)trip(p);
}
