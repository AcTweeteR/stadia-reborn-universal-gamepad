/* SPDX-License-Identifier: MIT */
#ifndef SUF_RECOVERY_H
#define SUF_RECOVERY_H

#include "../core/suf_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SUF_BOOT_NORMAL = 0,
    SUF_BOOT_PROFILE_XINPUT = 1,
    SUF_BOOT_PROFILE_UNIVERSAL_HID = 2,
    SUF_BOOT_PROFILE_STADIA = 3,
    SUF_BOOT_PROFILE_SWITCH_PRO = 4,
    SUF_BOOT_PROFILE_DS4 = 5,
    SUF_BOOT_SLOT_B_WIFI = 6,
    SUF_BOOT_FACTORY_RESET = 7,
    SUF_BOOT_SDP_RECOVERY = 8
} suf_boot_action_t;

/*
 * Decodes boot-time button combos directly from active-low GPIO bits,
 * completely independent of persisted settings (works even if NVM is corrupt):
 *   Options + Assistant + A + Y    -> SDP Recovery (matches RECOVERY.md)
 *   Stadia + Options + Menu        -> Factory Reset
 *   Stadia + Capture + L1 + R1     -> Slot B Wi-Fi (SRC_GPR7 = 2)
 *   Stadia + A                     -> Force XInput
 *   Stadia + L1                    -> Force Universal HID
 *   Stadia + Y                     -> Force Stadia HID
 *   Stadia + B                     -> Force Switch Pro
 *   Stadia + X                     -> Force DS4
 */
suf_boot_action_t suf_recovery_decode_boot_combo(uint32_t gpio_active_low);

#ifdef __cplusplus
}
#endif

#endif /* SUF_RECOVERY_H */
