/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdint.h>
#include <stdbool.h>

/* CCM snapshot. Assumes the board's 24 MHz crystal. No PLL reconfiguration. */
typedef struct {
    uint32_t cbcdr, cbcmr, cacrr, arm, sys, usb, num, denom, pfd;
} suf_rt_clock_regs_t;
typedef struct { uint32_t core, ipg; } suf_rt_clocks_t;
bool suf_rt_clock_decode(const suf_rt_clock_regs_t *r, suf_rt_clocks_t *out);
