/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <string.h>

#include "../../firmware/audio/pcm_stream.h"
#include "../../firmware/audio/ts3a227e.h"

static void test_playback(suf_pcm_stream_t *stream) {
    const uint8_t input[] = {0x00, 0x80, 0xff, 0x7f, 0x01, 0x00, 0xfe, 0xff};
    suf_pcm_stereo_t out[49];
    assert(suf_pcm_usb_out(stream, input, 8) == 0);
    suf_pcm_start(stream);
    assert(suf_pcm_usb_out(stream, input, 7) == 0);
    assert(suf_pcm_usb_out(stream, input, 200) == 0);
    assert(suf_pcm_usb_out(stream, input, sizeof input) == 8);
    assert(suf_pcm_playback_pull(stream, out, 3) == 2);
    assert(out[0].left == -32768 && out[0].right == 32767);
    assert(out[1].left == 1 && out[1].right == -2);
    assert(out[2].left == 0 && out[2].right == 0);
    assert(stream->stats.playback_missing == 1);

    /* Independent ordering oracle across thousands of ring wraps. */
    for (unsigned tick = 0; tick < 1000; ++tick) {
        uint8_t packet[4 * 49];
        for (unsigned i = 0; i < 49; ++i) {
            unsigned phase = (tick * 49 + i) % 256;
            packet[4 * i] = (uint8_t)phase;
            packet[4 * i + 1] = 0;
            packet[4 * i + 2] = (uint8_t)(255u - phase);
            packet[4 * i + 3] = 0;
        }
        assert(suf_pcm_usb_out(stream, packet, sizeof packet) == sizeof packet);
        assert(suf_pcm_playback_pull(stream, out, 49) == 49);
        for (unsigned i = 0; i < 49; ++i) {
            int phase = (int)((tick * 49 + i) % 256);
            assert(out[i].left == phase && out[i].right == 255 - phase);
        }
    }

    const uint8_t silence[4 * 49] = {0};
    for (unsigned i = 0; i < 5; ++i) {
        assert(suf_pcm_usb_out(stream, silence, sizeof silence) == sizeof silence);
    }
    assert(suf_pcm_usb_out(stream, silence, sizeof silence) == 0);
    assert(stream->stats.playback_dropped == 49);
    suf_pcm_stop(stream);
    assert(suf_pcm_playback_pull(stream, out, 1) == 0);
    assert(out[0].left == 0 && out[0].right == 0);
}

static void test_capture(suf_pcm_stream_t *stream) {
    const int16_t input[] = {0x1234, -32768, 32767};
    const uint8_t expected[] = {0x34, 0x12, 0x00, 0x80, 0xff, 0x7f};
    uint8_t out[98];
    assert(!suf_pcm_set_capture(stream, true));
    suf_pcm_start(stream);
    assert(suf_pcm_capture_push(stream, input, 3) == 0);
    assert(suf_pcm_usb_in(stream, out, sizeof out) == 0);
    assert(suf_pcm_set_capture(stream, true));
    assert(suf_pcm_capture_push(stream, input, 3) == 3);
    memset(out, 0xa5, sizeof out);
    assert(suf_pcm_usb_in(stream, out, 5) == 4);
    assert(!memcmp(out, expected, 4) && out[4] == 0xa5);
    assert(suf_pcm_usb_in(stream, out, sizeof out) == 2);
    assert(!memcmp(out, expected + 4, 2));
    assert(suf_pcm_capture_push(stream, input, 3) == 3);
    assert(suf_pcm_set_capture(stream, false));
    assert(suf_pcm_set_capture(stream, true));
    assert(suf_pcm_usb_in(stream, out, sizeof out) == 0);

    int16_t batch[256] = {0};
    assert(suf_pcm_capture_push(stream, batch, 256) == 256);
    assert(suf_pcm_capture_push(stream, input, 3) == 0);
    assert(stream->stats.capture_dropped == 3);
    assert(suf_pcm_usb_in(stream, out, sizeof out) == 98);

    suf_pcm_start(stream);
    assert(suf_pcm_capture_push(stream, input, 3) == 0);
    assert(suf_pcm_usb_in(stream, out, sizeof out) == 0);
}

static void test_reference_vectors(void) {
    uint32_t feedback;
    assert(suf_pcm_feedback_fs(480, 10, &feedback) && feedback == 0x300000u);
    assert(suf_pcm_feedback_fs(481, 10, &feedback) && feedback == 0x30199au);
    assert(!suf_pcm_feedback_fs(481, 1, &feedback));
    assert(!suf_pcm_feedback_fs(500, 10, &feedback));

    /* TI SCDS358B Table 12, absolute byte values. */
    const uint8_t bytes[] = {0x0, 0x9, 0xc, 0xa, 0x8, 0xf, 0x4, 0x4c};
    const suf_jack_state_t expected[] = {
        SUF_JACK_NONE, SUF_JACK_HEADPHONES_3POLE,
        SUF_JACK_HEADSET_4POLE, SUF_JACK_HEADSET_4POLE,
        SUF_JACK_NONE, SUF_JACK_NONE, SUF_JACK_NONE, SUF_JACK_HEADSET_4POLE,
    };
    for (size_t i = 0; i < sizeof bytes; ++i) {
        suf_ts3a227e_sample_t sample;
        suf_ts3a227e_decode_status(bytes[i], &sample);
        assert(sample.jack == expected[i]);
        assert(sample.inline_buttons == 0);
    }
}

int main(void) {
    suf_pcm_stream_t stream;
    suf_pcm_init(&stream);
    test_playback(&stream);
    test_capture(&stream);
    test_reference_vectors();
    return 0;
}

