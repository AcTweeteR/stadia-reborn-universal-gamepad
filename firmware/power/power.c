/* SPDX-License-Identifier: MIT */
#include "power.h"

void suf_power_init(suf_power_ctx_t *ctx, uint32_t now_ms) {
    if (ctx == NULL) {
        return;
    }
    suf_memset(ctx, 0u, sizeof(*ctx));
    ctx->last_activity_ms = now_ms;
}

void suf_power_decode_bq2742x(
    uint16_t volt_mv,
    uint16_t flags,
    int16_t avg_current_ma,
    uint16_t soc_pct,
    bool i2c_ok,
    bool support_no_bat,
    suf_battery_state_t *out) {
    if (out == NULL) {
        return;
    }
    bool bat_present = i2c_ok && ((flags & SUF_BQ2742X_FLAG_BAT_DET) != 0u) && (volt_mv >= 2500u);
    out->battery_present = bat_present;
    out->gauge_valid = i2c_ok && (!bat_present || soc_pct <= 100u);

    if (!bat_present) {
        out->voltage_mv = i2c_ok ? volt_mv : 0u;
        out->current_ma = 0;
        (void)support_no_bat;
        out->soc_pct = 0u; /* Unknown when presence bit is clear. */
        out->charging = false;
        return;
    }

    out->voltage_mv = volt_mv;
    out->current_ma = avg_current_ma;
    out->soc_pct = out->gauge_valid ? (uint8_t)soc_pct : 0u;
}

void suf_power_decode_bq25601(uint8_t reg_status_08, suf_battery_state_t *out) {
    if (out == NULL) {
        return;
    }
    uint8_t vbus_stat = (uint8_t)((reg_status_08 >> 5) & 0x07u);
    uint8_t chrg_stat = (uint8_t)((reg_status_08 >> 3) & 0x03u);
    bool pg_stat = (reg_status_08 & (1u << 2)) != 0u;

    out->charger_valid = true;
    /* VBUS_STAT 7 is OTG output, not external input. */
    out->usb_power = vbus_stat != 7u && (pg_stat || vbus_stat != 0u);
    /* CHRG_STAT: 0=Not charging, 1=Pre-charge, 2=Fast charge, 3=Term done. */
    out->charging = out->usb_power && out->battery_present && (chrg_stat == 1u || chrg_stat == 2u);
}

bool suf_power_poll_i2c(
    const suf_i2c_bus_t *bus,
    bool support_no_bat,
    suf_battery_state_t *out) {
    if (out == NULL) return false;
    *out = (suf_battery_state_t){0};
    if (bus == NULL || bus->read == NULL) return false;
    uint8_t b[2] = { 0u, 0u };
    uint16_t volt = 0u, flags = 0u, soc = 0u;
    int16_t cur = 0;
    bool ok = true;

    if (bus->read(bus->ctx, SUF_BQ2742X_I2C_ADDR, SUF_BQ2742X_REG_VOLT, b, 2u) == 0) {
        volt = suf_read_le16(b);
    } else {
        ok = false;
    }
    if (ok && bus->read(bus->ctx, SUF_BQ2742X_I2C_ADDR, SUF_BQ2742X_REG_FLAGS, b, 2u) == 0) {
        flags = suf_read_le16(b);
    } else {
        ok = false;
    }
    if (ok && bus->read(bus->ctx, SUF_BQ2742X_I2C_ADDR, SUF_BQ2742X_REG_AVG_CUR, b, 2u) == 0) {
        cur = (int16_t)suf_read_le16(b);
    } else {
        ok = false;
    }
    if (ok && bus->read(bus->ctx, SUF_BQ2742X_I2C_ADDR, SUF_BQ2742X_REG_SOC, b, 2u) == 0) {
        soc = suf_read_le16(b);
    } else {
        ok = false;
    }

    suf_power_decode_bq2742x(volt, flags, cur, soc, ok, support_no_bat, out);

    out->charging = false;
    out->usb_power = false;
    uint8_t stat08 = 0u;
    if (bus->read(bus->ctx, SUF_BQ25601_I2C_ADDR, SUF_BQ25601_REG_STATUS, &stat08, 1u) == 0) {
        suf_power_decode_bq25601(stat08, out);
    } else {
        return false;
    }
    return out->gauge_valid;
}

void suf_power_note_activity(suf_power_ctx_t *ctx, uint32_t now_ms) {
    if (ctx != NULL) {
        ctx->last_activity_ms = now_ms;
        ctx->sleeping = false;
    }
}

bool suf_power_check_auto_sleep(
    suf_power_ctx_t *ctx,
    uint16_t auto_sleep_min,
    bool usb_power,
    uint32_t now_ms) {
    if (ctx == NULL || auto_sleep_min == 0u || usb_power) {
        return false;
    }
    uint32_t limit_ms = (uint32_t)auto_sleep_min * 60000u;
    if ((now_ms - ctx->last_activity_ms) >= limit_ms) {
        ctx->sleeping = true;
        return true;
    }
    return false;
}

void suf_power_trigger_profile_blink(
    suf_power_ctx_t *ctx,
    suf_profile_id_t profile,
    uint32_t now_ms) {
    if (ctx == NULL) {
        return;
    }
    uint8_t count = (uint8_t)((uint8_t)profile + 1u);
    ctx->profile_blink_count = count;
    ctx->profile_blink_until_ms = now_ms + ((uint32_t)count * 300u);
}

static uint8_t scale_led(uint8_t base, uint8_t pct) {
    return (uint8_t)(((uint32_t)base * (uint32_t)pct) / 100u);
}

void suf_led_mix(
    const suf_power_ctx_t *pctx,
    const suf_settings_t *cfg,
    const suf_battery_state_t *bat,
    uint16_t lt,
    uint16_t rt,
    uint16_t rumble_max,
    bool mic_active,
    uint32_t now_ms,
    suf_led_out_t *out) {
    if (out == NULL) {
        return;
    }
    suf_memset(out, 0u, sizeof(*out)); /* Guarantees blue_02_unused == 0 always. */
    if (cfg == NULL) {
        return;
    }

    uint8_t bright = (cfg->led_brightness_pct > 100u) ? 100u : cfg->led_brightness_pct;
    suf_led_mode_t mode = (suf_led_mode_t)cfg->led_mode;

    /* Priority 1: Profile switch blink confirmation (overrides even OFF briefly). */
    if (pctx != NULL && pctx->profile_blink_count > 0u &&
        (int32_t)(pctx->profile_blink_until_ms - now_ms) > 0) {
        uint32_t rem = pctx->profile_blink_until_ms - now_ms;
        bool on = ((rem / 150u) & 1u) != 0u;
        out->white_0e = on ? scale_led(220u, (bright > 30u ? bright : 30u)) : 0u;
        return;
    }

    /* Priority 2: Low battery red pulse (only when a real battery is present). */
    if (bat != NULL && bat->gauge_valid && bat->battery_present && !bat->charging && bat->soc_pct < 15u) {
        bool pulse_on = ((now_ms / 500u) & 1u) == 0u;
        out->red_04 = pulse_on ? scale_led(200u, (bright > 25u ? bright : 25u)) : 0u;
        return;
    }

    /* Priority 3: Mic live privacy indicator (amber/orange pulse). */
    if (mic_active) {
        out->orange_03 = scale_led(180u, (bright > 25u ? bright : 25u));
        return;
    }

    if (mode == SUF_LED_OFF) {
        return;
    }

    if (mode == SUF_LED_NIGHT) {
        uint8_t dim = (bright > 15u) ? 15u : bright;
        out->white_0e = scale_led(120u, dim);
        return;
    }

    if (mode == SUF_LED_REACTIVE) {
        uint16_t trig = (lt > rt) ? lt : rt;
        uint8_t base_w = scale_led(60u, bright);
        uint8_t trig_w = scale_led((uint8_t)((uint32_t)trig * 195u / 65535u), bright);
        uint16_t sum_w = (uint16_t)base_w + (uint16_t)trig_w;
        out->white_0e = (sum_w > 255u) ? 255u : (uint8_t)sum_w;
        out->orange_03 = scale_led((uint8_t)((uint32_t)rumble_max * 220u / 65535u), bright);
        return;
    }

    /* SUF_LED_SOLID */
    out->white_0e = scale_led(200u, bright);
}

int suf_lp5562_apply(const suf_i2c_bus_t *bus, const suf_led_out_t *out) {
    if (bus == NULL || bus->write == NULL || out == NULL) {
        return -1;
    }
    uint8_t zero = 0u;
    int rc = bus->write(bus->ctx, SUF_LP5562_I2C_ADDR, SUF_LP5562_REG_B_PWM, &zero, 1u);
    if (rc != 0) return rc;
    rc = bus->write(bus->ctx, SUF_LP5562_I2C_ADDR, SUF_LP5562_REG_G_PWM, &out->orange_03, 1u);
    if (rc != 0) return rc;
    rc = bus->write(bus->ctx, SUF_LP5562_I2C_ADDR, SUF_LP5562_REG_R_PWM, &out->red_04, 1u);
    if (rc != 0) return rc;
    return bus->write(bus->ctx, SUF_LP5562_I2C_ADDR, SUF_LP5562_REG_W_PWM, &out->white_0e, 1u);
}
