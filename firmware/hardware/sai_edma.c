/* SPDX-License-Identifier: MIT */
#include "sai_edma.h"

void suf_sai_edma_init(suf_sai_edma_t *dma, const suf_sai_dma_ops_t *ops, bool hw_verified) {
    if (dma == NULL) {
        return;
    }
    suf_memset(dma, 0u, sizeof(*dma));
    dma->ops = ops;
    dma->hw_verified = hw_verified;
#if defined(SUF_HOST_TEST)
    dma->bufs = &dma->fallback_bufs;
#else
    dma->bufs = NULL;
#endif
}

void suf_sai_edma_attach_buffers(suf_sai_edma_t *dma, suf_sai_dma_buffers_t *bufs) {
    if (dma == NULL || dma->fault || dma->tx_running || dma->rx_running) {
        return;
    }
    dma->next_tx_buf = 0u;
    dma->next_rx_buf = 0u;
    dma->tx_busy[0] = false;
    dma->tx_busy[1] = false;
    dma->rx_busy[0] = false;
    dma->rx_busy[1] = false;
    dma->rx_token[0] = 0u;
    dma->rx_token[1] = 0u;
    dma->bufs = bufs;
    if (bufs != NULL) {
        suf_memset(bufs, 0u, sizeof(*bufs));
    }
}

bool suf_sai_edma_start(suf_sai_edma_t *dma, bool tx, bool rx) {
    if (dma == NULL || !dma->hw_verified || dma->ops == NULL || dma->bufs == NULL || dma->fault) {
        return false;
    }
    bool start_tx = tx && !dma->tx_running;
    bool start_rx = rx && !dma->rx_running;
    if (!start_tx && !start_rx) {
        return true;
    }
    if (dma->ops->start == NULL || dma->ops->stop == NULL ||
        (start_tx && dma->ops->submit_tx == NULL) ||
        (start_rx && dma->ops->submit_rx == NULL) ||
        (start_rx && ((dma->ops->clean_dcache == NULL) !=
                      (dma->ops->invalidate_dcache == NULL)))) {
        return false;
    }
    if (!dma->ops->start(dma->ops->ctx, start_tx, start_rx)) {
        dma->fault = true;
        return false;
    }
    if (start_tx) {
        dma->tx_running = true;
    }
    if (start_rx) {
        dma->rx_running = true;
    }
    return true;
}

void suf_sai_edma_stop(suf_sai_edma_t *dma, bool tx, bool rx) {
    if (dma == NULL) {
        return;
    }
    bool stop_tx = tx && dma->tx_running;
    bool stop_rx = rx && dma->rx_running;
    if ((stop_tx || stop_rx) && dma->ops != NULL && dma->ops->stop != NULL) {
        if (!dma->ops->stop(dma->ops->ctx, stop_tx, stop_rx)) {
            /* The peripheral may still own the memory. Never wipe or rearm
             * a slot with unresolved ownership. Quarantine until reset. */
            dma->fault = true;
            if (stop_tx) dma->tx_running = false;
            if (stop_rx) dma->rx_running = false;
            dma->bufs = NULL;
            return;
        }
    }
    if (tx) {
        dma->tx_running = false;
        dma->next_tx_buf = 0u;
        dma->tx_busy[0] = false;
        dma->tx_busy[1] = false;
        if (dma->bufs != NULL) {
            suf_memset(dma->bufs->tx_buf, 0u, sizeof(dma->bufs->tx_buf));
        }
    }
    if (rx) {
        dma->rx_running = false;
        dma->next_rx_buf = 0u;
        dma->rx_busy[0] = false;
        dma->rx_busy[1] = false;
        dma->rx_token[0] = 0u;
        dma->rx_token[1] = 0u;
        if (dma->bufs != NULL) {
            suf_memset(dma->bufs->rx_buf, 0u, sizeof(dma->bufs->rx_buf));
        }
    }
}

bool suf_sai_edma_submit_tx(suf_sai_edma_t *dma, const suf_pcm_stereo_t *frames, size_t count) {
    if (dma == NULL || frames == NULL || count == 0u || count > SUF_SAI_BLOCK_FRAMES) {
        return false;
    }
    if (!dma->hw_verified || !dma->tx_running || dma->fault ||
        dma->ops == NULL || dma->ops->submit_tx == NULL || dma->bufs == NULL) {
        return false;
    }
    uint8_t idx = dma->next_tx_buf;
    if (dma->tx_busy[idx]) {
        return false;
    }
    for (size_t i = 0u; i < count; i++) {
        dma->bufs->tx_buf[idx][2u * i] = frames[i].left;
        dma->bufs->tx_buf[idx][2u * i + 1u] = frames[i].right;
    }
    if (dma->ops->clean_dcache != NULL) {
        dma->ops->clean_dcache(dma->ops->ctx, dma->bufs->tx_buf[idx], count * 2u * sizeof(int16_t));
        dma->cache_cleans++;
    }
    if (!dma->ops->submit_tx(dma->ops->ctx, idx, dma->bufs->tx_buf[idx], count)) {
        return false;
    }
    dma->tx_busy[idx] = true;
    dma->next_tx_buf = (uint8_t)(idx ^ 1u);
    return true;
}

bool suf_sai_edma_submit_rx(suf_sai_edma_t *dma, uint32_t token) {
    if (dma == NULL || token == 0u) {
        return false;
    }
    if (!dma->hw_verified || !dma->rx_running || dma->fault ||
        dma->ops == NULL || dma->ops->submit_rx == NULL || dma->bufs == NULL) {
        return false;
    }
    uint8_t idx = dma->next_rx_buf;
    /* A completion may arrive for the other slot first. Reuse the free
     * slot without ever resubmitting a buffer still owned by DMA. */
    if (dma->rx_busy[idx]) idx ^= 1u;
    if (dma->rx_busy[idx]) return false;
    /* Initialization and privacy wipes can leave dirty lines over the RX slot.
     * Clean the entire aligned slot before handing ownership to DMA. */
    if (dma->ops->clean_dcache != NULL) {
        dma->ops->clean_dcache(dma->ops->ctx, dma->bufs->rx_buf[idx],
                               sizeof(dma->bufs->rx_buf[idx]));
        dma->cache_cleans++;
    }
    dma->rx_token[idx] = token;
    if (!dma->ops->submit_rx(dma->ops->ctx, idx, dma->bufs->rx_buf[idx], SUF_SAI_BLOCK_FRAMES)) {
        dma->rx_token[idx] = 0u;
        return false;
    }
    dma->rx_busy[idx] = true;
    dma->next_rx_buf = (uint8_t)(idx ^ 1u);
    return true;
}

void suf_sai_edma_on_tx_done(suf_sai_edma_t *dma, uint8_t buf_idx, size_t actual_frames) {
    if (dma == NULL || buf_idx >= SUF_SAI_PING_PONG || !dma->tx_busy[buf_idx]) {
        return;
    }
    if (actual_frames > SUF_SAI_BLOCK_FRAMES) {
        actual_frames = SUF_SAI_BLOCK_FRAMES;
    }
    dma->tx_busy[buf_idx] = false;
    dma->completed_tx_frames += (uint32_t)actual_frames;
}

size_t suf_sai_edma_on_rx_done(suf_sai_edma_t *dma, uint8_t buf_idx, uint32_t active_token,
                               size_t actual_frames, int16_t *out_frames, uint32_t *out_token) {
    if (out_token != NULL) {
        *out_token = 0u;
    }
    if (dma == NULL || dma->bufs == NULL || buf_idx >= SUF_SAI_PING_PONG) {
        return 0u;
    }
    if (dma->ops != NULL && dma->ops->invalidate_dcache != NULL) {
        dma->ops->invalidate_dcache(dma->ops->ctx, dma->bufs->rx_buf[buf_idx],
                                    sizeof(dma->bufs->rx_buf[buf_idx]));
        dma->cache_invalidations++;
    }
    uint32_t token = dma->rx_token[buf_idx];
    bool was_busy = dma->rx_busy[buf_idx];
    dma->rx_busy[buf_idx] = false;
    dma->rx_token[buf_idx] = 0u;

    if (!was_busy || token == 0u || token != active_token) {
        suf_memset(dma->bufs->rx_buf[buf_idx], 0u, sizeof(dma->bufs->rx_buf[buf_idx]));
        dma->stale_rx_discarded++;
        return 0u;
    }
    if (actual_frames > SUF_SAI_BLOCK_FRAMES) {
        actual_frames = SUF_SAI_BLOCK_FRAMES;
    }
    if (out_frames != NULL && actual_frames > 0u) {
        suf_memcpy(out_frames, dma->bufs->rx_buf[buf_idx], actual_frames * sizeof(int16_t));
    }
    if (out_token != NULL) {
        *out_token = token;
    }
    suf_memset(dma->bufs->rx_buf[buf_idx], 0u, sizeof(dma->bufs->rx_buf[buf_idx]));
    dma->completed_rx_frames += (uint32_t)actual_frames;
    return actual_frames;
}
