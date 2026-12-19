/* SPDX-License-Identifier: MIT */
#include "audio_runtime.h"

static int16_t clamp_i16(int32_t v) {
    if (v > INT16_MAX) {
        return INT16_MAX;
    }
    if (v < INT16_MIN) {
        return INT16_MIN;
    }
    return (int16_t)v;
}

static int16_t scale_sample(int16_t sample, uint8_t vol_0_63) {
    if (vol_0_63 == 0u) {
        return 0;
    }
    if (vol_0_63 >= 63u) {
        return sample;
    }
    return clamp_i16(((int32_t)sample * (int32_t)vol_0_63) / 63);
}

static void update_rt_state(suf_audio_runtime_t *rt) {
    if (!rt->hw_verified) {
        rt->rt_state = SUF_AUDIO_STATE_DISABLED_UNVERIFIED;
        return;
    }
    if (rt->rt_state == SUF_AUDIO_STATE_FAULT || rt->dma.fault) {
        rt->rt_state = SUF_AUDIO_STATE_FAULT;
        return;
    }
    if (rt->mgr.state.jack == SUF_JACK_NONE) {
        rt->rt_state = SUF_AUDIO_STATE_IDLE_NO_JACK;
    } else if (rt->mgr.state.jack == SUF_JACK_HEADPHONES_3POLE) {
        rt->rt_state = SUF_AUDIO_STATE_PLAYBACK_READY;
    } else if (rt->user_capture_consent && rt->uac.capture_alt &&
               suf_uac_capture_token(&rt->uac) != 0u && !rt->mgr.state.mic_muted) {
        rt->rt_state = SUF_AUDIO_STATE_CAPTURE_AUTHORIZED;
    } else {
        rt->rt_state = SUF_AUDIO_STATE_HEADSET_4POLE_MUTED;
    }
}

static void force_mic_muted(suf_audio_runtime_t *rt) {
    if (rt->hw_verified && rt->rt_state != SUF_AUDIO_STATE_FAULT && rt->mgr.codec.bus != NULL) {
        suf_audio_set_mic_muted(&rt->mgr, true);
    } else {
        rt->mgr.state.mic_muted = true;
        rt->mgr.state.mic_active = false;
    }
}

static void revoke_capture_state(suf_audio_runtime_t *rt) {
    rt->user_capture_consent = false;
    (void)suf_uac_allow_capture(&rt->uac, false);
    suf_sai_edma_stop(&rt->dma, false, true);
    force_mic_muted(rt);
    update_rt_state(rt);
}

/* A rejected transfer leaves no reliable clock or capture pipeline. */
void suf_audio_runtime_transport_error(suf_audio_runtime_t *rt) {
    if (!rt || rt->rt_state == SUF_AUDIO_STATE_FAULT) return;
    revoke_capture_state(rt);
    suf_sai_edma_stop(&rt->dma, true, false);
    (void)suf_uac_set_alt(&rt->uac, false, 0u);
    (void)suf_uac_set_alt(&rt->uac, true, 0u);
    rt->dma.fault = true;
    rt->fault_count++;
    rt->rt_state = SUF_AUDIO_STATE_FAULT;
}

static void clear_feedback_cache(suf_audio_runtime_t *rt) {
    rt->last_feedback_q16 = 0u;
    suf_memset(rt->last_feedback_uac1, 0u, sizeof(rt->last_feedback_uac1));
    suf_memset(rt->last_feedback_uac2, 0u, sizeof(rt->last_feedback_uac2));
}

static bool capture_authorized_now(const suf_audio_runtime_t *rt) {
    return rt->hw_verified &&
           rt->rt_state == SUF_AUDIO_STATE_CAPTURE_AUTHORIZED &&
           rt->user_capture_consent &&
           !rt->mgr.state.mic_muted &&
           rt->mgr.state.jack == SUF_JACK_HEADSET_4POLE &&
           rt->uac.capture_alt &&
           !rt->dma.fault;
}

bool suf_audio_runtime_init(
    suf_audio_runtime_t *rt,
    const suf_i2c_bus_t *i2c_bus,
    const suf_sai_dma_ops_t *dma_ops,
    bool hw_verified,
    bool usb_audio_enable,
    bool mic_default_muted) {
    if (rt == NULL) {
        return false;
    }
    suf_memset(rt, 0u, sizeof(*rt));
    suf_uac_init(&rt->uac);
    suf_sai_edma_init(&rt->dma, dma_ops, hw_verified);
    rt->hw_verified = hw_verified;
    rt->mgr.mic_default_muted = mic_default_muted;
    rt->mgr.state.mic_muted = true;
    rt->mgr.state.mic_active = false;
    rt->mgr.state.usb_uac_enabled = false;

    if (!hw_verified) {
        rt->rt_state = SUF_AUDIO_STATE_DISABLED_UNVERIFIED;
        return true;
    }

    int rc = suf_audio_init(&rt->mgr, i2c_bus, usb_audio_enable, mic_default_muted);
    if (rc != 0) {
        rt->mgr.state.mic_muted = true;
        rt->mgr.state.mic_active = false;
        rt->mgr.state.usb_uac_enabled = false;
        rt->rt_state = SUF_AUDIO_STATE_FAULT;
        rt->fault_count++;
        return false;
    }
    rt->rt_state = SUF_AUDIO_STATE_IDLE_NO_JACK;
    return true;
}

bool suf_audio_runtime_poll(suf_audio_runtime_t *rt, uint32_t now_ms) {
    if (rt == NULL || !rt->hw_verified || rt->rt_state == SUF_AUDIO_STATE_FAULT) {
        return false;
    }
    bool changed = suf_audio_poll(&rt->mgr, now_ms);
    if (rt->mgr.route_fault) {
        suf_audio_runtime_transport_error(rt);
        return false;
    }
    if (!changed && rt->user_capture_consent && !rt->mgr.state.mic_active)
        revoke_capture_state(rt);
    if (changed) {
        rt->jack_changed_pending = true;
        revoke_capture_state(rt);
    }
    return changed;
}

void suf_audio_runtime_usb_disconnect(suf_audio_runtime_t *rt) {
    if (rt == NULL) {
        return;
    }
    suf_sai_edma_stop(&rt->dma, true, true);
    suf_uac_disconnect(&rt->uac);
    rt->user_capture_consent = false;
    clear_feedback_cache(rt);
    force_mic_muted(rt);
    update_rt_state(rt);
}

bool suf_audio_runtime_set_alt(suf_audio_runtime_t *rt, bool capture, uint8_t alt) {
    if (rt == NULL || !rt->hw_verified || rt->rt_state == SUF_AUDIO_STATE_FAULT ||
        !rt->mgr.state.usb_uac_enabled) {
        return false;
    }
    if (!suf_uac_set_alt(&rt->uac, capture, alt)) {
        return false;
    }
    if (capture) {
        revoke_capture_state(rt);
        return true;
    }
    if (alt == 1u) {
        if (!suf_sai_edma_start(&rt->dma, true, false)) {
            suf_audio_runtime_transport_error(rt);
            clear_feedback_cache(rt);
            return false;
        }
    } else {
        suf_sai_edma_stop(&rt->dma, true, false);
        clear_feedback_cache(rt);
    }
    update_rt_state(rt);
    return true;
}

bool suf_audio_runtime_set_mic_muted(suf_audio_runtime_t *rt, bool muted) {
    if (rt == NULL) {
        return false;
    }
    if (muted) {
        revoke_capture_state(rt);
        return true;
    }
    if (rt->mgr.detector.read_error || rt->mgr.detector.pending_active ||
        !rt->hw_verified || rt->mgr.state.jack != SUF_JACK_HEADSET_4POLE ||
        !rt->uac.capture_alt || rt->rt_state == SUF_AUDIO_STATE_FAULT || rt->dma.fault) {
        revoke_capture_state(rt);
        return false;
    }
    suf_sai_edma_stop(&rt->dma, false, true);
    if (!suf_uac_allow_capture(&rt->uac, true)) {
        revoke_capture_state(rt);
        return false;
    }
    uint32_t token = suf_uac_capture_token(&rt->uac);
    if (token == 0u || !suf_sai_edma_start(&rt->dma, false, true)) {
        if (rt->dma.fault) {
            rt->fault_count++;
            rt->rt_state = SUF_AUDIO_STATE_FAULT;
        }
        revoke_capture_state(rt);
        return false;
    }
    /* Prime both ping-pong RX descriptors with the immutable capture token. */
    if (!suf_sai_edma_submit_rx(&rt->dma, token) ||
        !suf_sai_edma_submit_rx(&rt->dma, token)) {
        suf_audio_runtime_transport_error(rt);
        return false;
    }
    if (!suf_audio_set_mic_muted(&rt->mgr, false)) {
        suf_audio_runtime_transport_error(rt);
        return false;
    }
    rt->user_capture_consent = true;
    update_rt_state(rt);
    return true;
}

void suf_audio_runtime_set_volume(suf_audio_runtime_t *rt, uint8_t vol_0_63) {
    if (rt == NULL || !rt->hw_verified || rt->rt_state == SUF_AUDIO_STATE_FAULT) {
        return;
    }
    suf_audio_set_volume(&rt->mgr, vol_0_63);
}

void suf_audio_runtime_step_volume(suf_audio_runtime_t *rt, int8_t delta) {
    if (rt == NULL || !rt->hw_verified || rt->rt_state == SUF_AUDIO_STATE_FAULT) {
        return;
    }
    suf_audio_step_volume(&rt->mgr, delta);
}

size_t suf_audio_runtime_usb_out(suf_audio_runtime_t *rt, const uint8_t *pkt, size_t bytes) {
    if (rt == NULL || !rt->hw_verified || rt->rt_state == SUF_AUDIO_STATE_FAULT ||
        !rt->mgr.state.usb_uac_enabled) {
        return 0u;
    }
    size_t accepted = suf_uac_submit_out(&rt->uac, pkt, bytes);
    if (accepted > 0u) {
        rt->playback_packets_accepted++;
    }
    return accepted;
}

size_t suf_audio_runtime_usb_in(suf_audio_runtime_t *rt, uint32_t sof, uint8_t *pkt, size_t cap) {
    if (rt == NULL || !capture_authorized_now(rt)) {
        return 0u;
    }
    size_t emitted = suf_uac_capture_in(&rt->uac, sof, pkt, cap);
    if (emitted > 0u) {
        rt->capture_packets_emitted++;
    }
    return emitted;
}

void suf_audio_runtime_pump_playback(suf_audio_runtime_t *rt, size_t frames) {
    if (rt == NULL || !rt->hw_verified || rt->rt_state == SUF_AUDIO_STATE_FAULT ||
        !rt->uac.playback_alt || !rt->dma.tx_running ||
        frames == 0u || frames > SUF_SAI_BLOCK_FRAMES) {
        return;
    }
    if (rt->dma.tx_busy[rt->dma.next_tx_buf]) {
        return;
    }
    suf_pcm_stereo_t block[SUF_SAI_BLOCK_FRAMES];
    size_t real = suf_uac_playback(&rt->uac, block, frames);
    if (real < frames) {
        rt->underrun_events++;
    }
    uint8_t vol = rt->mgr.codec.hp_muted ? 0u : rt->mgr.state.volume;
    if (vol > 63u) {
        vol = 63u;
    }
    for (size_t i = 0u; i < frames; i++) {
        block[i].left = scale_sample(block[i].left, vol);
        block[i].right = scale_sample(block[i].right, vol);
    }
    if (!suf_sai_edma_submit_tx(&rt->dma, block, frames)) suf_audio_runtime_transport_error(rt);
}

void suf_audio_runtime_on_dma_tx_done(suf_audio_runtime_t *rt, uint8_t buf_idx, size_t actual_frames) {
    if (rt == NULL) {
        return;
    }
    suf_sai_edma_on_tx_done(&rt->dma, buf_idx, actual_frames);
}

void suf_audio_runtime_on_dma_rx_done(suf_audio_runtime_t *rt, uint8_t buf_idx, size_t actual_frames) {
    if (rt == NULL) {
        return;
    }
    int16_t mono[SUF_SAI_BLOCK_FRAMES];
    uint32_t active_token = capture_authorized_now(rt) ? suf_uac_capture_token(&rt->uac) : 0u;
    uint32_t rx_token = 0u;
    size_t got = suf_sai_edma_on_rx_done(&rt->dma, buf_idx, active_token,
                                         actual_frames, mono, &rx_token);
    if (got > 0u && rx_token != 0u && rx_token == active_token) {
        (void)suf_uac_submit_capture(&rt->uac, rx_token, mono, got);
        if (rt->dma.rx_running && capture_authorized_now(rt)) {
            if (!suf_sai_edma_submit_rx(&rt->dma, active_token)) suf_audio_runtime_transport_error(rt);
        }
    }
    suf_memset(mono, 0u, sizeof(mono));
}

void suf_audio_runtime_on_sof(suf_audio_runtime_t *rt, uint32_t sof) {
    if (rt == NULL || !rt->hw_verified || rt->rt_state == SUF_AUDIO_STATE_FAULT) {
        return;
    }
    rt->sof_count++;
    suf_uac_measure(&rt->uac, sof, rt->dma.completed_tx_frames, rt->dma.completed_rx_frames);
    if (rt->uac.playback_alt && rt->uac.playback_clock.valid) {
        rt->last_feedback_q16 = rt->uac.playback_clock.feedback;
        (void)suf_uac_feedback(&rt->uac, false, rt->last_feedback_uac1,
                               sizeof(rt->last_feedback_uac1));
        (void)suf_uac_feedback(&rt->uac, true, rt->last_feedback_uac2,
                               sizeof(rt->last_feedback_uac2));
    }
}
