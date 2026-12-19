/* SPDX-License-Identifier: MIT */
#include "ts3a227e.h"

void suf_ts3a227e_init(suf_ts3a227e_t *dev, const suf_i2c_bus_t *bus) {
    if (dev == NULL) {
        return;
    }
    suf_memset(dev, 0u, sizeof(*dev));
    dev->bus = bus;
}

void suf_ts3a227e_decode_status(uint8_t reg_0b, suf_ts3a227e_sample_t *out) {
    if (out == NULL) {
        return;
    }
    out->inline_buttons = 0u;
    if ((reg_0b & SUF_TS3A227E_BIT_DET) == 0u) {
        out->jack = SUF_JACK_NONE;
        return;
    }
    if ((reg_0b & SUF_TS3A227E_BIT_MIC) != 0u) {
        out->jack = SUF_JACK_HEADSET_4POLE;
        if (reg_0b & SUF_TS3A227E_BIT_SW0) out->inline_buttons |= SUF_INLINE_BTN_PLAY;
        if (reg_0b & SUF_TS3A227E_BIT_SW1) out->inline_buttons |= SUF_INLINE_BTN_VOL_UP;
        if (reg_0b & SUF_TS3A227E_BIT_SW2) out->inline_buttons |= SUF_INLINE_BTN_VOL_DOWN;
    } else {
        out->jack = SUF_JACK_HEADPHONES_3POLE;
    }
}

bool suf_ts3a227e_poll(suf_ts3a227e_t *dev, uint32_t now_ms) {
    if (dev == NULL || dev->bus == NULL || dev->bus->read == NULL) {
        return false;
    }
    uint8_t reg_0b = 0u;
    if (dev->bus->read(dev->bus->ctx, SUF_TS3A227E_I2C_ADDR,
                       SUF_TS3A227E_REG_ACCESSORY, &reg_0b, 1u) != 0) {
        return false; /* Keep previous state on transient I2C error; never stall input. */
    }

    suf_ts3a227e_sample_t sample;
    suf_ts3a227e_decode_status(reg_0b, &sample);
    dev->inline_buttons = sample.inline_buttons;

    if (sample.jack == dev->stable_jack) {
        dev->pending_active = false;
        return false;
    }
    if (!dev->pending_active || sample.jack != dev->pending_jack) {
        dev->pending_active = true;
        dev->pending_jack = sample.jack;
        dev->pending_since_ms = now_ms;
        return false;
    }
    if ((now_ms - dev->pending_since_ms) >= SUF_JACK_DEBOUNCE_MS) {
        dev->stable_jack = dev->pending_jack;
        dev->pending_active = false;
        return true;
    }
    return false;
}
