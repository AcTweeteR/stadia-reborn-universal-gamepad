/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    volatile uint32_t *pll, *num, *denom, *misc2, *mux, *div, *gpr1, *ccgr5;
    void (*wait_cycle)(void);
} suf_sai_clock_io_t;
bool suf_sai_clock_prepare(const suf_sai_clock_io_t *io);
bool suf_sai_clock_valid(const suf_sai_clock_io_t *io);
