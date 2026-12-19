/* SPDX-License-Identifier: MIT */
#ifndef SUF_AUDIO_RUNTIME_H
#define SUF_AUDIO_RUNTIME_H

#include "audio_manager.h"
#include "uac_bridge.h"
#include "../hardware/sai_edma.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SUF_AUDIO_STATE_DISABLED_UNVERIFIED = 0,
    SUF_AUDIO_STATE_IDLE_NO_JACK = 1,
    SUF_AUDIO_STATE_PLAYBACK_READY = 2,
    SUF_AUDIO_STATE_HEADSET_4POLE_MUTED = 3,
    SUF_AUDIO_STATE_CAPTURE_AUTHORIZED = 4,
    SUF_AUDIO_STATE_FAULT = 5
} suf_audio_rt_state_t;

typedef struct {
    suf_audio_manager_t mgr;
    suf_uac_bridge_t uac;
    suf_sai_edma_t dma;
    suf_audio_rt_state_t rt_state;
    bool hw_verified;
    bool user_capture_consent;
    bool jack_changed_pending;
    uint32_t sof_count;
    uint32_t fault_count;
    uint32_t underrun_events;
    uint32_t capture_packets_emitted;
    uint32_t playback_packets_accepted;
    uint32_t last_feedback_q16;
    uint8_t last_feedback_uac1[3];
    uint8_t last_feedback_uac2[4];
} suf_audio_runtime_t;

bool suf_audio_runtime_init(
    suf_audio_runtime_t *rt,
    const suf_i2c_bus_t *i2c_bus,
    const suf_sai_dma_ops_t *dma_ops,
    bool hw_verified,
    bool usb_audio_enable,
    bool mic_default_muted);

bool suf_audio_runtime_poll(suf_audio_runtime_t *rt, uint32_t now_ms);
void suf_audio_runtime_usb_disconnect(suf_audio_runtime_t *rt);
bool suf_audio_runtime_set_alt(suf_audio_runtime_t *rt, bool capture, uint8_t alt);
bool suf_audio_runtime_set_mic_muted(suf_audio_runtime_t *rt, bool muted);
void suf_audio_runtime_set_volume(suf_audio_runtime_t *rt, uint8_t vol_0_63);
void suf_audio_runtime_step_volume(suf_audio_runtime_t *rt, int8_t delta);
size_t suf_audio_runtime_usb_out(suf_audio_runtime_t *rt, const uint8_t *pkt, size_t bytes);
size_t suf_audio_runtime_usb_in(suf_audio_runtime_t *rt, uint32_t sof, uint8_t *pkt, size_t cap);
void suf_audio_runtime_transport_error(suf_audio_runtime_t *rt);
void suf_audio_runtime_pump_playback(suf_audio_runtime_t *rt, size_t frames);
void suf_audio_runtime_on_dma_tx_done(suf_audio_runtime_t *rt, uint8_t buf_idx, size_t actual_frames);
void suf_audio_runtime_on_dma_rx_done(suf_audio_runtime_t *rt, uint8_t buf_idx, size_t actual_frames);
void suf_audio_runtime_on_sof(suf_audio_runtime_t *rt, uint32_t sof);

#ifdef __cplusplus
}
#endif

#endif /* SUF_AUDIO_RUNTIME_H */
