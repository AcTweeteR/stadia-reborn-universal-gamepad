/* SPDX-License-Identifier: MIT */
#include "wifi_manager.h"

void suf_wifi_init(suf_wifi_status_t *st) {
    if (st != NULL) {
        suf_memset(st, 0u, sizeof(*st));
    }
}

bool suf_wifi_slot_b_present(const suf_wifi_hal_t *hal) {
    if (hal == NULL || hal->read_reg32 == NULL || !hal->verify_slot_b || !hal->verify_slot_b(hal->ctx)) {
        return false;
    }
    uint32_t w0 = hal->read_reg32(hal->ctx, SUF_SLOT_B_XIP_ADDR);
    uint32_t w1 = hal->read_reg32(hal->ctx, SUF_SLOT_B_XIP_ADDR + 4u);
    return !(w0 == 0xFFFFFFFFu && w1 == 0xFFFFFFFFu);
}

bool suf_wifi_request_slot_b_handoff(
    suf_wifi_status_t *st,
    const suf_wifi_hal_t *hal,
    bool reset_now) {
    if (st == NULL || hal == NULL || hal->write_reg32 == NULL) {
        return false;
    }
    if ((reset_now && !hal->system_reset) || !suf_wifi_slot_b_present(hal)) {
        return false;
    }
    hal->write_reg32(hal->ctx, SUF_SRC_GPR7_ADDR, SUF_SRC_GPR7_BOOT_SLOT_B);
    st->slot_b_requested = true;
    if (reset_now && hal->system_reset != NULL) {
        hal->system_reset(hal->ctx);
    }
    return true;
}
