/* SPDX-License-Identifier: MIT */
#ifndef SUF_WM8904_H
#define SUF_WM8904_H

#include "../core/suf_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SUF_WM8904_I2C_ADDR      0x1Au
#define SUF_WM8904_CHIP_ID       0x8904u

/* Key WM8904 registers (16-bit big-endian values). */
#define SUF_WM8904_REG_SW_RESET  0x00u
#define SUF_WM8904_REG_PWR_MGMT0 0x0Cu
#define SUF_WM8904_REG_PWR_MGMT2 0x0Eu
#define SUF_WM8904_REG_PWR_MGMT6 0x12u
#define SUF_WM8904_REG_CLK_R0    0x14u
#define SUF_WM8904_REG_CLK_R1    0x15u
#define SUF_WM8904_REG_CLK_R2    0x16u
#define SUF_WM8904_REG_AIF0      0x18u
#define SUF_WM8904_REG_AIF1      0x19u
#define SUF_WM8904_REG_DAC_VOLL  0x1Eu
#define SUF_WM8904_REG_DAC_VOLR  0x1Fu
#define SUF_WM8904_REG_DAC_DIG1  0x21u
#define SUF_WM8904_REG_ADC_VOLL  0x24u
#define SUF_WM8904_REG_ADC_VOLR  0x25u
#define SUF_WM8904_REG_INL_CTRL  0x2Cu
#define SUF_WM8904_REG_INR_CTRL  0x2Du
#define SUF_WM8904_REG_HPOUTL    0x39u
#define SUF_WM8904_REG_HPOUTR    0x3Au
#define SUF_WM8904_REG_HP_CTRL0  0x5Au
#define SUF_WM8904_REG_WSEQ0     0x6Cu
#define SUF_WM8904_REG_WSEQ3     0x6Fu
#define SUF_WM8904_REG_WSEQ4     0x70u

typedef struct {
    const suf_i2c_bus_t *bus;
    uint8_t volume;    /* 0..63 */
    uint8_t mic_gain;  /* 0..31 */
    bool hp_muted;
    bool mic_muted;    /* Always true on init / unplug. */
    bool initialized;
    bool plugged, headset;
} suf_wm8904_t;

/* Read-only identity probe. Does not power up, reset or route the codec. */
int suf_wm8904_probe(const suf_i2c_bus_t *bus);
int suf_wm8904_init(suf_wm8904_t *dev, const suf_i2c_bus_t *bus);
int suf_wm8904_set_hp_volume(suf_wm8904_t *dev, uint8_t vol_0_63);
int suf_wm8904_set_hp_mute(suf_wm8904_t *dev, bool muted);
int suf_wm8904_set_mic_gain(suf_wm8904_t *dev, uint8_t gain_0_31);
int suf_wm8904_set_mic_mute(suf_wm8904_t *dev, bool muted);
int suf_wm8904_route_jack(suf_wm8904_t *dev, suf_jack_state_t jack);

#ifdef __cplusplus
}
#endif

#endif /* SUF_WM8904_H */
