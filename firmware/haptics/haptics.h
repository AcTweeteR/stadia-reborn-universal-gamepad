/* SPDX-License-Identifier: MIT */
#ifndef SUF_HAPTICS_H
#define SUF_HAPTICS_H

#include "../core/suf_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SUF_HAPTICS_PWM_MAX      1000u
#define SUF_HAPTICS_WATCHDOG_MS  5000u

typedef struct {
    uint16_t raw_left;
    uint16_t raw_right;
    uint16_t pwm_left;           /* 0..1000 permille for FlexPWM4 PWMA02. */
    uint16_t pwm_right;          /* 0..1000 permille for FlexPWM4 PWMA03. */
    uint32_t last_cmd_ms;
    bool active;

    bool test_override;
    uint16_t test_left;
    uint16_t test_right;
    uint32_t test_until_ms;
} suf_haptics_ctx_t;

void suf_haptics_init(suf_haptics_ctx_t *ctx);

void suf_haptics_set_cmd(
    suf_haptics_ctx_t *ctx,
    const suf_haptics_cmd_t *cmd,
    uint32_t now_ms);

void suf_haptics_set_test_override(
    suf_haptics_ctx_t *ctx,
    uint16_t left_heavy,
    uint16_t right_light,
    uint32_t duration_ms,
    uint32_t now_ms);

void suf_haptics_clear_test_override(suf_haptics_ctx_t *ctx);

/* Updates PWM outputs (enforces intensity scaling, curve, and 5s watchdog). */
void suf_haptics_update(
    suf_haptics_ctx_t *ctx,
    uint8_t intensity_pct,
    suf_haptics_profile_t profile,
    uint32_t now_ms);

/* Decodes Nintendo Switch Pro 8-byte HD Rumble frame into ERM 0..65535 values. */
void suf_haptics_decode_switch_hd(const uint8_t hd[8], suf_haptics_cmd_t *out);

#ifdef __cplusplus
}
#endif

#endif /* SUF_HAPTICS_H */
