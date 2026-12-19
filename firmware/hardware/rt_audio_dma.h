/* SPDX-License-Identifier: MIT */
#pragma once
#include "sai_edma.h"

/* eDMA hardware layout, RT1061. Run in the cooperative thread, IRQs off
 * for these channels. No command ever targets all channels. */
typedef struct {
    uint32_t src;
    uint16_t soff, attr;
    uint32_t nbytes;
    int32_t slast;
    uint32_t dst;
    uint16_t doff, citer;
    int32_t dlast;
    uint16_t csr, biter;
} suf_rt_tcd_t;

typedef struct {
    volatile uint32_t *mux, *errors, *requests;
    volatile uint8_t *disable, *enable, *clear_done;
    volatile suf_rt_tcd_t *tcd;
} suf_rt_dma_io_t;

typedef struct {
    uint32_t addr;
    uint16_t frames;
    uint8_t slot;
} suf_rt_block_t;
typedef struct {
    suf_rt_block_t fifo[2];
    uint32_t since_ms;
    uint8_t channel, count;
    bool running, rx, failed;
} suf_rt_lane_t;

bool suf_rt_lane_start(suf_rt_lane_t *, const suf_rt_dma_io_t *, unsigned channel, bool rx);
bool suf_rt_lane_submit(suf_rt_lane_t *, const suf_rt_dma_io_t *, unsigned slot,
                        uintptr_t addr, size_t frames, uint32_t now);
int suf_rt_lane_poll(suf_rt_lane_t *, const suf_rt_dma_io_t *, uint32_t now, suf_rt_block_t *done);
bool suf_rt_lane_stop(suf_rt_lane_t *, const suf_rt_dma_io_t *);
