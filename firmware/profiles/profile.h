/* SPDX-License-Identifier: MIT */
#ifndef SUF_PROFILE_H
#define SUF_PROFILE_H

#include "../core/suf_types.h"
#include "../settings/settings.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool valid;
    uint8_t player_led;       /* 0..4 (XInput / Switch player indicator). */
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t flash_on;
    uint8_t flash_off;
} suf_led_cue_t;

typedef struct {
    uint8_t battery_pct;      /* 0..100 */
    bool charging;
    bool bt_connected;
    uint8_t inline_buttons; /* play, volume up, volume down */
    uint8_t mac[6];
    uint8_t counter;          /* Rotating packet timer / sequence counter. */
    uint8_t input_mode;       /* Switch Pro 0x30/0x3F/etc. */
    bool rumble_enabled;
    bool imu_enabled;
} suf_profile_runtime_t;

typedef struct {
    suf_profile_id_t id;
    const char *name;
    uint16_t vid;
    uint16_t pid;
    size_t (*encode_input)(
        const suf_input_state_t *state,
        suf_profile_runtime_t *rt,
        uint8_t *buf,
        size_t max_len);
    bool (*decode_output)(
        const uint8_t *buf,
        size_t len,
        suf_profile_runtime_t *rt,
        suf_haptics_cmd_t *haptics_out,
        suf_led_cue_t *led_out);
} suf_profile_ops_t;

/* Individual profile ops tables. */
extern const suf_profile_ops_t suf_profile_xinput_ops;
extern const suf_profile_ops_t suf_profile_universal_hid_ops;
extern const suf_profile_ops_t suf_profile_stadia_ops;
extern const suf_profile_ops_t suf_profile_switch_pro_ops;
extern const suf_profile_ops_t suf_profile_ds4_ops;

/* Profile Manager helpers. */
const suf_profile_ops_t *suf_profile_get(suf_profile_id_t id);
size_t suf_profile_encode_input(
    suf_profile_id_t id,
    const suf_input_state_t *state,
    suf_profile_runtime_t *rt,
    uint8_t *buf,
    size_t max_len);
bool suf_profile_decode_output(
    suf_profile_id_t id,
    const uint8_t *buf,
    size_t len,
    suf_profile_runtime_t *rt,
    suf_haptics_cmd_t *haptics_out,
    suf_led_cue_t *led_out);

/* Extra Stadia helper: Report ID 0x04 battery report (2 bytes). */
size_t suf_stadia_encode_battery(uint8_t pct, bool charging, uint8_t *buf, size_t max_len);

/* Extra Switch Pro helpers: USB 0x80 handshake, subcommands (0x01/0x02/0x10/0x21/0x30/0x40/0x48). */
size_t suf_switch_pro_handle_usb_cmd(
    const uint8_t *req, size_t req_len,
    suf_profile_runtime_t *rt,
    uint8_t *resp, size_t resp_max);
size_t suf_switch_pro_handle_subcmd(
    const uint8_t *req, size_t req_len,
    suf_profile_runtime_t *rt,
    suf_haptics_cmd_t *haptics_out,
    suf_led_cue_t *led_out,
    uint8_t *resp, size_t resp_max);
uint8_t suf_switch_pro_crc8(const uint8_t *data, size_t len);

/* Extra DS4 helper: Feature reports 0x02, 0x12, 0xA3, 0xF2. */
size_t suf_ds4_get_feature_report(
    uint8_t report_id,
    const suf_profile_runtime_t *rt,
    uint8_t *buf, size_t max_len);

/* SUF Vendor Configurator binary protocol (Report IDs 0xF0..0xF8). */
typedef enum {
    SUF_VENDOR_INFO_TELEMETRY = 0xF0,
    SUF_VENDOR_PROFILE_RATE   = 0xF1,
    SUF_VENDOR_STICK_CONFIG   = 0xF2,
    SUF_VENDOR_REMAP          = 0xF3,
    SUF_VENDOR_HW_OPTIONS     = 0xF4,
    SUF_VENDOR_SELF_TEST      = 0xF5,
    SUF_VENDOR_PERSIST        = 0xF6,
    SUF_VENDOR_REBOOT         = 0xF7,
    SUF_VENDOR_BT_AUDIO_DIAG  = 0xF8,
    SUF_VENDOR_NOR_READ       = 0xF9,
    SUF_VENDOR_NOR_ERASE_4K   = 0xFA,
    SUF_VENDOR_NOR_PROG_PAGE  = 0xFB
} suf_vendor_report_id_t;

typedef enum {
    SUF_REBOOT_NONE = 0,
    SUF_REBOOT_NORMAL = 1,
    SUF_REBOOT_SLOT_B_WIFI = 2,
    SUF_REBOOT_SDP_RECOVERY = 3
} suf_reboot_mode_t;

typedef struct {
    suf_settings_t *settings;
    suf_battery_state_t battery;
    suf_audio_state_t audio;
    uint32_t uptime_ms;
    uint32_t raw_sequence;
    suf_raw_input_t raw;
    bool raw_valid;
    bool save_requested;
    bool factory_reset_requested;
    suf_reboot_mode_t reboot_request;
    bool test_haptics_requested;
    uint16_t test_left;
    uint16_t test_right;
    uint16_t test_duration_ms;
    uint8_t test_led_pattern;
    /* Extended BT/audio/runtime diagnostics (0xF0[40..48], 0xF8). */
    uint8_t bt_state;
    uint8_t bt_mode;
    uint8_t bt_active_slot;
    uint8_t bt_slot_valid_mask;
    bool bt_connected;
    uint8_t audio_rt_state;
    uint8_t persistence_mode; /* 0 = volatile_ram, 1 = nor_verified */
    uint8_t fault_mask;       /* bit0=bt, bit1=audio, bit2=adc, bit3=power, bit4=nor */
    uint32_t audio_playback_missing;
    uint32_t audio_playback_dropped;
    uint32_t audio_capture_dropped;
    uint32_t audio_feedback_q16;
    uint8_t bt_fault_count;
    uint8_t bt_last_error;
    uint8_t bt_boot_state;
    uint8_t bt_boot_error;
    uint8_t audio_fault_count;
    bool bt_switch_slot_requested;
    uint8_t bt_target_slot;
    bool bt_clear_slot_requested;
    uint8_t bt_clear_slot_idx;
    bool bt_clear_all_requested;
    bool bt_disconnect_requested;
    bool bt_reconnect_requested;
    const suf_bt_host_slot_t *bt_slots_ro; /* Read-only; link_key is never exported. */
    void *nor_ctx;
    int (*nor_read)(void *ctx, uint32_t offset, uint8_t *dst, size_t len);
    int (*nor_erase_4k)(void *ctx, uint32_t offset);
    int (*nor_prog_page)(void *ctx, uint32_t offset, const uint8_t *page256);
    uint8_t nor_page_buf[256];
} suf_vendor_ctx_t;

#define SUF_VENDOR_PACKET_SIZE 64u
#define SUF_VENDOR_RESET_MAGIC 0x5253u /* "RS" */

size_t suf_vendor_handle_packet(
    suf_vendor_ctx_t *ctx,
    const uint8_t *req, size_t req_len,
    uint8_t *resp, size_t resp_max);

/* Shared helper: canonical d-pad bits -> standard 8-way HID hat (0=N..7=NW, 8=neutral). */
static inline uint8_t suf_dpad_to_hat(uint32_t btns) {
    bool up = (btns & SUF_BTN_DPAD_UP) != 0u;
    bool dn = (btns & SUF_BTN_DPAD_DOWN) != 0u;
    bool lt = (btns & SUF_BTN_DPAD_LEFT) != 0u;
    bool rt = (btns & SUF_BTN_DPAD_RIGHT) != 0u;
    if (up && !dn) {
        if (rt && !lt) return 1u;
        if (lt && !rt) return 7u;
        return 0u;
    }
    if (dn && !up) {
        if (rt && !lt) return 3u;
        if (lt && !rt) return 5u;
        return 4u;
    }
    if (rt && !lt) return 2u;
    if (lt && !rt) return 6u;
    return 8u;
}

/* Convert signed -32767..32767 axis to unsigned 0..255 (invert=true maps +32767 -> 0). */
static inline uint8_t suf_axis_to_u8(int16_t v, bool invert) {
    int32_t s = invert ? -(int32_t)v : (int32_t)v;
    int32_t u = (s + 32767 + 128) >> 8;
    if (u < 0) return 0u;
    if (u > 255) return 255u;
    return (uint8_t)u;
}

#ifdef __cplusplus
}
#endif

#endif /* SUF_PROFILE_H */
