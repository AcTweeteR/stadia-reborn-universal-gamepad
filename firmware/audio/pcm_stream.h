/* SPDX-License-Identifier: MIT */
#ifndef SUF_PCM_STREAM_H
#define SUF_PCM_STREAM_H

#include "../core/suf_types.h"

#define SUF_PCM_RATE_HZ 48000u
#define SUF_PCM_CAPACITY 256u
/* Full-speed, 48 kHz, with one frame of margin for asynchronous clocks. */
#define SUF_PCM_USB_MAX_FRAMES 49u

typedef struct {
    int16_t left;
    int16_t right;
} suf_pcm_stereo_t;

typedef struct {
    uint32_t playback_missing;
    uint32_t playback_dropped;
    uint32_t capture_dropped;
} suf_pcm_stats_t;

typedef struct {
    suf_pcm_stereo_t playback[SUF_PCM_CAPACITY];
    int16_t capture[SUF_PCM_CAPACITY];
    uint16_t playback_read, playback_count;
    uint16_t capture_read, capture_count;
    bool running;
    bool capture_enabled;
    suf_pcm_stats_t stats;
} suf_pcm_stream_t;

/*
 * Call from one serialized pump. A board adapter publishes DMA completions to
 * that pump and owns its DMA buffers, cache maintenance and codec sequencing.
 * These queues are not DMA targets. Frames from the adapter are native int16.
 */
void suf_pcm_init(suf_pcm_stream_t *stream);
void suf_pcm_start(suf_pcm_stream_t *stream);
void suf_pcm_stop(suf_pcm_stream_t *stream);
/* Local consent after routing is established. Revocation purges queued samples.
 * Stop on disconnect, routing loss, clock failure or USB alt setting reset. */
bool suf_pcm_set_capture(suf_pcm_stream_t *stream, bool enabled);

/* USB transport. Little-endian S16 PCM. Returns bytes accepted or emitted. */
size_t suf_pcm_usb_out(suf_pcm_stream_t *stream, const uint8_t *packet, size_t bytes);
size_t suf_pcm_usb_in(suf_pcm_stream_t *stream, uint8_t *packet, size_t capacity);

/* Board transport. Playback zero-fills only missing output frames and returns
 * the number of real frames. Capture accepts only samples after consent. */
size_t suf_pcm_playback_pull(suf_pcm_stream_t *stream, suf_pcm_stereo_t *dst, size_t frames);
size_t suf_pcm_capture_push(suf_pcm_stream_t *stream, const int16_t *src, size_t frames);

/* Estimate full-speed feedback in samples per USB frame, Q16.16.
 * Use board frame completions and USB SOF counts over the same window.
 * TinyUSB can serialize Q16.16 or convert to Q10.14 for the selected class. */
bool suf_pcm_feedback_fs(uint32_t board_frames, uint32_t usb_frames, uint32_t *feedback);

#endif
