/* SPDX-License-Identifier: MIT */
#include "recovery.h"

static bool all_pressed(uint32_t active_high, uint32_t mask) {
    return (active_high & mask) == mask;
}

suf_boot_action_t suf_recovery_decode_boot_combo(uint32_t gpio_active_low) {
    uint32_t held = (~gpio_active_low) & SUF_BTN_ALL_MASK;

    if (all_pressed(held, SUF_BTN_OPTIONS | SUF_BTN_ASSISTANT | SUF_BTN_A | SUF_BTN_Y)) {
        return SUF_BOOT_SDP_RECOVERY;
    }
    if (all_pressed(held, SUF_BTN_STADIA | SUF_BTN_OPTIONS | SUF_BTN_MENU)) {
        return SUF_BOOT_FACTORY_RESET;
    }
    if (all_pressed(held, SUF_BTN_STADIA | SUF_BTN_CAPTURE | SUF_BTN_L1 | SUF_BTN_R1)) {
        return SUF_BOOT_SLOT_B_WIFI;
    }
    if (all_pressed(held, SUF_BTN_STADIA | SUF_BTN_A)) {
        return SUF_BOOT_PROFILE_XINPUT;
    }
    if (all_pressed(held, SUF_BTN_STADIA | SUF_BTN_L1)) {
        return SUF_BOOT_PROFILE_UNIVERSAL_HID;
    }
    if (all_pressed(held, SUF_BTN_STADIA | SUF_BTN_Y)) {
        return SUF_BOOT_PROFILE_STADIA;
    }
    if (all_pressed(held, SUF_BTN_STADIA | SUF_BTN_B)) {
        return SUF_BOOT_PROFILE_SWITCH_PRO;
    }
    if (all_pressed(held, SUF_BTN_STADIA | SUF_BTN_X)) {
        return SUF_BOOT_PROFILE_DS4;
    }
    return SUF_BOOT_NORMAL;
}
