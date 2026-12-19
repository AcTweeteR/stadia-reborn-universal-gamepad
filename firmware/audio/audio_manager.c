/* SPDX-License-Identifier: MIT */
#include "audio_manager.h"

static void sync_mic_active(suf_audio_manager_t *mgr) {
    mgr->state.mic_active = (mgr->state.jack == SUF_JACK_HEADSET_4POLE) &&
                            (!mgr->state.mic_muted);
}

int suf_audio_init(
    suf_audio_manager_t *mgr,
    const suf_i2c_bus_t *i2c_bus,
    bool usb_audio_enable,
    bool mic_default_muted) {
    if (mgr == NULL || i2c_bus == NULL) {
        return -1;
    }
    suf_memset(mgr, 0u, sizeof(*mgr));
    mgr->mic_default_muted = mic_default_muted;
    mgr->state.usb_uac_enabled = usb_audio_enable;
    mgr->state.mic_muted = true; /* Enforce hardware mute on boot. */

    suf_ts3a227e_init(&mgr->detector, i2c_bus);
    int rc = suf_wm8904_init(&mgr->codec, i2c_bus);
    mgr->state.volume = mgr->codec.volume;
    mgr->state.mic_gain = mgr->codec.mic_gain;
    sync_mic_active(mgr);
    if (rc != 0) {
        mgr->state.usb_uac_enabled = false;
    }
    return rc;
}

bool suf_audio_poll(suf_audio_manager_t *mgr, uint32_t now_ms) {
    if (mgr == NULL) {
        return false;
    }
    bool changed = suf_ts3a227e_poll(&mgr->detector, now_ms);
    mgr->state.inline_buttons = mgr->detector.inline_buttons;
    /* Debounce plug-in, but revoke capture on the first sign of removal. */
    if (changed) {
        mgr->state.jack = mgr->detector.stable_jack;
        mgr->state.mic_muted = true;
        if (suf_wm8904_route_jack(&mgr->codec, mgr->state.jack)) {
            mgr->route_fault = true;
            mgr->state.usb_uac_enabled = false;
        }
        sync_mic_active(mgr);
    } else if ((mgr->detector.pending_active || mgr->detector.read_error) &&
               !mgr->state.mic_muted && !suf_audio_set_mic_muted(mgr,true)) {
        mgr->route_fault = true;
    }
    return changed;
}

bool suf_audio_set_mic_muted(suf_audio_manager_t *mgr, bool muted) {
    if (mgr == NULL) return false;
    if (!muted && (mgr->route_fault || mgr->detector.read_error || mgr->detector.pending_active ||
                   mgr->state.jack != SUF_JACK_HEADSET_4POLE)) return false;
    bool ok = suf_wm8904_set_mic_mute(&mgr->codec, muted) == 0;
    /* A partial I2C transaction must never grant capture permission. */
    if (!ok && !muted) (void)suf_wm8904_set_mic_mute(&mgr->codec, true);
    mgr->state.mic_muted = muted || !ok;
    sync_mic_active(mgr);
    return ok;
}

void suf_audio_toggle_mic_mute(suf_audio_manager_t *mgr) {
    if (mgr == NULL) {
        return;
    }
    suf_audio_set_mic_muted(mgr, !mgr->state.mic_muted);
}

void suf_audio_set_volume(suf_audio_manager_t *mgr, uint8_t vol_0_63) {
    if (mgr == NULL) {
        return;
    }
    if (vol_0_63 > 63u) {
        vol_0_63 = 63u;
    }
    if (suf_wm8904_set_hp_volume(&mgr->codec, vol_0_63)) mgr->route_fault = true;
    else mgr->state.volume = vol_0_63;
}

void suf_audio_step_volume(suf_audio_manager_t *mgr, int8_t delta) {
    if (mgr == NULL) {
        return;
    }
    int16_t next = (int16_t)mgr->state.volume + (int16_t)delta;
    if (next < 0) next = 0;
    if (next > 63) next = 63;
    suf_audio_set_volume(mgr, (uint8_t)next);
}

bool suf_audio_is_mic_active(const suf_audio_manager_t *mgr) {
    return (mgr != NULL) && mgr->state.mic_active;
}
