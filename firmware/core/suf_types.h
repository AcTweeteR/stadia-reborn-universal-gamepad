/* SPDX-License-Identifier: MIT */
#ifndef SUF_TYPES_H
#define SUF_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SUF_FW_VERSION_MAJOR 0u
#define SUF_FW_VERSION_MINOR 4u
#define SUF_FW_VERSION_PATCH 0u
#define SUF_SETTINGS_MAGIC   0x53554631u /* "SUF1" */
#define SUF_SETTINGS_VERSION 2u

#define SUF_AXIS_MAX         32767
#define SUF_AXIS_MIN         (-32767)
#define SUF_TRIGGER_MAX      65535u
#define SUF_BTN_COUNT        17u
#define SUF_BTN_IDX_NONE     0xFFu
#define SUF_BT_SLOT_COUNT    4u

/* Canonical button bit positions (active-high inside canonical state). */
enum {
    SUF_BTN_IDX_A = 0,
    SUF_BTN_IDX_B,
    SUF_BTN_IDX_X,
    SUF_BTN_IDX_Y,
    SUF_BTN_IDX_L1,
    SUF_BTN_IDX_R1,
    SUF_BTN_IDX_L3,
    SUF_BTN_IDX_R3,
    SUF_BTN_IDX_DPAD_UP,
    SUF_BTN_IDX_DPAD_DOWN,
    SUF_BTN_IDX_DPAD_LEFT,
    SUF_BTN_IDX_DPAD_RIGHT,
    SUF_BTN_IDX_MENU,      /* Start / Plus */
    SUF_BTN_IDX_OPTIONS,   /* Select / Back / Minus */
    SUF_BTN_IDX_STADIA,    /* Home / Guide */
    SUF_BTN_IDX_ASSISTANT,
    SUF_BTN_IDX_CAPTURE    /* Share / Capture */
};

#define SUF_BTN_A          (1u << SUF_BTN_IDX_A)
#define SUF_BTN_B          (1u << SUF_BTN_IDX_B)
#define SUF_BTN_X          (1u << SUF_BTN_IDX_X)
#define SUF_BTN_Y          (1u << SUF_BTN_IDX_Y)
#define SUF_BTN_L1         (1u << SUF_BTN_IDX_L1)
#define SUF_BTN_R1         (1u << SUF_BTN_IDX_R1)
#define SUF_BTN_L3         (1u << SUF_BTN_IDX_L3)
#define SUF_BTN_R3         (1u << SUF_BTN_IDX_R3)
#define SUF_BTN_DPAD_UP    (1u << SUF_BTN_IDX_DPAD_UP)
#define SUF_BTN_DPAD_DOWN  (1u << SUF_BTN_IDX_DPAD_DOWN)
#define SUF_BTN_DPAD_LEFT  (1u << SUF_BTN_IDX_DPAD_LEFT)
#define SUF_BTN_DPAD_RIGHT (1u << SUF_BTN_IDX_DPAD_RIGHT)
#define SUF_BTN_MENU       (1u << SUF_BTN_IDX_MENU)
#define SUF_BTN_OPTIONS    (1u << SUF_BTN_IDX_OPTIONS)
#define SUF_BTN_STADIA     (1u << SUF_BTN_IDX_STADIA)
#define SUF_BTN_ASSISTANT  (1u << SUF_BTN_IDX_ASSISTANT)
#define SUF_BTN_CAPTURE    (1u << SUF_BTN_IDX_CAPTURE)
#define SUF_BTN_ALL_MASK   ((1u << SUF_BTN_COUNT) - 1u)

typedef enum {
    SUF_PROFILE_XINPUT = 0,
    SUF_PROFILE_UNIVERSAL_HID = 1,
    SUF_PROFILE_STADIA = 2,
    SUF_PROFILE_SWITCH_PRO = 3,
    SUF_PROFILE_DS4 = 4,
    SUF_PROFILE_COUNT = 5
} suf_profile_id_t;

typedef enum {
    SUF_POLL_125HZ = 125,
    SUF_POLL_250HZ = 250,
    SUF_POLL_500HZ = 500,
    SUF_POLL_1000HZ = 1000
} suf_poll_rate_t;

typedef enum {
    SUF_DZ_NONE = 0,
    SUF_DZ_CIRCULAR = 1,
    SUF_DZ_RADIAL_NO_STRETCH = 2,
    SUF_DZ_SQUARE_IKUN = 3
} suf_dz_mode_t;

typedef enum {
    SUF_CURVE_LINEAR = 0,
    SUF_CURVE_EXPO = 1,
    SUF_CURVE_S_CURVE = 2,
    SUF_CURVE_AGGRESSIVE = 3
} suf_curve_t;

typedef enum {
    SUF_LED_SOLID = 0,
    SUF_LED_REACTIVE = 1,
    SUF_LED_NIGHT = 2,
    SUF_LED_OFF = 3
} suf_led_mode_t;

typedef enum {
    SUF_JACK_NONE = 0,
    SUF_JACK_HEADPHONES_3POLE = 1,
    SUF_JACK_HEADSET_4POLE = 2
} suf_jack_state_t;

typedef enum {
    SUF_HAPTICS_PROF_LINEAR = 0,
    SUF_HAPTICS_PROF_SOFT = 1,
    SUF_HAPTICS_PROF_STRONG = 2
} suf_haptics_profile_t;

typedef enum {
    SUF_SPECIAL_NONE = 0,
    SUF_SPECIAL_MIC_MUTE = 1,
    SUF_SPECIAL_LED_CYCLE = 2,
    SUF_SPECIAL_PROFILE_CYCLE = 3,
    SUF_SPECIAL_VOL_UP = 4,
    SUF_SPECIAL_VOL_DOWN = 5,
    SUF_SPECIAL_PRECISION = 6
} suf_special_action_t;

typedef struct {
    uint32_t gpio_active_low; /* Bits 0..16: 0 = pressed, 1 = released. */
    uint16_t stick_adc[4];    /* 12-bit 0..4095: LX, LY, RX, RY. */
    uint16_t trig_adc[2];     /* 12-bit Hall: idle ~1740, full ~580. */
} suf_raw_input_t;

typedef struct {
    uint32_t buttons;         /* Active-high canonical SUF_BTN_* mask. */
    int16_t lx;               /* -32767 (left) .. +32767 (right). */
    int16_t ly;               /* -32767 (down) .. +32767 (up). */
    int16_t rx;               /* -32767 (left) .. +32767 (right). */
    int16_t ry;               /* -32767 (down) .. +32767 (up). */
    uint16_t lt;              /* 0 .. 65535. */
    uint16_t rt;              /* 0 .. 65535. */
    bool precision_active;
    suf_special_action_t assistant_event;
    suf_special_action_t capture_event;
} suf_input_state_t;

typedef struct {
    uint16_t left_heavy;      /* 0 .. 65535. */
    uint16_t right_light;     /* 0 .. 65535. */
    uint32_t timestamp_ms;
} suf_haptics_cmd_t;

typedef struct {
    uint8_t soc_pct;          /* 0 .. 100. */
    uint16_t voltage_mv;
    int16_t current_ma;       /* Negative = discharging, positive = charging. */
    bool charging;
    bool usb_power;
    bool battery_present;
    bool gauge_valid;
    bool charger_valid;
} suf_battery_state_t;

typedef struct {
    suf_jack_state_t jack;
    uint8_t volume;           /* 0 .. 63 (WM8904 HP scale). */
    uint8_t mic_gain;         /* 0 .. 31. */
    bool mic_muted;
    bool mic_active;          /* True only when 4-pole present and unmuted. */
    bool usb_uac_enabled;
    uint8_t inline_buttons;   /* Bit0=Play/Pause, Bit1=Vol+, Bit2=Vol-. */
} suf_audio_state_t;

/* Freestanding I2C abstraction shared by audio and power drivers. */
typedef struct {
    void *ctx;
    int (*write)(void *ctx, uint8_t addr, uint8_t reg, const uint8_t *data, size_t len);
    int (*read)(void *ctx, uint8_t addr, uint8_t reg, uint8_t *data, size_t len);
} suf_i2c_bus_t;

/* Freestanding byte helpers (avoid implicit libc symbol dependencies). */
static inline void suf_memset(void *dst, uint8_t val, size_t len) {
    uint8_t *p = (uint8_t *)dst;
    for (size_t i = 0; i < len; i++) {
        p[i] = val;
    }
}

static inline void suf_memcpy(void *dst, const void *src, size_t len) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (size_t i = 0; i < len; i++) {
        d[i] = s[i];
    }
}

static inline int suf_memcmp(const void *a, const void *b, size_t len) {
    const uint8_t *pa = (const uint8_t *)a;
    const uint8_t *pb = (const uint8_t *)b;
    for (size_t i = 0; i < len; i++) {
        if (pa[i] != pb[i]) {
            return (int)pa[i] - (int)pb[i];
        }
    }
    return 0;
}

static inline uint16_t suf_read_le16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static inline uint32_t suf_read_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static inline void suf_write_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static inline void suf_write_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static inline uint16_t suf_read_be16(const uint8_t *p) {
    return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

static inline void suf_write_be16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)((v >> 8) & 0xFFu);
    p[1] = (uint8_t)(v & 0xFFu);
}

#ifdef __cplusplus
}
#endif

#endif /* SUF_TYPES_H */
