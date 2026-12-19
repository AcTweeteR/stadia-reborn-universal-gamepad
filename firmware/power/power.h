/* SPDX-License-Identifier: MIT */
#ifndef SUF_POWER_H
#define SUF_POWER_H

#include "../core/suf_types.h"
#include "../settings/settings.h"

#ifdef __cplusplus
extern "C" {
#endif

/* I2C addresses on LPI2C1. */
#define SUF_BQ2742X_I2C_ADDR    0x55u
#define SUF_BQ25601_I2C_ADDR    0x6Bu
#define SUF_LP5562_I2C_ADDR     0x30u

/* BQ2742X standard commands (16-bit little-endian). */
#define SUF_BQ2742X_REG_VOLT    0x04u
#define SUF_BQ2742X_REG_FLAGS   0x06u
#define SUF_BQ2742X_REG_AVG_CUR 0x10u
#define SUF_BQ2742X_REG_SOC     0x1Cu
#define SUF_BQ2742X_FLAG_BAT_DET (1u << 3)

/* BQ25601 registers (8-bit). */
#define SUF_BQ25601_REG_STATUS  0x08u
#define SUF_BQ25601_REG_FAULT   0x09u

/* LP5562 PWM registers (Stadia PCB has NO Blue LED wired!). */
#define SUF_LP5562_REG_B_PWM    0x02u /* Unpopulated — always 0! */
#define SUF_LP5562_REG_G_PWM    0x03u /* Orange / Amber channel */
#define SUF_LP5562_REG_R_PWM    0x04u /* Red channel */
#define SUF_LP5562_REG_W_PWM    0x0Eu /* White channel */

typedef struct {
    uint8_t white_0e;         /* Reg 0x0E */
    uint8_t orange_03;        /* Reg 0x03 */
    uint8_t red_04;           /* Reg 0x04 */
    uint8_t blue_02_unused;   /* Reg 0x02 — invariant: always 0 */
} suf_led_out_t;

typedef struct {
    uint32_t last_activity_ms;
    bool sleeping;
    uint32_t profile_blink_until_ms;
    uint8_t profile_blink_count;
} suf_power_ctx_t;

void suf_power_init(suf_power_ctx_t *ctx, uint32_t now_ms);

/* Decodes BQ2742X (0x55) + BQ25601 (0x6B) telemetry, supporting NoBat mode. */
void suf_power_decode_bq2742x(
    uint16_t volt_mv,
    uint16_t flags,
    int16_t avg_current_ma,
    uint16_t soc_pct,
    bool i2c_ok,
    bool support_no_bat,
    suf_battery_state_t *out);

void suf_power_decode_bq25601(
    uint8_t reg_status_08,
    suf_battery_state_t *out);

bool suf_power_poll_i2c(
    const suf_i2c_bus_t *bus,
    bool support_no_bat,
    suf_battery_state_t *out);

void suf_power_note_activity(suf_power_ctx_t *ctx, uint32_t now_ms);
bool suf_power_check_auto_sleep(
    suf_power_ctx_t *ctx,
    uint16_t auto_sleep_min,
    bool usb_power,
    uint32_t now_ms);

void suf_power_trigger_profile_blink(
    suf_power_ctx_t *ctx,
    suf_profile_id_t profile,
    uint32_t now_ms);

/* LP5562 mixer: outputs ONLY White (0x0E), Orange (0x03), Red (0x04). */
void suf_led_mix(
    const suf_power_ctx_t *pctx,
    const suf_settings_t *cfg,
    const suf_battery_state_t *bat,
    uint16_t lt,
    uint16_t rt,
    uint16_t rumble_max,
    bool mic_active,
    uint32_t now_ms,
    suf_led_out_t *out);

int suf_lp5562_apply(const suf_i2c_bus_t *bus, const suf_led_out_t *out);

#ifdef __cplusplus
}
#endif

#endif /* SUF_POWER_H */
