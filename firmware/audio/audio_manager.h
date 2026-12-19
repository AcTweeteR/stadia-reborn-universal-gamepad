/* SPDX-License-Identifier: MIT */
#ifndef SUF_AUDIO_MANAGER_H
#define SUF_AUDIO_MANAGER_H

#include "ts3a227e.h"
#include "wm8904.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    suf_wm8904_t codec;
    suf_ts3a227e_t detector;
    suf_audio_state_t state;
    bool mic_default_muted;
    bool route_fault;
} suf_audio_manager_t;

int suf_audio_init(
    suf_audio_manager_t *mgr,
    const suf_i2c_bus_t *i2c_bus,
    bool usb_audio_enable,
    bool mic_default_muted);

/* Returns true if jack state changed (caller may re-enumerate UAC1 descriptor). */
bool suf_audio_poll(suf_audio_manager_t *mgr, uint32_t now_ms);

bool suf_audio_set_mic_muted(suf_audio_manager_t *mgr, bool muted);
void suf_audio_toggle_mic_mute(suf_audio_manager_t *mgr);
void suf_audio_set_volume(suf_audio_manager_t *mgr, uint8_t vol_0_63);
void suf_audio_step_volume(suf_audio_manager_t *mgr, int8_t delta);
bool suf_audio_is_mic_active(const suf_audio_manager_t *mgr);

#ifdef __cplusplus
}
#endif

#endif /* SUF_AUDIO_MANAGER_H */
