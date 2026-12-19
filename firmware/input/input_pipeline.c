/* SPDX-License-Identifier: MIT */
#include "input_pipeline.h"

static uint32_t isqrt_u64(uint64_t n) {
    uint64_t op = n;
    uint64_t res = 0u;
    uint64_t one = (uint64_t)1u << 62;
    while (one > op) {
        one >>= 2;
    }
    while (one != 0u) {
        if (op >= res + one) {
            op -= (res + one);
            res = (res >> 1) + one;
        } else {
            res >>= 1;
        }
        one >>= 2;
    }
    return (uint32_t)res;
}

static int32_t clamp_i32(int32_t v, int32_t lo, int32_t hi) {
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

static int32_t iabs_i32(int32_t v) {
    return (v < 0) ? -v : v;
}

void suf_input_init(suf_input_ctx_t *ctx) {
    if (ctx != NULL) {
        suf_memset(ctx, 0u, sizeof(*ctx));
    }
}

void suf_input_apply_deadzone(
    int32_t in_x, int32_t in_y,
    uint16_t dz, uint16_t outer,
    suf_dz_mode_t mode,
    int32_t *out_x, int32_t *out_y) {
    if (out_x == NULL || out_y == NULL) {
        return;
    }

    int32_t x = clamp_i32(in_x, SUF_AXIS_MIN, SUF_AXIS_MAX);
    int32_t y = clamp_i32(in_y, SUF_AXIS_MIN, SUF_AXIS_MAX);

    if (mode == SUF_DZ_NONE) {
        *out_x = x;
        *out_y = y;
        return;
    }

    if (outer <= dz) {
        *out_x = 0;
        *out_y = 0;
        return;
    }

    uint64_t mag_sq = (uint64_t)((int64_t)x * (int64_t)x + (int64_t)y * (int64_t)y);
    uint32_t mag = isqrt_u64(mag_sq);
    if (mag <= dz) {
        *out_x = 0;
        *out_y = 0;
        return;
    }

    uint32_t span = (uint32_t)(outer - dz);
    uint32_t scaled_mag = (uint32_t)(((uint64_t)(mag - dz) * (uint64_t)SUF_AXIS_MAX) / span);

    if (mode == SUF_DZ_CIRCULAR) {
        if (scaled_mag > (uint32_t)SUF_AXIS_MAX) {
            scaled_mag = (uint32_t)SUF_AXIS_MAX;
        }
        *out_x = clamp_i32((int32_t)(((int64_t)x * (int64_t)scaled_mag) / (int64_t)mag),
                           SUF_AXIS_MIN, SUF_AXIS_MAX);
        *out_y = clamp_i32((int32_t)(((int64_t)y * (int64_t)scaled_mag) / (int64_t)mag),
                           SUF_AXIS_MIN, SUF_AXIS_MAX);
        return;
    }

    if (mode == SUF_DZ_RADIAL_NO_STRETCH) {
        /* Rescale radial inner deadzone without stretching diagonals outward. */
        *out_x = clamp_i32((int32_t)(((int64_t)x * (int64_t)scaled_mag) / (int64_t)mag),
                           SUF_AXIS_MIN, SUF_AXIS_MAX);
        *out_y = clamp_i32((int32_t)(((int64_t)y * (int64_t)scaled_mag) / (int64_t)mag),
                           SUF_AXIS_MIN, SUF_AXIS_MAX);
        return;
    }

    /* SUF_DZ_SQUARE_IKUN: radial zero-jump center with directional stretch to square corners. */
    int32_t abs_x = iabs_i32(x);
    int32_t abs_y = iabs_i32(y);
    int32_t max_abs = (abs_x > abs_y) ? abs_x : abs_y;
    if (max_abs == 0) {
        *out_x = 0;
        *out_y = 0;
        return;
    }
    if (scaled_mag > (uint32_t)SUF_AXIS_MAX) {
        scaled_mag = (uint32_t)SUF_AXIS_MAX;
    }
    *out_x = clamp_i32((int32_t)(((int64_t)x * (int64_t)scaled_mag) / (int64_t)max_abs),
                       SUF_AXIS_MIN, SUF_AXIS_MAX);
    *out_y = clamp_i32((int32_t)(((int64_t)y * (int64_t)scaled_mag) / (int64_t)max_abs),
                       SUF_AXIS_MIN, SUF_AXIS_MAX);
}

int32_t suf_input_apply_curve(int32_t val, suf_curve_t curve) {
    int32_t sign = (val < 0) ? -1 : 1;
    int64_t u = (int64_t)iabs_i32(clamp_i32(val, SUF_AXIS_MIN, SUF_AXIS_MAX));
    int64_t out;

    switch (curve) {
    case SUF_CURVE_LINEAR:
        out = u;
        break;
    case SUF_CURVE_EXPO: {
        int64_t t2 = (u * u) / SUF_AXIS_MAX;
        out = (u + 2 * t2) / 3;
        break;
    }
    case SUF_CURVE_S_CURVE: {
        int64_t t2 = (u * u) / SUF_AXIS_MAX;
        int64_t t3 = (t2 * u) / SUF_AXIS_MAX;
        out = (3 * t2) - (2 * t3);
        break;
    }
    case SUF_CURVE_AGGRESSIVE: {
        int64_t t2 = (u * u) / SUF_AXIS_MAX;
        out = (2 * u) - t2;
        break;
    }
    default:
        out = u;
        break;
    }

    return sign * clamp_i32((int32_t)out, 0, SUF_AXIS_MAX);
}

static int32_t normalize_stick(uint16_t raw, uint16_t center, uint16_t halfspan) {
    if (halfspan == 0u) {
        return 0;
    }
    int32_t delta = (int32_t)raw - (int32_t)center;
    int32_t scaled = (int32_t)(((int64_t)delta * (int64_t)SUF_AXIS_MAX) / (int64_t)halfspan);
    return clamp_i32(scaled, SUF_AXIS_MIN, SUF_AXIS_MAX);
}

static uint16_t normalize_trigger(uint16_t raw, uint16_t idle, uint16_t full, uint16_t dz) {
    int32_t num;
    int32_t den;
    if (idle > full) {
        /* Stadia Hall triggers invert: idle ~1740, full press ~580. */
        num = (int32_t)idle - (int32_t)raw;
        den = (int32_t)idle - (int32_t)full;
    } else if (full > idle) {
        num = (int32_t)raw - (int32_t)idle;
        den = (int32_t)full - (int32_t)idle;
    } else {
        return 0u;
    }

    if (num <= 0) {
        return 0u;
    }
    if (num >= den) {
        return SUF_TRIGGER_MAX;
    }

    uint32_t norm = (uint32_t)(((uint64_t)num * (uint64_t)SUF_TRIGGER_MAX) / (uint32_t)den);
    if (norm <= dz) {
        return 0u;
    }
    if (dz >= SUF_TRIGGER_MAX) {
        return 0u;
    }
    return (uint16_t)(((uint64_t)(norm - dz) * (uint64_t)SUF_TRIGGER_MAX) / (SUF_TRIGGER_MAX - dz));
}

static suf_special_action_t update_special_btn(
    suf_special_btn_state_t *st,
    bool pressed,
    bool rs_active,
    uint32_t now_ms,
    uint8_t short_act,
    uint8_t long_act) {
    suf_special_action_t ev = SUF_SPECIAL_NONE;
    if (pressed) {
        if (!st->held) {
            st->held = true;
            st->long_fired = false;
            st->rs_moved = rs_active;
            st->press_start_ms = now_ms;
        } else {
            if (rs_active) {
                st->rs_moved = true;
            }
            uint32_t elapsed = now_ms - st->press_start_ms;
            if (!st->long_fired && elapsed >= SUF_LONG_PRESS_MIN_MS) {
                st->long_fired = true;
                ev = (suf_special_action_t)long_act;
            }
        }
    } else if (st->held) {
        uint32_t elapsed = now_ms - st->press_start_ms;
        if (!st->long_fired && !st->rs_moved && elapsed < SUF_SHORT_PRESS_MAX_MS) {
            ev = (suf_special_action_t)short_act;
        }
        st->held = false;
        st->long_fired = false;
        st->rs_moved = false;
    }
    return ev;
}

void suf_input_process(
    suf_input_ctx_t *ctx,
    const suf_raw_input_t *raw,
    const suf_settings_t *cfg,
    uint32_t now_ms,
    suf_input_state_t *out) {
    if (raw == NULL || cfg == NULL || out == NULL) {
        return;
    }
    suf_memset(out, 0u, sizeof(*out));

    /* Convert 17 active-low GPIO bits to active-high mask. */
    uint32_t phys = (~raw->gpio_active_low) & SUF_BTN_ALL_MASK;

    /* Remap physical -> canonical button mask. */
    uint32_t mapped = 0u;
    for (uint8_t i = 0; i < SUF_BTN_COUNT; i++) {
        if ((phys & (1u << i)) != 0u) {
            uint8_t dst = cfg->remap[i];
            if (dst < SUF_BTN_COUNT) {
                mapped |= (1u << dst);
            }
        }
    }
    out->buttons = mapped;

    /* Sticks: normalize -> deadzone -> curve -> sensitivity. */
    int32_t lx = normalize_stick(raw->stick_adc[0], cfg->stick_center[0], cfg->stick_halfspan[0]);
    int32_t ly = normalize_stick(raw->stick_adc[1], cfg->stick_center[1], cfg->stick_halfspan[1]);
    int32_t rx = normalize_stick(raw->stick_adc[2], cfg->stick_center[2], cfg->stick_halfspan[2]);
    int32_t ry = normalize_stick(raw->stick_adc[3], cfg->stick_center[3], cfg->stick_halfspan[3]);

    suf_input_apply_deadzone(lx, ly, cfg->stick_dz_left, cfg->stick_outer_left,
                             (suf_dz_mode_t)cfg->stick_dz_mode, &lx, &ly);
    suf_input_apply_deadzone(rx, ry, cfg->stick_dz_right, cfg->stick_outer_right,
                             (suf_dz_mode_t)cfg->stick_dz_mode, &rx, &ry);

    lx = suf_input_apply_curve(lx, (suf_curve_t)cfg->stick_curve);
    ly = suf_input_apply_curve(ly, (suf_curve_t)cfg->stick_curve);
    rx = suf_input_apply_curve(rx, (suf_curve_t)cfg->stick_curve);
    ry = suf_input_apply_curve(ry, (suf_curve_t)cfg->stick_curve);

    lx = clamp_i32((lx * (int32_t)cfg->stick_sens_left) / 100, SUF_AXIS_MIN, SUF_AXIS_MAX);
    ly = clamp_i32((ly * (int32_t)cfg->stick_sens_left) / 100, SUF_AXIS_MIN, SUF_AXIS_MAX);
    rx = clamp_i32((rx * (int32_t)cfg->stick_sens_right) / 100, SUF_AXIS_MIN, SUF_AXIS_MAX);
    ry = clamp_i32((ry * (int32_t)cfg->stick_sens_right) / 100, SUF_AXIS_MIN, SUF_AXIS_MAX);

    /* Precision / sniper mode while holding Assistant (if configured as precision). */
    bool asst_held = (phys & SUF_BTN_ASSISTANT) != 0u;
    bool cap_held = (phys & SUF_BTN_CAPTURE) != 0u;
    bool precision_enabled = (cfg->assistant_long_action == SUF_SPECIAL_PRECISION ||
                              cfg->assistant_short_action == SUF_SPECIAL_PRECISION);
    if (asst_held && precision_enabled) {
        out->precision_active = true;
        rx = (rx * (int32_t)cfg->precision_scale_pct) / 100;
        ry = (ry * (int32_t)cfg->precision_scale_pct) / 100;
    }

    out->lx = (int16_t)((cfg->axis_invert_mask & 1u) ? -lx : lx);
    out->ly = (int16_t)((cfg->axis_invert_mask & 2u) ? -ly : ly);
    out->rx = (int16_t)((cfg->axis_invert_mask & 4u) ? -rx : rx);
    out->ry = (int16_t)((cfg->axis_invert_mask & 8u) ? -ry : ry);

    out->lt = normalize_trigger(raw->trig_adc[0], cfg->trig_idle_adc[0],
                                cfg->trig_full_adc[0], cfg->trig_dz_left);
    out->rt = normalize_trigger(raw->trig_adc[1], cfg->trig_idle_adc[1],
                                cfg->trig_full_adc[1], cfg->trig_dz_right);

    if (ctx != NULL) {
        bool rs_moved = (iabs_i32(rx) >= SUF_STICK_MOVE_SUPPRESS ||
                         iabs_i32(ry) >= SUF_STICK_MOVE_SUPPRESS);
        out->assistant_event = update_special_btn(
            &ctx->assistant, asst_held, rs_moved, now_ms,
            cfg->assistant_short_action, cfg->assistant_long_action);
        out->capture_event = update_special_btn(
            &ctx->capture, cap_held, rs_moved, now_ms,
            cfg->capture_short_action, cfg->capture_long_action);
    }
}

void suf_input_merge_tandem(
    suf_input_state_t *primary,
    const suf_input_state_t *secondary,
    bool enabled) {
    if (!enabled || primary == NULL || secondary == NULL) {
        return;
    }
    primary->buttons |= secondary->buttons;
    if (iabs_i32(secondary->lx) > iabs_i32(primary->lx)) {
        primary->lx = secondary->lx;
    }
    if (iabs_i32(secondary->ly) > iabs_i32(primary->ly)) {
        primary->ly = secondary->ly;
    }
    if (iabs_i32(secondary->rx) > iabs_i32(primary->rx)) {
        primary->rx = secondary->rx;
    }
    if (iabs_i32(secondary->ry) > iabs_i32(primary->ry)) {
        primary->ry = secondary->ry;
    }
    if (secondary->lt > primary->lt) {
        primary->lt = secondary->lt;
    }
    if (secondary->rt > primary->rt) {
        primary->rt = secondary->rt;
    }
    primary->precision_active = primary->precision_active || secondary->precision_active;
}
