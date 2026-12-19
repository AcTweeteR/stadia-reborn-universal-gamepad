/* SPDX-License-Identifier: MIT */
#include "runtime.h"
#include "../hardware/hal_rt1061.h"

static suf_runtime_t g_runtime;

int main(void) {
    if (!suf_runtime_init(&g_runtime, hal_rt1061_board_ops())) {
        return 1;
    }
    for (;;) {
        suf_runtime_tick(&g_runtime);
    }
}
