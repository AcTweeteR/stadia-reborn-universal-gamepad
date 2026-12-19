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

    /* WM8904 Rev 4.1 tables 85, 87, 88, 91. External MCLK must be
     * running before starting the built-in bias/charge pump/DC servo sequence.
     * This bounded poll is boot-only and precedes USB and radio startup. */
    if (wm8904_write_reg(bus, SUF_WM8904_REG_SW_RESET, 0) ||
        wm8904_write_reg(bus, SUF_WM8904_REG_WSEQ0, 0x0100u) ||
        wm8904_write_reg(bus, SUF_WM8904_REG_WSEQ3, 0x0100u)) return -1;
    bool complete = false;
    for (unsigned attempt = 0; attempt < 8192; ++attempt) {
        uint16_t status = 0;
        if (wm8904_read_reg(bus, SUF_WM8904_REG_WSEQ4, &status)) return -1;
        if ((status & 0x03f1u) == (22u << 4)) {
            complete = true;
            break;
        }
    }
    if (!complete) {
        (void)wm8904_write_reg(bus, SUF_WM8904_REG_WSEQ3, 0x0200u);
        return -1;
    }

    /* Preserve reserved fields in R20. 12.288 MHz / 256 = 48 kHz. */
    uint16_t clock0 = 0;
    if (wm8904_read_reg(bus, SUF_WM8904_REG_CLK_R0, &clock0)) return -1;
    const struct { uint8_t reg; uint16_t val; } sequence[] = {
        { SUF_WM8904_REG_CLK_R0, (uint16_t)(clock0 & ~1u) },
        { SUF_WM8904_REG_CLK_R1, 0x0c05u },
        { SUF_WM8904_REG_CLK_R2, 0x0007u },
        { SUF_WM8904_REG_AIF0, 0x0050u },
        { SUF_WM8904_REG_AIF1, 0x0002u },
        { SUF_WM8904_REG_DAC_VOLL, 0x00c0u },
        { SUF_WM8904_REG_DAC_VOLR, 0x01c0u },
        { SUF_WM8904_REG_PWR_MGMT0, 0u },
        { SUF_WM8904_REG_PWR_MGMT2, 3u },
        { SUF_WM8904_REG_PWR_MGMT6, 0u },
    };
    for (size_t i=0; i<sizeof(sequence)/sizeof(sequence[0]); ++i)
        if (wm8904_write_reg(bus, sequence[i].reg, sequence[i].val)) return -1;
    if (suf_wm8904_set_hp_mute(dev,true) || suf_wm8904_set_mic_mute(dev,true)) return -1;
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
    /* R57/R58 bit 8 is mute, bit 7 latches both channels, bit 6 is ZC. */
    uint16_t v = (dev->hp_muted ? 0x100u : 0u) | vol_0_63;
    if (wm8904_write_reg(dev->bus, SUF_WM8904_REG_HPOUTL, v) ||
        wm8904_write_reg(dev->bus, SUF_WM8904_REG_HPOUTR, v | 0x80u)) {
        dev->hp_muted = true;
        (void)wm8904_write_reg(dev->bus, SUF_WM8904_REG_DAC_DIG1, 8u);
        return -1;
    }
    dev->volume = vol_0_63;
    return 0;
}

int suf_wm8904_set_hp_mute(suf_wm8904_t *dev, bool muted) {
    if (!dev || !dev->bus) return -1;
    dev->hp_muted = muted;
    if ((muted && wm8904_write_reg(dev->bus, SUF_WM8904_REG_DAC_DIG1, 8u)) ||
        suf_wm8904_set_hp_volume(dev, dev->volume) ||
        (!muted && wm8904_write_reg(dev->bus, SUF_WM8904_REG_DAC_DIG1, 0u))) {
        dev->hp_muted = true;
        return -1;
    }
    return 0;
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
    /* Power up the input PGAs and ADCs only after explicit consent. */
    if (!muted && (!dev->initialized || !dev->headset)) return -1;
    if (!muted && (wm8904_write_reg(dev->bus, SUF_WM8904_REG_PWR_MGMT0, 3u) ||
                   wm8904_write_reg(dev->bus, SUF_WM8904_REG_PWR_MGMT6, 15u))) {
        (void)suf_wm8904_set_mic_mute(dev,true);
        return -1;
    }
    dev->mic_muted = muted;
    uint16_t adc = muted ? 0u : 0xc0u;
    int rc = suf_wm8904_set_mic_gain(dev,dev->mic_gain);
    rc |= wm8904_write_reg(dev->bus, SUF_WM8904_REG_ADC_VOLL, adc);
    rc |= wm8904_write_reg(dev->bus, SUF_WM8904_REG_ADC_VOLR, adc | 0x100u);
    if (muted) {
        rc |= wm8904_write_reg(dev->bus, SUF_WM8904_REG_PWR_MGMT6, dev->plugged ? 12u : 0u);
        rc |= wm8904_write_reg(dev->bus, SUF_WM8904_REG_PWR_MGMT0, 0u);
    } else if (rc) {
        (void)suf_wm8904_set_mic_mute(dev,true);
    }
    return rc;
}

int suf_wm8904_route_jack(suf_wm8904_t *dev, suf_jack_state_t jack) {
    if (!dev || !dev->initialized) return -1;
    dev->headset = jack == SUF_JACK_HEADSET_4POLE;
    dev->plugged = dev->headset || jack == SUF_JACK_HEADPHONES_3POLE;
    if (suf_wm8904_set_mic_mute(dev,true) || suf_wm8904_set_hp_mute(dev,!dev->plugged)) {
        dev->headset = dev->plugged = false;
        (void)suf_wm8904_set_mic_mute(dev,true);
        (void)suf_wm8904_set_hp_mute(dev,true);
        return -1;
    }
    return 0;
}
