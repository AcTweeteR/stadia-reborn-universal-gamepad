/* SPDX-License-Identifier: MIT */
#include "wm8904.h"

static int wm8904_write_reg(const suf_i2c_bus_t *bus, uint8_t reg, uint16_t val) {
    if (bus == NULL || bus->write == NULL) {
        return -1;
    }
    uint8_t be[2];
    suf_write_be16(be, val);
    return bus->write(bus->ctx, SUF_WM8904_I2C_ADDR, reg, be, 2u);
}

static int wm8904_read_reg(const suf_i2c_bus_t *bus, uint8_t reg, uint16_t *val) {
    if (bus == NULL || bus->read == NULL || val == NULL) {
        return -1;
    }
    uint8_t be[2] = { 0u, 0u };
    int rc = bus->read(bus->ctx, SUF_WM8904_I2C_ADDR, reg, be, 2u);
    if (rc == 0) {
        *val = suf_read_be16(be);
    }
    return rc;
}

int suf_wm8904_probe(const suf_i2c_bus_t *bus) {
    uint16_t id;
    int rc = wm8904_read_reg(bus, SUF_WM8904_REG_SW_RESET, &id);
    if (rc != 0) {
        return rc;
    }
    return id == SUF_WM8904_CHIP_ID ? 0 : -1;
}

int suf_wm8904_init(suf_wm8904_t *dev, const suf_i2c_bus_t *bus) {
    if (dev == NULL || bus == NULL || bus->write == NULL) {
        return -1;
    }
    suf_memset(dev, 0u, sizeof(*dev));
    dev->bus = bus;
    dev->volume = 45u;
    dev->mic_gain = 16u;
    dev->hp_muted = false;
    dev->mic_muted = true; /* Privacy default: mic muted on boot. */

    int probe = suf_wm8904_probe(bus);
    if (probe != 0) {
        return probe;
    }

    /* Software reset & 48 kHz 16-bit I2S DAC + ADC clock/interface setup. */
    static const struct {
        uint8_t reg;
        uint16_t val;
    } k_init_seq[] = {
        { SUF_WM8904_REG_SW_RESET,  0x0000u },
        { SUF_WM8904_REG_CLK_R0,    0x0000u },
        { SUF_WM8904_REG_CLK_R1,    0x0005u }, /* 256fs MCLK, 48 kHz sample rate */
        { SUF_WM8904_REG_CLK_R2,    0x0007u }, /* SYSCLK_ENA | DSP_ENA */
        { SUF_WM8904_REG_AIF0,      0x0010u }, /* AIF standard L/R routing */
        { SUF_WM8904_REG_AIF1,      0x0002u }, /* 16-bit I2S */
        { SUF_WM8904_REG_DAC_VOLL,  0x00C0u }, /* 0 dB */
        { SUF_WM8904_REG_DAC_VOLR,  0x01C0u }, /* 0 dB + DAC_VU */
        { SUF_WM8904_REG_DAC_DIG1,  0x0000u }, /* Unmute DAC digital */
        { SUF_WM8904_REG_ADC_VOLL,  0x0000u }, /* Boot muted */
        { SUF_WM8904_REG_ADC_VOLR,  0x0100u }, /* Boot muted + ADC_VU */
        { SUF_WM8904_REG_INL_CTRL,  0x0080u }, /* Bit 7 INL_MUTE = 1 */
        { SUF_WM8904_REG_INR_CTRL,  0x0080u }, /* Bit 7 INR_MUTE = 1 */
        { SUF_WM8904_REG_PWR_MGMT0, 0x0003u }, /* INL_ENA | INR_ENA */
        { SUF_WM8904_REG_PWR_MGMT2, 0x0003u }, /* HPL_PGA_ENA | HPR_PGA_ENA */
        { SUF_WM8904_REG_PWR_MGMT6, 0x000Cu }, /* DACL_ENA | DACR_ENA (ADC off until 4-pole) */
        { SUF_WM8904_REG_HP_CTRL0,  0x0011u }  /* Enable HP output stage */
    };

    for (size_t i = 0; i < (sizeof(k_init_seq) / sizeof(k_init_seq[0])); i++) {
        int rc = wm8904_write_reg(bus, k_init_seq[i].reg, k_init_seq[i].val);
        if (rc != 0) {
            return rc;
        }
    }

    int rc = suf_wm8904_set_hp_volume(dev, dev->volume);
    if (rc != 0) {
        return rc;
    }
    rc = suf_wm8904_set_mic_mute(dev, true);
    if (rc != 0) {
        return rc;
    }
    dev->initialized = true;
    return 0;
}

int suf_wm8904_set_hp_volume(suf_wm8904_t *dev, uint8_t vol_0_63) {
    if (dev == NULL || dev->bus == NULL) {
        return -1;
    }
    if (vol_0_63 > 63u) {
        vol_0_63 = 63u;
    }
    dev->volume = vol_0_63;
    uint16_t mute_n = dev->hp_muted ? 0x0000u : 0x0040u; /* Bit 6 HPOUT_MUTE_N */
    int rc = wm8904_write_reg(dev->bus, SUF_WM8904_REG_HPOUTL, (uint16_t)(mute_n | vol_0_63));
    if (rc != 0) {
        return rc;
    }
    return wm8904_write_reg(dev->bus, SUF_WM8904_REG_HPOUTR, (uint16_t)(0x0100u | mute_n | vol_0_63));
}

int suf_wm8904_set_hp_mute(suf_wm8904_t *dev, bool muted) {
    if (dev == NULL || dev->bus == NULL) {
        return -1;
    }
    dev->hp_muted = muted;
    int rc = wm8904_write_reg(dev->bus, SUF_WM8904_REG_DAC_DIG1, muted ? 0x0008u : 0x0000u);
    if (rc != 0) {
        return rc;
    }
    return suf_wm8904_set_hp_volume(dev, dev->volume);
}

int suf_wm8904_set_mic_gain(suf_wm8904_t *dev, uint8_t gain_0_31) {
    if (dev == NULL || dev->bus == NULL) {
        return -1;
    }
    if (gain_0_31 > 31u) {
        gain_0_31 = 31u;
    }
    dev->mic_gain = gain_0_31;
    uint16_t mute_bit = dev->mic_muted ? 0x0080u : 0x0000u;
    int rc = wm8904_write_reg(dev->bus, SUF_WM8904_REG_INL_CTRL, (uint16_t)(mute_bit | gain_0_31));
    if (rc != 0) {
        return rc;
    }
    return wm8904_write_reg(dev->bus, SUF_WM8904_REG_INR_CTRL, (uint16_t)(mute_bit | gain_0_31));
}

int suf_wm8904_set_mic_mute(suf_wm8904_t *dev, bool muted) {
    if (dev == NULL || dev->bus == NULL) {
        return -1;
    }
    dev->mic_muted = muted;
    int rc = suf_wm8904_set_mic_gain(dev, dev->mic_gain);
    if (rc != 0) {
        return rc;
    }
    /* Zero ADC digital volume when muted; restore nominal 0 dB (0xC0) when unmuted. */
    uint16_t adc_vol = muted ? 0x0000u : 0x00C0u;
    rc = wm8904_write_reg(dev->bus, SUF_WM8904_REG_ADC_VOLL, adc_vol);
    if (rc != 0) {
        return rc;
    }
    return wm8904_write_reg(dev->bus, SUF_WM8904_REG_ADC_VOLR, (uint16_t)(0x0100u | adc_vol));
}

int suf_wm8904_route_jack(suf_wm8904_t *dev, suf_jack_state_t jack) {
    if (dev == NULL || dev->bus == NULL) {
        return -1;
    }
    uint16_t pwr6 = 0x0000u;
    if (jack == SUF_JACK_HEADPHONES_3POLE) {
        pwr6 = 0x000Cu; /* DACL | DACR */
        (void)suf_wm8904_set_mic_mute(dev, true);
    } else if (jack == SUF_JACK_HEADSET_4POLE) {
        pwr6 = 0x000Fu; /* DACL | DACR | ADCL | ADCR */
    } else {
        /* Unplugged: power down DAC/ADC paths and force mic mute. */
        pwr6 = 0x0000u;
        (void)suf_wm8904_set_mic_mute(dev, true);
    }
    return wm8904_write_reg(dev->bus, SUF_WM8904_REG_PWR_MGMT6, pwr6);
}
