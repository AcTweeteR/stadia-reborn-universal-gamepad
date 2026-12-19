/* SPDX-License-Identifier: MIT */
#ifndef SUF_UAC_BRIDGE_H
#define SUF_UAC_BRIDGE_H

#include "pcm_stream.h"

typedef struct {
    uint32_t sof_origin;
    uint32_t clock_origin;
    uint32_t feedback;
    bool started;
    bool valid;
} suf_uac_clock_t;

typedef struct {
    suf_pcm_stream_t pcm;
    suf_uac_clock_t playback_clock;
    suf_uac_clock_t capture_clock;
    uint32_t capture_token;
    uint32_t capture_sof;
    uint32_t capture_phase;
    bool playback_alt;
    bool capture_alt;
    bool capture_sof_seen;
} suf_uac_bridge_t;

/* Full-speed 48 kHz stereo OUT / mono IN, S16LE. Run on one serialized
 * worker. ISR/DMA publish completion and an immutable submission token via
 * the board's synchronized handoff. Never call this adapter from the ISR. */
void suf_uac_init(suf_uac_bridge_t *bridge);
void suf_uac_disconnect(suf_uac_bridge_t *bridge);
bool suf_uac_set_alt(suf_uac_bridge_t *bridge, bool capture, uint8_t alt);
bool suf_uac_allow_capture(suf_uac_bridge_t *bridge, bool allow);
uint32_t suf_uac_capture_token(const suf_uac_bridge_t *bridge);

/* The SOF counter is extended to 32 bits by the USB adapter. Supply actual
 * completed hardware frame totals, never the counts requested from DMA. */
void suf_uac_measure(suf_uac_bridge_t *bridge, uint32_t sof,
                     uint32_t playback_frames, uint32_t capture_frames);

/* OUT data callback and IN packet planner. One capture packet per SOF. */
size_t suf_uac_submit_out(suf_uac_bridge_t *bridge, const uint8_t *packet, size_t bytes);
size_t suf_uac_capture_in(suf_uac_bridge_t *bridge, uint32_t sof, uint8_t *packet, size_t cap);

/* The board owns audio buffers. Tag capture submissions with the current
 * token and discard stale completions. A zero token cannot submit capture. */
size_t suf_uac_submit_capture(suf_uac_bridge_t *bridge, uint32_t token,
                              const int16_t *samples, size_t frames);
size_t suf_uac_playback(suf_uac_bridge_t *bridge, suf_pcm_stereo_t *dst, size_t frames);

/* Payload for FS explicit feedback. Returns zero until the clock is valid
 * or if the endpoint buffer is too small. UAC1 and UAC2 use different widths. */
size_t suf_uac_feedback(const suf_uac_bridge_t *bridge, bool uac2, uint8_t *dst, size_t cap);

#endif
