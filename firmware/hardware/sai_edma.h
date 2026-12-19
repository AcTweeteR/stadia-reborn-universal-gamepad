/* SPDX-License-Identifier: MIT */
#ifndef SUF_SAI_EDMA_H
#define SUF_SAI_EDMA_H

#include "../audio/pcm_stream.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SUF_SAI_BLOCK_FRAMES 48u
#define SUF_SAI_PING_PONG    2u

#ifndef SUF_DMA_ALIGN
#define SUF_DMA_ALIGN _Alignas(32)
#endif

#ifndef SUF_DMA_SECTION
#if defined(__arm__) && !defined(SUF_HOST_TEST)
#define SUF_DMA_SECTION __attribute__((section(".ocram_dma")))
#else
#define SUF_DMA_SECTION
#endif
#endif

typedef struct {
    void *ctx;
    bool (*start)(void *ctx, bool tx, bool rx);
    bool (*stop)(void *ctx, bool tx, bool rx);
    void (*clean_dcache)(void *ctx, const void *addr, size_t len);
    void (*invalidate_dcache)(void *ctx, void *addr, size_t len);
    bool (*submit_tx)(void *ctx, uint8_t buf_idx, const int16_t *stereo_frames, size_t frames);
    bool (*submit_rx)(void *ctx, uint8_t buf_idx, int16_t *mono_frames, size_t frames);
} suf_sai_dma_ops_t;

/* 192 B and 96 B per slot: exact multiples of 32-byte Cortex-M7 D-cache lines. */
typedef struct {
    SUF_DMA_ALIGN int16_t tx_buf[SUF_SAI_PING_PONG][SUF_SAI_BLOCK_FRAMES * 2u];
    SUF_DMA_ALIGN int16_t rx_buf[SUF_SAI_PING_PONG][SUF_SAI_BLOCK_FRAMES];
} suf_sai_dma_buffers_t;

/* RT1061 SAI1 + DMAMUX + eDMA ping-pong transfer controller.
 * Run from one serialized context; completion callbacks may execute from the
 * foreground pump after ISR/DMA handoff. Completed frame counters advance only
 * in completion callbacks, never on submission. Place suf_sai_dma_buffers_t
 * instances in .ocram_dma using SUF_DMA_SECTION and attach them via
 * suf_sai_edma_attach_buffers() on ARM targets. */
typedef struct {
    const suf_sai_dma_ops_t *ops;
    suf_sai_dma_buffers_t *bufs;
    bool hw_verified;
    bool tx_running;
    bool rx_running;
    bool fault;
    uint32_t completed_tx_frames;
    uint32_t completed_rx_frames;
    uint32_t stale_rx_discarded;
    uint32_t cache_cleans;
    uint32_t cache_invalidations;
    uint32_t rx_token[SUF_SAI_PING_PONG];
    uint8_t next_tx_buf;
    uint8_t next_rx_buf;
    bool tx_busy[SUF_SAI_PING_PONG];
    bool rx_busy[SUF_SAI_PING_PONG];
#if defined(SUF_HOST_TEST)
    suf_sai_dma_buffers_t fallback_bufs;
#endif
} suf_sai_edma_t;

void suf_sai_edma_init(suf_sai_edma_t *dma, const suf_sai_dma_ops_t *ops, bool hw_verified);
void suf_sai_edma_attach_buffers(suf_sai_edma_t *dma, suf_sai_dma_buffers_t *bufs);
bool suf_sai_edma_start(suf_sai_edma_t *dma, bool tx, bool rx);
void suf_sai_edma_stop(suf_sai_edma_t *dma, bool tx, bool rx);
bool suf_sai_edma_submit_tx(suf_sai_edma_t *dma, const suf_pcm_stereo_t *frames, size_t count);
bool suf_sai_edma_submit_rx(suf_sai_edma_t *dma, uint32_t token);
void suf_sai_edma_on_tx_done(suf_sai_edma_t *dma, uint8_t buf_idx, size_t actual_frames);
size_t suf_sai_edma_on_rx_done(suf_sai_edma_t *dma, uint8_t buf_idx, uint32_t active_token,
                               size_t actual_frames, int16_t *out_frames, uint32_t *out_token);

#ifdef __cplusplus
}
#endif

#endif /* SUF_SAI_EDMA_H */
