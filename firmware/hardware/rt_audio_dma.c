/* SPDX-License-Identifier: MIT */
#include "rt_audio_dma.h"
#include <stddef.h>

_Static_assert(sizeof(suf_rt_tcd_t) == 32 && offsetof(suf_rt_tcd_t, dst) == 16 &&
               offsetof(suf_rt_tcd_t, csr) == 28, "RT1061 TCD layout");
enum { ACTIVE = 0x40, DONE = 0x80, DREQ = 8, ATTR_16_16 = 0x101 };
static void barrier(void) {
#if defined(__arm__)
    __asm__ volatile ("dsb sy" ::: "memory");
#endif
}

bool suf_rt_lane_start(suf_rt_lane_t *l, const suf_rt_dma_io_t *io, unsigned ch, bool rx) {
    if (!l || !io || !io->mux || !io->errors || !io->requests || !io->disable ||
        !io->enable || !io->clear_done || !io->tcd || l->running || l->failed || ch >= 32)
        return false;
    if (io->mux[ch] || ((*io->requests | *io->errors) & (1u << ch)) ||
        (io->tcd[ch].csr & ACTIVE)) return false;
    *l = (suf_rt_lane_t){ .channel=(uint8_t)ch, .rx=rx, .running=true };
    io->mux[ch] = 0x80000000u | (rx ? 19u : 20u);
    return true;
}

static bool arm_head(suf_rt_lane_t *l, const suf_rt_dma_io_t *io, uint32_t now) {
    const unsigned ch = l->channel;
    const suf_rt_block_t b = l->fifo[0];
    volatile suf_rt_tcd_t *t = &io->tcd[ch];
    if ((t->csr & ACTIVE) || ((*io->errors | *io->requests) & (1u << ch))) return false;
    *io->clear_done = (uint8_t)ch;
    barrier();
    t->csr = 0;
    t->src = l->rx ? 0x403840a0u : b.addr;
    t->dst = l->rx ? b.addr : 0x40384020u;
    t->soff = l->rx ? 0 : 2;
    t->doff = l->rx ? 2 : 0;
    t->attr = ATTR_16_16;
    t->nbytes = 2;
    t->slast = 0;
    t->dlast = 0;
    /* RMR masks the second slot on RX. TX sends both interleaved words. */
    t->biter = (uint16_t)(b.frames * (l->rx ? 1u : 2u));
    t->citer = t->biter;
    t->csr = DREQ;
    l->since_ms = now;
    barrier();
    *io->enable = (uint8_t)ch;
    return true;
}

bool suf_rt_lane_submit(suf_rt_lane_t *l, const suf_rt_dma_io_t *io, unsigned slot,
                        uintptr_t addr, size_t frames, uint32_t now) {
    if (!l || !io || !l->running || l->failed || l->count >= 2 || slot >= 2 ||
        !frames || frames > SUF_SAI_BLOCK_FRAMES || (addr & 31u) ||
        addr < 0x20200000u || addr > 0x20220000u - frames * (l->rx ? 2u : 4u)) return false;
    const size_t width = l->rx ? 2u : 4u;
    for (unsigned i=0; i<l->count; i++) {
        const suf_rt_block_t other = l->fifo[i];
        if (other.slot == slot ||
            (other.addr < addr + frames * width && addr < other.addr + other.frames * width))
            return false;
    }
    l->fifo[l->count++] = (suf_rt_block_t){(uint32_t)addr,(uint16_t)frames,(uint8_t)slot};
    if (l->count == 1 && !arm_head(l,io,now)) {
        l->failed = true;
        l->count = 0;
        return false;
    }
    return true;
}

int suf_rt_lane_poll(suf_rt_lane_t *l, const suf_rt_dma_io_t *io, uint32_t now, suf_rt_block_t *done) {
    if (!l || !io || !done || l->failed) return -1;
    if (!l->running || !l->count) return 0;
    uint16_t status = io->tcd[l->channel].csr;
    if (*io->errors & (1u << l->channel)) goto fault;
    if ((status & (ACTIVE | DONE)) != DONE) {
        if ((uint32_t)(now - l->since_ms) >= 8u) goto fault;
        return 0;
    }
    barrier();
    *done = l->fifo[0];
    *io->clear_done = l->channel;
    if (--l->count) {
        l->fifo[0] = l->fifo[1];
        if (!arm_head(l,io,now)) goto fault;
    }
    return 1;
fault:
    l->failed = true;
    return -1;
}

bool suf_rt_lane_stop(suf_rt_lane_t *l, const suf_rt_dma_io_t *io) {
    if (!l || !io) return false;
    if (!l->running) return !l->failed;
    const unsigned ch = l->channel;
    *io->disable = (uint8_t)ch;
    io->mux[ch] = 0;
    barrier();
    l->running = false;
    l->count = 0;
    for (unsigned n=0; n<1024; ++n) {
        if (!(io->tcd[ch].csr & ACTIVE)) {
            *io->clear_done = (uint8_t)ch;
            barrier();
            return true;
        }
    }
    l->failed = true;
    return false;
}
