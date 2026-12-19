/* SPDX-License-Identifier: MIT */
#include "runtime.h"
#include "../hardware/hal_rt1061.h"

static suf_runtime_t g_runtime;
#if !defined(SUF_BUILD_MINIMAL_USB)
static SUF_DMA_SECTION suf_sai_dma_buffers_t g_sai_dma_buffers;
#endif

int main(void) {
    if (!suf_runtime_init(&g_runtime, hal_rt1061_board_ops())) {
        return 1;
    }
#if !defined(SUF_BUILD_MINIMAL_USB)
    suf_runtime_attach_sai_dma_buffers(&g_runtime, &g_sai_dma_buffers);
#endif
    for (;;) {
        suf_runtime_tick(&g_runtime);
    }
}
