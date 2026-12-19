/* SPDX-License-Identifier: MIT */
#ifndef SUF_SETTINGS_H
#define SUF_SETTINGS_H

#include "../core/suf_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t valid;
    uint8_t addr_type;   /* 0 = Classic/Public, 1 = BLE Random. */
    uint8_t bd_addr[6];
    uint8_t link_key[16];
    uint8_t profile;     /* suf_profile_id_t for this host slot. */
    uint8_t reserved;
} suf_bt_host_slot_t;

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint16_t length;

    uint8_t active_profile;     /* suf_profile_id_t */
    uint16_t poll_rate_hz;      /* 125, 250, 500, 1000 */

    /* Stick deadzones (0..10000 in 0..32767 units) & mode. */
    uint16_t stick_dz_left;
    uint16_t stick_dz_right;
    uint16_t stick_outer_left;  /* 16384..32767 */
    uint16_t stick_outer_right; /* 16384..32767 */
    uint8_t stick_dz_mode;      /* suf_dz_mode_t */
    uint8_t stick_curve;        /* suf_curve_t */
    uint8_t stick_sens_left;    /* 50..200% */
    uint8_t stick_sens_right;   /* 50..200% */
    uint8_t precision_scale_pct;/* 10..100%, default 50% */

    /* Calibration (12-bit ADC). */
    uint16_t stick_center[4];   /* LX, LY, RX, RY */
    uint16_t stick_halfspan[4]; /* Typical ~1400..2048 counts from center. */
    uint16_t trig_idle_adc[2];  /* Hall idle ~1740. */
    uint16_t trig_full_adc[2];  /* Hall full ~580. */
    uint16_t trig_dz_left;      /* 0..30000 (of 65535). */
    uint16_t trig_dz_right;     /* 0..30000 (of 65535). */

    /* Button remapping: physical idx -> canonical idx (or 0xFF unmapped). */
    uint8_t remap[SUF_BTN_COUNT];

    /* Special button actions. */
    uint8_t assistant_short_action;
    uint8_t assistant_long_action;
    uint8_t capture_short_action;
    uint8_t capture_long_action;

    /* Haptics & LED. */
    uint8_t haptics_intensity_pct; /* 0..100% */
    uint8_t haptics_profile;       /* suf_haptics_profile_t */
    uint8_t led_mode;              /* suf_led_mode_t */
    uint8_t led_brightness_pct;    /* 0..100% */

    /* Power & Audio. */
    uint16_t auto_sleep_min;       /* 0 = disabled, max 120. */
    uint8_t support_no_bat;        /* Default off. */
    uint8_t mic_default_muted;     /* Default 1 (true). */
    uint8_t usb_audio_enable;      /* Disabled until PCM is verified. */

    /* Bluetooth host pairing slots. */
    suf_bt_host_slot_t bt_slots[SUF_BT_SLOT_COUNT];
    uint8_t active_bt_slot;        /* 0..3 */

    uint8_t axis_invert_mask;     /* LX, LY, RX, RY in bits 0..3. */
    uint32_t crc32;                /* IEEE CRC-32 over all bytes prior to crc32. */
} suf_settings_t;

/* Fixed serialized size (little-endian wire format, compiler-padding independent). */
#define SUF_SETTINGS_WIRE_SIZE 196u

void suf_settings_refresh_crc(suf_settings_t *s);
void suf_settings_defaults(suf_settings_t *s);
uint32_t suf_settings_crc32(const uint8_t *data, size_t len);
bool suf_settings_validate(const suf_settings_t *s);
size_t suf_settings_serialize(const suf_settings_t *s, uint8_t *out, size_t max_len);
bool suf_settings_deserialize(suf_settings_t *out, const uint8_t *buf, size_t len);
void suf_settings_factory_reset(suf_settings_t *s);

#ifdef __cplusplus
}
#endif

#endif /* SUF_SETTINGS_H */
