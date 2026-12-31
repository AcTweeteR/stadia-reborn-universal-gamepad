/* SPDX-License-Identifier: MIT */
#ifndef SUF_RUNTIME_H
#define SUF_RUNTIME_H

#include "suf_types.h"
#include "../settings/settings.h"
#include "../settings/nor_store.h"
#include "../input/input_pipeline.h"
#include "../haptics/haptics.h"
#include "../power/power.h"
#include "../recovery/recovery.h"
#include "../profiles/profile.h"
#include "../wifi/wifi_manager.h"
#include "../audio/audio_manager.h"
#include "../usb/usb_device.h"
#include "../hardware/sai_edma.h"
#include "../bluetooth/bt_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Fault mask bits reported in Vendor 0xF0[47] and 0xF8[31]. */
#define SUF_FAULT_BT    (1u << 0)
#define SUF_FAULT_AUDIO (1u << 1)
#define SUF_FAULT_ADC   (1u << 2)
#define SUF_FAULT_POWER (1u << 3)
#define SUF_FAULT_NOR   (1u << 4)
#define SUF_FAULT_MOTOR (1u << 5)

typedef struct {
    void *ctx;
    bool (*init_clocks)(void *ctx);
    void (*init_peripherals)(void *ctx);
    uint32_t (*millis)(void *ctx);
    uint32_t (*read_buttons)(void *ctx);
    bool (*read_adc)(void *ctx, suf_raw_input_t *raw);
    const suf_i2c_bus_t *i2c1;
    const suf_i2c_bus_t *i2c2;
    suf_bt_transport_ops_t bt_ops;
    const suf_sai_dma_ops_t *sai_ops;
    bool (*prepare_audio_clock)(void *ctx);
    bool (*poll_audio)(void *ctx, suf_audio_runtime_t *audio, uint32_t now_ms);
    const suf_nor_ops_t *nor_ops;
    const suf_nor_policy_t *nor_policy;
    bool (*set_haptics_pwm)(void *ctx, uint16_t left_permille, uint16_t right_permille);
    void (*usb_init)(
        void *ctx,
        suf_usb_ctx_t *usb,
        suf_settings_t *settings,
        suf_profile_runtime_t *rt,
        suf_vendor_ctx_t *vendor,
        suf_haptics_ctx_t *haptics,
        suf_audio_manager_t *audio,
        suf_audio_runtime_t *audio_rt);
    void (*usb_task)(void *ctx, suf_usb_ctx_t *usb, uint32_t now_ms);
    void (*usb_send_input)(void *ctx, suf_usb_ctx_t *usb, const suf_input_state_t *state, uint32_t now_ms);
    void (*usb_reenum)(void *ctx, suf_usb_ctx_t *usb, uint32_t now_ms);
    void (*enter_stop_sleep)(void *ctx);
    void (*reboot_normal)(void *ctx);
    void (*reboot_sdp)(void *ctx);
    int (*nor_read)(void *ctx, uint32_t offset, uint8_t *dst, size_t len);
    int (*nor_erase_4k)(void *ctx, uint32_t offset);
    int (*nor_prog_page)(void *ctx, uint32_t offset, const uint8_t *page256);
    bool audio_hw_verified;
    bool haptics_hw_verified;
    bool bt_enabled;
    suf_bt_mode_t bt_default_mode;
} suf_board_ops_t;

typedef struct {
    const suf_board_ops_t *board;
    suf_settings_t settings;
    suf_nor_store_t nor_store;
    bool nor_active;

    suf_input_ctx_t input_ctx;
    suf_input_state_t input_state;
    suf_haptics_ctx_t haptics;
    suf_power_ctx_t power;
    suf_battery_state_t battery;
    suf_wifi_status_t wifi;
    suf_profile_runtime_t profile_rt;
    suf_vendor_ctx_t vendor;

#if !defined(SUF_BUILD_MINIMAL_USB)
    suf_audio_runtime_t audio_rt;
    suf_bt_runtime_t bt_rt;
    suf_profile_runtime_t bt_profile;
    suf_haptics_ctx_t bt_haptics;
#else
    suf_audio_manager_t audio_stub;
#endif
    suf_usb_ctx_t usb;

    uint32_t last_1ms;
    uint32_t last_10ms;
    uint32_t last_250ms;
    uint32_t last_bt_input_ms;
    uint32_t prev_buttons;
    uint8_t prev_slot_combo_mask;
    uint8_t last_bt_battery_pct;
    bool last_bt_battery_valid;
    uint8_t fault_mask;
    uint32_t tick_count;
    uint32_t sleep_count;
    bool initialized;
} suf_runtime_t;

bool suf_runtime_init(suf_runtime_t *rt, const suf_board_ops_t *board);
void suf_runtime_attach_sai_dma_buffers(suf_runtime_t *rt, suf_sai_dma_buffers_t *bufs);
void suf_runtime_tick(suf_runtime_t *rt);
void suf_runtime_sync_vendor(suf_runtime_t *rt);

#ifdef __cplusplus
}
#endif

#endif /* SUF_RUNTIME_H */
