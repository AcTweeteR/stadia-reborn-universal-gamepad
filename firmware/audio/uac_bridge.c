/* SPDX-License-Identifier: MIT */
#include "uac_bridge.h"

#define NOMINAL_Q16 ((SUF_PCM_RATE_HZ / 1000u) << 16u)
#define CLOCK_WINDOW 128u
#define CLOCK_WINDOW_MAX (CLOCK_WINDOW * 2u)

static void revoke_capture(suf_uac_bridge_t *bridge) {
    (void)suf_pcm_set_capture(&bridge->pcm, false);
    /* Reserve zero and fail closed at exhaustion. Re-init only after DMA quiesces. */
    if (bridge->capture_token != UINT32_MAX) {
        ++bridge->capture_token;
    }
    bridge->capture_phase = 0;
    bridge->capture_sof_seen = false;
    bridge->capture_clock = (suf_uac_clock_t){0};
}

void suf_uac_init(suf_uac_bridge_t *bridge) {
    suf_memset(bridge, 0, sizeof *bridge);
    suf_pcm_start(&bridge->pcm);
}

void suf_uac_disconnect(suf_uac_bridge_t *bridge) {
    (void)suf_uac_set_alt(bridge, false, 0);
    (void)suf_uac_set_alt(bridge, true, 0);
}

bool suf_uac_set_alt(suf_uac_bridge_t *bridge, bool capture, uint8_t alt) {
    if (alt > 1u) {
        return false;
    }
    if (capture) {
        bridge->capture_alt = alt == 1u;
        revoke_capture(bridge);
    } else {
        bridge->playback_alt = alt == 1u;
        bridge->pcm.playback_count = 0;
        bridge->pcm.playback_read = 0;
        bridge->playback_clock = (suf_uac_clock_t){0};
    }
    return true;
}

bool suf_uac_allow_capture(suf_uac_bridge_t *bridge, bool allow) {
    if (allow && !bridge->capture_alt) {
        return false;
    }
    revoke_capture(bridge);
    if (allow && bridge->capture_token == UINT32_MAX) {
        return false;
    }
    return suf_pcm_set_capture(&bridge->pcm, allow);
}

uint32_t suf_uac_capture_token(const suf_uac_bridge_t *bridge) {
    return bridge->pcm.capture_enabled ? bridge->capture_token : 0u;
}

static void measure_clock(suf_uac_clock_t *clock, uint32_t sof, uint32_t frames) {
    uint32_t elapsed = sof - clock->sof_origin;
    if (clock->started && elapsed < CLOCK_WINDOW) {
        return;
    }
    if (clock->started && elapsed <= CLOCK_WINDOW_MAX) {
        clock->valid = suf_pcm_feedback_fs(frames - clock->clock_origin, elapsed, &clock->feedback);
    } else {
        clock->valid = false;
    }
    clock->started = true;
    clock->clock_origin = frames;
    clock->sof_origin = sof;
}

void suf_uac_measure(suf_uac_bridge_t *bridge, uint32_t sof,
                     uint32_t playback_frames, uint32_t capture_frames) {
    if (bridge->playback_alt) {
        measure_clock(&bridge->playback_clock, sof, playback_frames);
    }
    if (bridge->pcm.capture_enabled) {
        measure_clock(&bridge->capture_clock, sof, capture_frames);
    }
}

size_t suf_uac_submit_out(suf_uac_bridge_t *bridge, const uint8_t *packet, size_t bytes) {
    return bridge->playback_alt ? suf_pcm_usb_out(&bridge->pcm, packet, bytes) : 0;
}

size_t suf_uac_capture_in(suf_uac_bridge_t *bridge, uint32_t sof, uint8_t *packet, size_t cap) {
    if (!bridge->pcm.capture_enabled || !packet) {
        return 0;
    }
    if (bridge->capture_sof_seen) {
        uint32_t elapsed = sof - bridge->capture_sof;
        if (!elapsed || elapsed >= 0x80000000u) {
            return 0;
        }
        if (elapsed != 1u) {
            bridge->capture_phase = 0;
        }
    }
    bridge->capture_sof_seen = true;
    bridge->capture_sof = sof;
    uint32_t rate = bridge->capture_clock.valid ? bridge->capture_clock.feedback : NOMINAL_Q16;
    bridge->capture_phase += rate;
    size_t bytes = 2u * (bridge->capture_phase >> 16u);
    bridge->capture_phase &= 0xffffu;
    return suf_pcm_usb_in(&bridge->pcm, packet, cap < bytes ? cap : bytes);
}

size_t suf_uac_submit_capture(suf_uac_bridge_t *bridge, uint32_t token,
                              const int16_t *samples, size_t frames) {
    if (!token || token != suf_uac_capture_token(bridge)) {
        return 0;
    }
    return suf_pcm_capture_push(&bridge->pcm, samples, frames);
}

size_t suf_uac_playback(suf_uac_bridge_t *bridge, suf_pcm_stereo_t *dst, size_t frames) {
    return bridge->playback_alt ? suf_pcm_playback_pull(&bridge->pcm, dst, frames) : 0;
}

size_t suf_uac_feedback(const suf_uac_bridge_t *bridge, bool uac2, uint8_t *dst, size_t cap) {
    size_t bytes = uac2 ? 4u : 3u;
    if (!bridge->playback_alt || !bridge->playback_clock.valid || !dst || cap < bytes) {
        return 0;
    }
    uint32_t rate = bridge->playback_clock.feedback;
    if (!uac2) {
        rate = (rate + 2u) >> 2u;
    }
    for (size_t i = 0; i < bytes; ++i) {
        dst[i] = (uint8_t)(rate >> (8u * i));
    }
    return bytes;
}

