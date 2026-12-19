/* SPDX-License-Identifier: MIT */
#include "pcm_stream.h"

static uint16_t queue_index(uint16_t read, uint16_t offset) {
    return (uint16_t)((read + offset) % SUF_PCM_CAPACITY);
}

static int16_t decode_s16(const uint8_t *p) {
    uint16_t bits = suf_read_le16(p);
    int32_t sample = (bits <= INT16_MAX) ? (int32_t)bits : (int32_t)bits - 65536;
    return (int16_t)sample;
}

static void count_frames(uint32_t *counter, size_t frames) {
    if (frames > UINT32_MAX - *counter) {
        *counter = UINT32_MAX;
    } else {
        *counter += (uint32_t)frames;
    }
}

static void purge_capture(suf_pcm_stream_t *stream) {
    suf_memset(stream->capture, 0, sizeof stream->capture);
    stream->capture_read = 0;
    stream->capture_count = 0;
}

void suf_pcm_init(suf_pcm_stream_t *stream) {
    suf_memset(stream, 0, sizeof *stream);
}

void suf_pcm_start(suf_pcm_stream_t *stream) {
    suf_pcm_stop(stream);
    stream->running = true;
}

void suf_pcm_stop(suf_pcm_stream_t *stream) {
    stream->running = false;
    stream->capture_enabled = false;
    stream->playback_count = 0;
    stream->playback_read = 0;
    purge_capture(stream);
}

bool suf_pcm_set_capture(suf_pcm_stream_t *stream, bool enabled) {
    if (enabled && !stream->running) {
        return false;
    }
    if (!enabled) {
        purge_capture(stream);
    }
    stream->capture_enabled = enabled;
    return true;
}

size_t suf_pcm_usb_out(suf_pcm_stream_t *stream, const uint8_t *packet, size_t bytes) {
    if (!stream->running || !packet || bytes % 4u != 0u ||
        bytes > 4u * SUF_PCM_USB_MAX_FRAMES) {
        return 0;
    }
    uint16_t frames = (uint16_t)(bytes / 4u);
    if (frames > SUF_PCM_CAPACITY - stream->playback_count) {
        count_frames(&stream->stats.playback_dropped, frames);
        return 0;
    }
    for (uint16_t i = 0; i < frames; ++i) {
        uint16_t index = queue_index(stream->playback_read, stream->playback_count);
        stream->playback[index].left = decode_s16(packet + 4u * i);
        stream->playback[index].right = decode_s16(packet + 4u * i + 2u);
        ++stream->playback_count;
    }
    return bytes;
}

size_t suf_pcm_playback_pull(suf_pcm_stream_t *stream, suf_pcm_stereo_t *dst, size_t frames) {
    if (!dst || frames > SUF_PCM_CAPACITY) {
        return 0;
    }
    size_t available = stream->playback_count;
    size_t real = stream->running ? (frames < available ? frames : available) : 0;
    for (size_t i = 0; i < real; ++i) {
        dst[i] = stream->playback[stream->playback_read];
        stream->playback_read = queue_index(stream->playback_read, 1);
    }
    for (size_t i = real; i < frames; ++i) {
        dst[i] = (suf_pcm_stereo_t){0, 0};
    }
    stream->playback_count -= (uint16_t)real;
    if (stream->running) {
        count_frames(&stream->stats.playback_missing, frames - real);
    }
    return real;
}

size_t suf_pcm_capture_push(suf_pcm_stream_t *stream, const int16_t *src, size_t frames) {
    if (!stream->capture_enabled || !src || frames > SUF_PCM_CAPACITY) {
        return 0;
    }
    size_t accepted = SUF_PCM_CAPACITY - stream->capture_count;
    if (accepted > frames) {
        accepted = frames;
    }
    for (size_t i = 0; i < accepted; ++i) {
        uint16_t index = queue_index(stream->capture_read, stream->capture_count);
        stream->capture[index] = src[i];
        ++stream->capture_count;
    }
    count_frames(&stream->stats.capture_dropped, frames - accepted);
    return accepted;
}

size_t suf_pcm_usb_in(suf_pcm_stream_t *stream, uint8_t *packet, size_t capacity) {
    if (!stream->capture_enabled || !packet) {
        return 0;
    }
    size_t limit = capacity / 2u;
    if (limit > SUF_PCM_USB_MAX_FRAMES) {
        limit = SUF_PCM_USB_MAX_FRAMES;
    }
    size_t frames = stream->capture_count < limit ? stream->capture_count : limit;
    for (size_t i = 0; i < frames; ++i) {
        suf_write_le16(packet + 2u * i, (uint16_t)stream->capture[stream->capture_read]);
        stream->capture_read = queue_index(stream->capture_read, 1);
    }
    stream->capture_count -= (uint16_t)frames;
    return 2u * frames;
}

bool suf_pcm_feedback_fs(uint32_t board_frames, uint32_t usb_frames, uint32_t *feedback) {
    if (!feedback || usb_frames < 8u ||
        board_frames < (uint64_t)47u * usb_frames || board_frames > (uint64_t)49u * usb_frames) {
        return false;
    }
    *feedback = (uint32_t)((((uint64_t)board_frames << 16u) + usb_frames / 2u) / usb_frames);
    return true;
}
