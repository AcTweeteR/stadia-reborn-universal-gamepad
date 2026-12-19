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
    uint8_t kind = reg_0b & (SUF_TS3A227E_BIT_MIC | SUF_TS3A227E_BIT_OMTP | SUF_TS3A227E_BIT_TRS);
    out->jack = SUF_JACK_NONE;
    if ((reg_0b & SUF_TS3A227E_BIT_DET) == 0u) {
        return;
    }
    if (kind == SUF_TS3A227E_BIT_MIC || kind == SUF_TS3A227E_BIT_OMTP) {
        out->jack = SUF_JACK_HEADSET_4POLE;
    } else if (kind == SUF_TS3A227E_BIT_TRS) {
        out->jack = SUF_JACK_HEADPHONES_3POLE;
    }
}

/* Only observe an already configured four-key headset. Never enable the
 * detector, microphone bias, ADC or raw mode just to read media keys.
 * The mapping of resistance bins 1/3/4 is provisional until board tests. */
static uint8_t read_keys(suf_ts3a227e_t *dev, uint32_t now_ms) {
    uint8_t mode, events;
    const suf_i2c_bus_t *bus = dev->bus;
    if (bus->read(bus->ctx, SUF_TS3A227E_I2C_ADDR, 0x05, &mode, 1) ||
        (mode & 6u) != 4u ||
        bus->read(bus->ctx, SUF_TS3A227E_I2C_ADDR, 0x02, &events, 1)) return 0;
    uint8_t held = dev->inline_buttons;
    if (now_ms - dev->pressed_ms >= 3000u) held = 0; /* lost release */
    if (events & 0x51u) dev->pressed_ms = now_ms;
    if (events & 0x01u) held |= SUF_INLINE_BTN_PLAY;
    if (events & 0x10u) held |= SUF_INLINE_BTN_VOL_UP;
    if (events & 0x40u) held |= SUF_INLINE_BTN_VOL_DOWN;
    if (events & 0x02u) held &= ~SUF_INLINE_BTN_PLAY;
    if (events & 0x20u) held &= ~SUF_INLINE_BTN_VOL_UP;
    if (events & 0x80u) held &= ~SUF_INLINE_BTN_VOL_DOWN;
    return held;
}

bool suf_ts3a227e_poll(suf_ts3a227e_t *dev, uint32_t now_ms) {
    if (dev == NULL || dev->bus == NULL || dev->bus->read == NULL) {
        return false;
    }
    uint8_t reg_0b = 0u;
    if (dev->bus->read(dev->bus->ctx, SUF_TS3A227E_I2C_ADDR,
                       SUF_TS3A227E_REG_ACCESSORY, &reg_0b, 1u) != 0) {
        dev->pending_active = false;
        dev->read_error = true;
        dev->inline_buttons = 0;
        return false;
    }

    dev->read_error = false;
    suf_ts3a227e_sample_t sample;
    suf_ts3a227e_decode_status(reg_0b, &sample);
    dev->inline_buttons = sample.jack == SUF_JACK_HEADSET_4POLE &&
                          sample.jack == dev->stable_jack ? read_keys(dev, now_ms) : 0u;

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
