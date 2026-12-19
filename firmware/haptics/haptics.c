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

static uint16_t decode_hd_side(const uint8_t side[4]) {
    /* Standard Joy-Con / Pro HD encoding: neutral = [0x00, 0x01, 0x40, 0x40]. */
    uint32_t hf_raw = (uint32_t)((side[1] & 0xFEu) >> 1); /* 0..100 typical (max 127). */
    uint32_t lf_raw = 0u;
    if (side[3] > 0x40u) {
        lf_raw = (uint32_t)(side[3] - 0x40u) * 2u;
        if ((side[2] & 0x80u) != 0u) {
            lf_raw += 1u;
        }
    } else if (side[3] == 0x40u && (side[2] & 0x80u) != 0u) {
        lf_raw = 1u;
    }

    uint32_t amp = (lf_raw > hf_raw) ? lf_raw : hf_raw;
    if (amp > 100u) {
        amp = 100u;
    }
    return (uint16_t)((amp * 65535u) / 100u);
}

void suf_haptics_decode_switch_hd(const uint8_t hd[8], suf_haptics_cmd_t *out) {
    if (hd == NULL || out == NULL) {
        return;
    }
    out->left_heavy = decode_hd_side(hd);
    out->right_light = decode_hd_side(hd + 4);
}
