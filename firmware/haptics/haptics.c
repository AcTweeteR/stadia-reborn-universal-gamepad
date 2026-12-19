/* SPDX-License-Identifier: MIT */
#include "haptics.h"

void suf_haptics_init(suf_haptics_ctx_t *ctx) {
    if (ctx != NULL) {
        suf_memset(ctx, 0u, sizeof(*ctx));
    }
}

static uint16_t scale_motor_to_pwm(
    uint16_t val,
    uint8_t intensity_pct,
    suf_haptics_profile_t profile) {
    if (val == 0u || intensity_pct == 0u) {
        return 0u;
    }
    if (intensity_pct > 100u) {
        intensity_pct = 100u;
    }

    uint32_t shaped = val;
    if (profile == SUF_HAPTICS_PROF_SOFT) {
        shaped = ((uint32_t)val * (uint32_t)val) / 65535u;
    } else if (profile == SUF_HAPTICS_PROF_STRONG) {
        uint32_t inv = 65535u - val;
        shaped = 65535u - ((inv * inv) / 65535u);
    }

    uint32_t scaled = (shaped * (uint32_t)intensity_pct) / 100u;
    uint32_t pwm = (scaled * SUF_HAPTICS_PWM_MAX) / 65535u;
    if (pwm > SUF_HAPTICS_PWM_MAX) {
        pwm = SUF_HAPTICS_PWM_MAX;
    }
    return (uint16_t)pwm;
}

void suf_haptics_set_cmd(
    suf_haptics_ctx_t *ctx,
    const suf_haptics_cmd_t *cmd,
    uint32_t now_ms) {
    if (ctx == NULL || cmd == NULL) {
        return;
    }
    ctx->raw_left = cmd->left_heavy;
    ctx->raw_right = cmd->right_light;
    ctx->last_cmd_ms = now_ms;
    ctx->active = (cmd->left_heavy > 0u || cmd->right_light > 0u);
}

void suf_haptics_set_test_override(
    suf_haptics_ctx_t *ctx,
    uint16_t left_heavy,
    uint16_t right_light,
    uint32_t duration_ms,
    uint32_t now_ms) {
    if (ctx == NULL) {
        return;
    }
    if (duration_ms > SUF_HAPTICS_WATCHDOG_MS) {
        duration_ms = SUF_HAPTICS_WATCHDOG_MS;
    }
    ctx->test_override = true;
    ctx->test_left = left_heavy;
    ctx->test_right = right_light;
    ctx->test_until_ms = now_ms + duration_ms;
}

void suf_haptics_clear_test_override(suf_haptics_ctx_t *ctx) {
    if (ctx != NULL) {
        ctx->test_override = false;
        ctx->test_left = 0u;
        ctx->test_right = 0u;
    }
}

void suf_haptics_update(
    suf_haptics_ctx_t *ctx,
    uint8_t intensity_pct,
    suf_haptics_profile_t profile,
    uint32_t now_ms) {
    if (ctx == NULL) {
        return;
    }

    if (ctx->test_override) {
        if ((int32_t)(now_ms - ctx->test_until_ms) >= 0) {
            suf_haptics_clear_test_override(ctx);
        } else {
            ctx->pwm_left = scale_motor_to_pwm(ctx->test_left, 100u, SUF_HAPTICS_PROF_LINEAR);
            ctx->pwm_right = scale_motor_to_pwm(ctx->test_right, 100u, SUF_HAPTICS_PROF_LINEAR);
            return;
        }
    }

    /* 5-second safety watchdog prevents stuck motors on host disconnect. */
    if (ctx->active && (now_ms - ctx->last_cmd_ms) >= SUF_HAPTICS_WATCHDOG_MS) {
        ctx->raw_left = 0u;
        ctx->raw_right = 0u;
        ctx->active = false;
    }

    ctx->pwm_left = scale_motor_to_pwm(ctx->raw_left, intensity_pct, profile);
    ctx->pwm_right = scale_motor_to_pwm(ctx->raw_right, intensity_pct, profile);
}

/* Adapted from Luis Gomez Arraga, stadia-controller-re bt_hid.h,
 * 94a19710032d820ab80d636a974c0f32e98e25d9. MIT, see third_party. */
static uint8_t hid_decode_rumble_side(const uint8_t r[4]) {
    /* Switch Pro HD rumble 4-byte block:
     * Neutral is 00 01 40 40 (or 00 00 00 00).
     * HF amplitude lives in (r[1] & 0xFE), range 0x00..0xC8.
     * LF amplitude lives in ((r[3] & 0x7F) << 1) | ((r[2] >> 7) & 1), neutral 0x80..max ~0xE5. */
    uint32_t hf_raw = (uint32_t)(r[1] & 0xFEu);
    uint32_t lf_code = (((uint32_t)(r[3] & 0x7Fu)) << 1) | (((uint32_t)r[2] >> 7) & 1u);
    uint32_t lf_raw = (lf_code > 0x80u) ? (lf_code - 0x80u) : 0u;
    uint32_t hf_pct = (hf_raw * 100u) / 200u;
    uint32_t lf_pct = lf_raw;
    uint32_t pct = (hf_pct > lf_pct) ? hf_pct : lf_pct;
    if (pct > 100u) {
        pct = 100u;
    }
    return (uint8_t)pct;
}

void suf_haptics_decode_switch_hd(const uint8_t hd[8], suf_haptics_cmd_t *out) {
    if (hd == NULL || out == NULL) {
        return;
    }
    out->left_heavy = (uint16_t)((uint32_t)hid_decode_rumble_side(hd) * 65535u / 100u);
    out->right_light = (uint16_t)((uint32_t)hid_decode_rumble_side(hd + 4) * 65535u / 100u);
}
