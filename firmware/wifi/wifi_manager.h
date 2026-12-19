/* SPDX-License-Identifier: MIT */
#ifndef SUF_WIFI_MANAGER_H
#define SUF_WIFI_MANAGER_H

#include "../core/suf_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Dual-slot boot selector on Google Stadia H2B (NXP i.MX RT1061):
 *   SRC_GPR7 (0x400F8038) — historically referred to as GPR6 in early tools.
 *   Setting SRC_GPR7 = 2 and issuing a system reset instructs Google's 2nd-stage
 *   Bootloader A (0x60800000) to boot Application Slot B (0x60840000, e.g.
 *   Gotham Wi-Fi / stadiacast firmware).
 */
#define SUF_SRC_GPR7_ADDR         0x400F8038u
#define SUF_SRC_GPR7_BOOT_SLOT_B  2u
#define SUF_SLOT_B_XIP_ADDR       0x60840000u

typedef struct {
    bool usdhc1_initialized;
    bool sdio_card_present;
    bool wlan_fw_loaded;
    bool connected;
    int8_t rssi_dbm;
    bool slot_b_requested;
} suf_wifi_status_t;

typedef struct {
    void *ctx;
    void (*write_reg32)(void *ctx, uint32_t addr, uint32_t val);
    void (*system_reset)(void *ctx);
    uint32_t (*read_reg32)(void *ctx, uint32_t addr);
    bool (*verify_slot_b)(void *ctx);
} suf_wifi_hal_t;

void suf_wifi_init(suf_wifi_status_t *st);

/* Requires an independent image verifier and a readable header. */
bool suf_wifi_slot_b_present(const suf_wifi_hal_t *hal);

/* Writes SRC_GPR7 = 2 and optionally invokes system_reset. Returns false if Slot B is empty. */
bool suf_wifi_request_slot_b_handoff(
    suf_wifi_status_t *st,
    const suf_wifi_hal_t *hal,
    bool reset_now);

#ifdef __cplusplus
}
#endif

#endif /* SUF_WIFI_MANAGER_H */
