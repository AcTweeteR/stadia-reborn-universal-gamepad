/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../../firmware/audio/audio_runtime.h"

/* Simulated I2C peripherals: WM8904 (0x1A) + TS3A227E (0x3B). */
typedef struct {
    uint16_t wm_regs[256];
    uint8_t ts_reg_0b, ts_mode, ts_events;
    uint32_t read_calls;
    uint32_t write_calls;
    bool fail_wm_probe;
    bool fail_wm_write, fail_ts, busy;
} sim_i2c_t;

static int sim_i2c_write(void *ctx, uint8_t addr, uint8_t reg, const uint8_t *data, size_t len) {
    sim_i2c_t *s = (sim_i2c_t *)ctx;
    s->write_calls++;
    if (addr == SUF_WM8904_I2C_ADDR && len == 2u) {
        if (s->fail_wm_write) {
            return -1;
        }
        if (reg == 0x6fu && suf_read_be16(data)==0x100u) s->wm_regs[0x70] = 22u << 4;
        s->wm_regs[reg] = suf_read_be16(data);
        return 0;
    }
    return -1;
}

static int sim_i2c_read(void *ctx, uint8_t addr, uint8_t reg, uint8_t *data, size_t len) {
    sim_i2c_t *s = (sim_i2c_t *)ctx;
    s->read_calls++;
    if (addr == SUF_WM8904_I2C_ADDR && len == 2u) {
        if (s->fail_wm_probe && reg == SUF_WM8904_REG_SW_RESET) {
            return -1;
        }
        suf_write_be16(data, (s->busy && reg==0x70) ? 1u : s->wm_regs[reg]);
        return 0;
    }
    if (addr == 0x3b && len == 1 && (reg == 5 || reg == 2)) {
        data[0] = reg == 5 ? s->ts_mode : s->ts_events;
        if (reg == 2) s->ts_events = 0;
        return 0;
    }
    if (addr == SUF_TS3A227E_I2C_ADDR && reg == SUF_TS3A227E_REG_ACCESSORY && len == 1u) {
        if (s->fail_ts) return -1;
        data[0] = s->ts_reg_0b;
        return 0;
    }
    return -1;
}

static void sim_i2c_init(sim_i2c_t *s) {
    memset(s, 0, sizeof(*s));
    s->wm_regs[SUF_WM8904_REG_SW_RESET] = SUF_WM8904_CHIP_ID;
    s->ts_reg_0b = 0x00u; /* Unplugged */
}

/* Simulated SAI1 / DMAMUX / eDMA backend with cache tracking. */
typedef struct {
    uint32_t start_calls;
    uint32_t stop_calls;
    uint32_t clean_calls;
    uint32_t invalidate_calls;
    uint32_t submit_tx_calls;
    uint32_t submit_rx_calls;
    int16_t last_tx[SUF_SAI_BLOCK_FRAMES * 2u];
    size_t last_tx_frames;
    uint8_t last_tx_buf;
    int16_t *rx_slot_ptr[SUF_SAI_PING_PONG];
    size_t rx_slot_frames[SUF_SAI_PING_PONG];
    uint8_t last_rx_buf;
    bool fail_start;
    bool tx_active;
    bool rx_active;
} sim_dma_t;

static bool sim_dma_start(void *ctx, bool tx, bool rx) {
    sim_dma_t *d = (sim_dma_t *)ctx;
    d->start_calls++;
    if (d->fail_start) {
        return false;
    }
    if (tx) d->tx_active = true;
    if (rx) d->rx_active = true;
    return true;
}

static bool sim_dma_stop(void *ctx, bool tx, bool rx) {
    sim_dma_t *d = (sim_dma_t *)ctx;
    d->stop_calls++;
    if (tx) d->tx_active = false;
    if (rx) d->rx_active = false;
    return true;
}

static void sim_dma_clean(void *ctx, const void *addr, size_t len) {
    sim_dma_t *d = (sim_dma_t *)ctx;
    assert(((uintptr_t)addr % 32u) == 0u);
    assert(len > 0u);
    d->clean_calls++;
}

static void sim_dma_invalidate(void *ctx, void *addr, size_t len) {
    sim_dma_t *d = (sim_dma_t *)ctx;
    assert(((uintptr_t)addr % 32u) == 0u);
    assert((len % 32u) == 0u);
    d->invalidate_calls++;
}

static bool sim_dma_submit_tx(void *ctx, uint8_t buf_idx, const int16_t *stereo, size_t frames) {
    sim_dma_t *d = (sim_dma_t *)ctx;
    d->submit_tx_calls++;
    d->last_tx_buf = buf_idx;
    d->last_tx_frames = frames;
    memcpy(d->last_tx, stereo, frames * 2u * sizeof(int16_t));
    return true;
}

static bool sim_dma_submit_rx(void *ctx, uint8_t buf_idx, int16_t *mono, size_t frames) {
    sim_dma_t *d = (sim_dma_t *)ctx;
    assert(d->clean_calls > d->submit_rx_calls + d->submit_tx_calls);
    d->submit_rx_calls++;
    d->last_rx_buf = buf_idx;
    d->rx_slot_ptr[buf_idx] = mono;
    d->rx_slot_frames[buf_idx] = frames;
    return true;
}

typedef struct {
    sim_i2c_t i2c_state;
    suf_i2c_bus_t i2c_bus;
    sim_dma_t dma_state;
    suf_sai_dma_ops_t dma_ops;
    suf_audio_runtime_t rt;
} harness_t;

static void harness_setup(harness_t *h, bool hw_verified) {
    memset(h, 0, sizeof(*h));
    sim_i2c_init(&h->i2c_state);
    h->i2c_bus.ctx = &h->i2c_state;
    h->i2c_bus.write = sim_i2c_write;
    h->i2c_bus.read = sim_i2c_read;

    h->dma_ops.ctx = &h->dma_state;
    h->dma_ops.start = sim_dma_start;
    h->dma_ops.stop = sim_dma_stop;
    h->dma_ops.clean_dcache = sim_dma_clean;
    h->dma_ops.invalidate_dcache = sim_dma_invalidate;
    h->dma_ops.submit_tx = sim_dma_submit_tx;
    h->dma_ops.submit_rx = sim_dma_submit_rx;

    bool ok = suf_audio_runtime_init(&h->rt, &h->i2c_bus, &h->dma_ops, hw_verified, true, true);
    assert(ok);
}

static void plug_jack(harness_t *h, uint8_t reg_0b, uint32_t *now_ms) {
    h->i2c_state.ts_reg_0b = reg_0b;
    assert(!suf_audio_runtime_poll(&h->rt, *now_ms));
    *now_ms += SUF_JACK_DEBOUNCE_MS;
    assert(suf_audio_runtime_poll(&h->rt, *now_ms));
    *now_ms += 10u;
}

static void pack_stereo(uint8_t *dst, const suf_pcm_stereo_t *src, size_t frames) {
    for (size_t i = 0u; i < frames; i++) {
        suf_write_le16(dst + 4u * i, (uint16_t)src[i].left);
        suf_write_le16(dst + 4u * i + 2u, (uint16_t)src[i].right);
    }
}

static int16_t sine_48(size_t k) {
    static const int16_t q[13] = {
        0, 2611, 5176, 7654, 10000, 12175, 14142, 15867,
        17321, 18478, 19319, 19829, 20000
    };
    k %= 48u;
    if (k <= 12u) return q[k];
    if (k <= 24u) return q[24u - k];
    if (k <= 36u) return (int16_t)(-q[k - 24u]);
    return (int16_t)(-q[48u - k]);
}

/* Signal 1: Unverified-hardware safety gate. */
static void test_01_unverified_safety_gate(void) {
    harness_t h;
    harness_setup(&h, false);
    assert(h.rt.rt_state == SUF_AUDIO_STATE_DISABLED_UNVERIFIED);
    assert(h.rt.mgr.state.mic_muted);
    assert(!h.rt.mgr.state.usb_uac_enabled);
    assert(!suf_audio_runtime_poll(&h.rt, 100u));
    assert(!suf_audio_runtime_set_alt(&h.rt, false, 1u));
    assert(!suf_audio_runtime_set_alt(&h.rt, true, 1u));
    assert(!suf_audio_runtime_set_mic_muted(&h.rt, false));
    assert(!suf_sai_edma_start(&h.rt.dma, true, true));

    uint8_t pkt[192] = {0};
    assert(suf_audio_runtime_usb_out(&h.rt, pkt, sizeof(pkt)) == 0u);
    assert(suf_audio_runtime_usb_in(&h.rt, 1u, pkt, sizeof(pkt)) == 0u);
    suf_audio_runtime_pump_playback(&h.rt, 48u);
    suf_audio_runtime_on_sof(&h.rt, 1u);

    assert(h.i2c_state.read_calls == 0u);
    assert(h.i2c_state.write_calls == 0u);
    assert(h.dma_state.start_calls == 0u);
    assert(h.dma_state.submit_tx_calls == 0u);
    assert(h.dma_state.submit_rx_calls == 0u);
    assert(h.rt.dma.completed_tx_frames == 0u);
    assert(h.rt.dma.completed_rx_frames == 0u);
}

/* Signal 2: Deterministic PCM pattern roundtrip. */
static void test_02_deterministic_pattern_roundtrip(void) {
    harness_t h;
    harness_setup(&h, true);
    uint32_t now = 10u;
    plug_jack(&h, SUF_TS3A227E_BIT_DET | SUF_TS3A227E_BIT_MIC, &now);
    assert(h.rt.rt_state == SUF_AUDIO_STATE_HEADSET_4POLE_MUTED);
    suf_audio_runtime_set_volume(&h.rt, 63u);
    assert(suf_audio_runtime_set_alt(&h.rt, false, 1u));
    assert(suf_audio_runtime_set_alt(&h.rt, true, 1u));
    assert(suf_audio_runtime_set_mic_muted(&h.rt, false));
    assert(h.rt.rt_state == SUF_AUDIO_STATE_CAPTURE_AUTHORIZED);

    suf_pcm_stereo_t tx_in[48];
    int16_t rx_in[48];
    for (size_t i = 0u; i < 48u; i++) {
        tx_in[i].left = (int16_t)(0x1000 + (int)i * 73);
        tx_in[i].right = (int16_t)(-0x2000 - (int)i * 37);
        rx_in[i] = (int16_t)(0x0555 ^ (int)(i * 0x111));
    }
    uint8_t out_pkt[48u * 4u];
    pack_stereo(out_pkt, tx_in, 48u);
    assert(suf_audio_runtime_usb_out(&h.rt, out_pkt, sizeof(out_pkt)) == sizeof(out_pkt));
    suf_audio_runtime_pump_playback(&h.rt, 48u);
    assert(h.dma_state.last_tx_frames == 48u);
    assert(h.rt.dma.completed_tx_frames == 0u); /* Not yet completed. */
    for (size_t i = 0u; i < 48u; i++) {
        assert(h.dma_state.last_tx[2u * i] == tx_in[i].left);
        assert(h.dma_state.last_tx[2u * i + 1u] == tx_in[i].right);
    }
    suf_audio_runtime_on_dma_tx_done(&h.rt, h.dma_state.last_tx_buf, 48u);
    assert(h.rt.dma.completed_tx_frames == 48u);
    assert(h.rt.dma.cache_cleans == 3u); /* two RX slots and one TX */

    memcpy(h.dma_state.rx_slot_ptr[0], rx_in, sizeof(rx_in));
    suf_audio_runtime_on_dma_rx_done(&h.rt, 0u, 48u);
    assert(h.rt.dma.completed_rx_frames == 48u);
    assert(h.rt.dma.cache_invalidations == 1u);

    uint8_t in_pkt[96];
    assert(suf_audio_runtime_usb_in(&h.rt, 1u, in_pkt, sizeof(in_pkt)) == sizeof(in_pkt));
    for (size_t i = 0u; i < 48u; i++) {
        assert((int16_t)suf_read_le16(in_pkt + 2u * i) == rx_in[i]);
    }
}

/* Signal 3: 1 kHz sine wave (exact 48 samples/period at 48 kHz). */
static void test_03_sine_1khz(void) {
    harness_t h;
    harness_setup(&h, true);
    uint32_t now = 0u;
    plug_jack(&h, SUF_TS3A227E_BIT_DET | SUF_TS3A227E_BIT_MIC, &now);
    suf_audio_runtime_set_volume(&h.rt, 63u);
    assert(suf_audio_runtime_set_alt(&h.rt, false, 1u));
    assert(suf_audio_runtime_set_alt(&h.rt, true, 1u));
    assert(suf_audio_runtime_set_mic_muted(&h.rt, false));

    suf_pcm_stereo_t wave[48];
    int16_t mono[48];
    for (size_t i = 0u; i < 48u; i++) {
        int16_t s = sine_48(i);
        wave[i].left = s;
        wave[i].right = (int16_t)(-s);
        mono[i] = s;
    }
    assert(wave[0].left == 0 && wave[12].left == 20000 && wave[24].left == 0 && wave[36].left == -20000);
    uint8_t pkt[48u * 4u];
    pack_stereo(pkt, wave, 48u);
    assert(suf_audio_runtime_usb_out(&h.rt, pkt, sizeof(pkt)) == sizeof(pkt));
    suf_audio_runtime_pump_playback(&h.rt, 48u);
    for (size_t i = 0u; i < 48u; i++) {
        assert(h.dma_state.last_tx[2u * i] == wave[i].left);
        assert(h.dma_state.last_tx[2u * i + 1u] == wave[i].right);
    }
    suf_audio_runtime_on_dma_tx_done(&h.rt, 0u, 48u);

    memcpy(h.dma_state.rx_slot_ptr[0], mono, sizeof(mono));
    suf_audio_runtime_on_dma_rx_done(&h.rt, 0u, 48u);
    uint8_t in_pkt[96];
    assert(suf_audio_runtime_usb_in(&h.rt, 1u, in_pkt, sizeof(in_pkt)) == 96u);
    for (size_t i = 0u; i < 48u; i++) {
        assert((int16_t)suf_read_le16(in_pkt + 2u * i) == mono[i]);
    }
}

/* Signal 4: Dirac impulse propagation. */
static void test_04_dirac_impulse(void) {
    harness_t h;
    harness_setup(&h, true);
    uint32_t plugged_at = 0;
    plug_jack(&h, SUF_TS3A227E_BIT_DET | SUF_TS3A227E_BIT_TRS, &plugged_at);
    suf_audio_runtime_set_volume(&h.rt, 63u);
    assert(suf_audio_runtime_set_alt(&h.rt, false, 1u));

    suf_pcm_stereo_t impulse[48];
    memset(impulse, 0, sizeof(impulse));
    impulse[0].left = 32767;
    impulse[17].right = -32767;
    uint8_t pkt[48u * 4u];
    pack_stereo(pkt, impulse, 48u);
    assert(suf_audio_runtime_usb_out(&h.rt, pkt, sizeof(pkt)) == sizeof(pkt));
    suf_audio_runtime_pump_playback(&h.rt, 48u);
    for (size_t i = 0u; i < 48u; i++) {
        assert(h.dma_state.last_tx[2u * i] == (i == 0u ? 32767 : 0));
        assert(h.dma_state.last_tx[2u * i + 1u] == (i == 17u ? -32767 : 0));
    }
}

/* Signal 5: Ramp waveform (-32768..+32767). */
static void test_05_ramp_waveform(void) {
    harness_t h;
    harness_setup(&h, true);
    uint32_t plugged_at = 0;
    plug_jack(&h, SUF_TS3A227E_BIT_DET | SUF_TS3A227E_BIT_TRS, &plugged_at);
    suf_audio_runtime_set_volume(&h.rt, 63u);
    assert(suf_audio_runtime_set_alt(&h.rt, false, 1u));

    suf_pcm_stereo_t ramp[48];
    for (size_t i = 0u; i < 48u; i++) {
        int32_t v = -32768 + (int32_t)((i * 65535u) / 47u);
        ramp[i].left = (int16_t)v;
        ramp[i].right = (int16_t)(-32767 + (int32_t)(((47u - i) * 65534u) / 47u));
    }
    assert(ramp[0].left == -32768 && ramp[47].left == 32767);
    uint8_t pkt[48u * 4u];
    pack_stereo(pkt, ramp, 48u);
    assert(suf_audio_runtime_usb_out(&h.rt, pkt, sizeof(pkt)) == sizeof(pkt));
    suf_audio_runtime_pump_playback(&h.rt, 48u);
    for (size_t i = 0u; i < 48u; i++) {
        assert(h.dma_state.last_tx[2u * i] == ramp[i].left);
        assert(h.dma_state.last_tx[2u * i + 1u] == ramp[i].right);
    }
}

/* Signal 6: Silence zero-fill on playback underrun vs 0-byte unauthorized capture. */
static void test_06_underrun_silence_vs_unauth_zero_bytes(void) {
    harness_t h;
    harness_setup(&h, true);
    assert(suf_audio_runtime_set_alt(&h.rt, false, 1u));
    memset(h.dma_state.last_tx, 0x55, sizeof(h.dma_state.last_tx));

    suf_audio_runtime_pump_playback(&h.rt, 48u);
    assert(h.rt.underrun_events == 1u);
    assert(h.rt.uac.pcm.stats.playback_missing == 48u);
    for (size_t i = 0u; i < 96u; i++) {
        assert(h.dma_state.last_tx[i] == 0);
    }

    uint8_t in_pkt[96];
    memset(in_pkt, 0xA5, sizeof(in_pkt));
    assert(suf_audio_runtime_usb_in(&h.rt, 1u, in_pkt, sizeof(in_pkt)) == 0u);
    assert(in_pkt[0] == 0xA5u); /* Buffer untouched, no silence fabricated. */
}

/* Signal 7: Stereo L/R channel separation. */
static void test_07_stereo_lr_separation(void) {
    harness_t h;
    harness_setup(&h, true);
    uint32_t plugged_at = 0;
    plug_jack(&h, SUF_TS3A227E_BIT_DET | SUF_TS3A227E_BIT_TRS, &plugged_at);
    suf_audio_runtime_set_volume(&h.rt, 63u);
    assert(suf_audio_runtime_set_alt(&h.rt, false, 1u));

    suf_pcm_stereo_t lr[48];
    for (size_t i = 0u; i < 48u; i++) {
        lr[i].left = 10000;
        lr[i].right = -10000;
    }
    uint8_t pkt[48u * 4u];
    pack_stereo(pkt, lr, 48u);
    assert(suf_audio_runtime_usb_out(&h.rt, pkt, sizeof(pkt)) == sizeof(pkt));
    suf_audio_runtime_pump_playback(&h.rt, 48u);
    for (size_t i = 0u; i < 48u; i++) {
        assert(h.dma_state.last_tx[2u * i] == 10000);
        assert(h.dma_state.last_tx[2u * i + 1u] == -10000);
    }
}

/* Signal 8: Authorized mono mic capture requires ALL 4 conditions. */
static void test_08_consent_gate_all_four_conditions(void) {
    harness_t h;
    harness_setup(&h, true);
    uint8_t in_pkt[96];
    uint32_t now = 0u;

    /* Missing jack and capture_alt. */
    assert(!suf_audio_runtime_set_mic_muted(&h.rt, false));
    assert(h.rt.mgr.state.mic_muted);
    assert(suf_audio_runtime_usb_in(&h.rt, 1u, in_pkt, sizeof(in_pkt)) == 0u);

    /* 3-pole headphones + capture_alt still refused. */
    plug_jack(&h, SUF_TS3A227E_BIT_DET | SUF_TS3A227E_BIT_TRS, &now);
    assert(h.rt.rt_state == SUF_AUDIO_STATE_PLAYBACK_READY);
    assert(suf_audio_runtime_set_alt(&h.rt, true, 1u));
    assert(!suf_audio_runtime_set_mic_muted(&h.rt, false));
    assert(h.rt.mgr.state.mic_muted);
    assert(suf_audio_runtime_usb_in(&h.rt, 2u, in_pkt, sizeof(in_pkt)) == 0u);

    /* 4-pole headset without capture_alt refused (replug clears alt consent). */
    plug_jack(&h, SUF_TS3A227E_BIT_DET | SUF_TS3A227E_BIT_MIC, &now);
    assert(suf_audio_runtime_set_alt(&h.rt, true, 0u));
    assert(!suf_audio_runtime_set_mic_muted(&h.rt, false));
    assert(h.rt.mgr.state.mic_muted);

    /* All 4 conditions satisfied: hw_verified + 4-pole + capture_alt + no fault. */
    assert(suf_audio_runtime_set_alt(&h.rt, true, 1u));
    assert(suf_audio_runtime_set_mic_muted(&h.rt, false));
    assert(!h.rt.mgr.state.mic_muted);
    assert(h.rt.rt_state == SUF_AUDIO_STATE_CAPTURE_AUTHORIZED);
    assert(h.dma_state.submit_rx_calls == 2u); /* Both ping-pong slots armed. */

    int16_t sample = 1234;
    for (size_t i = 0u; i < 48u; i++) {
        h.dma_state.rx_slot_ptr[0][i] = (int16_t)(sample + (int)i);
    }
    suf_audio_runtime_on_dma_rx_done(&h.rt, 0u, 48u);
    assert(h.dma_state.submit_rx_calls == 3u); /* Re-armed slot 0. */
    assert(suf_audio_runtime_usb_in(&h.rt, 3u, in_pkt, sizeof(in_pkt)) == 96u);
    assert(h.rt.capture_packets_emitted == 1u);
}

/* Signal 9: Saturation clamping (INT16_MAX / INT16_MIN). */
static void test_09_saturation_clamping(void) {
    harness_t h;
    harness_setup(&h, true);
    uint32_t plugged_at = 0;
    plug_jack(&h, SUF_TS3A227E_BIT_DET | SUF_TS3A227E_BIT_TRS, &plugged_at);
    suf_audio_runtime_set_volume(&h.rt, 63u);
    assert(suf_audio_runtime_set_alt(&h.rt, false, 1u));

    suf_pcm_stereo_t ext[48];
    for (size_t i = 0u; i < 48u; i++) {
        ext[i].left = (i & 1u) ? INT16_MAX : INT16_MIN;
        ext[i].right = (i & 1u) ? INT16_MIN : INT16_MAX;
    }
    uint8_t pkt[48u * 4u];
    pack_stereo(pkt, ext, 48u);
    assert(suf_audio_runtime_usb_out(&h.rt, pkt, sizeof(pkt)) == sizeof(pkt));
    suf_audio_runtime_pump_playback(&h.rt, 48u);
    for (size_t i = 0u; i < 48u; i++) {
        assert(h.dma_state.last_tx[2u * i] == ext[i].left);
        assert(h.dma_state.last_tx[2u * i + 1u] == ext[i].right);
    }
}

/* Signal 10: Live unplug mid-capture revokes consent, purges PCM, discards stale DMA RX. */
static void test_10_unplug_mid_capture_and_stale_rx(void) {
    harness_t h;
    harness_setup(&h, true);
    uint32_t now = 0u;
    plug_jack(&h, SUF_TS3A227E_BIT_DET | SUF_TS3A227E_BIT_MIC, &now);
    assert(suf_audio_runtime_set_alt(&h.rt, true, 1u));
    assert(suf_audio_runtime_set_mic_muted(&h.rt, false));
    assert(h.rt.rt_state == SUF_AUDIO_STATE_CAPTURE_AUTHORIZED);

    /* Deliver one valid block into capture queue before unplug. */
    for (size_t i = 0u; i < 48u; i++) {
        h.dma_state.rx_slot_ptr[0][i] = 777;
    }
    suf_audio_runtime_on_dma_rx_done(&h.rt, 0u, 48u);
    assert(h.rt.uac.pcm.capture_count == 48u);

    /* Unplug mid-flight while slot 1 still holds stale mic audio. */
    for (size_t i = 0u; i < 48u; i++) {
        h.dma_state.rx_slot_ptr[1][i] = 999;
    }
    plug_jack(&h, 0x00u, &now);
    assert(h.rt.jack_changed_pending);
    assert(h.rt.rt_state == SUF_AUDIO_STATE_IDLE_NO_JACK);
    assert(!h.rt.user_capture_consent);
    assert(h.rt.mgr.state.mic_muted);
    assert(h.rt.uac.pcm.capture_count == 0u);
    assert(!h.rt.dma.rx_running);

    /* Late DMA completion for slot 1 must be discarded and zeroed. */
    uint32_t prev_frames = h.rt.dma.completed_rx_frames;
    suf_audio_runtime_on_dma_rx_done(&h.rt, 1u, 48u);
    assert(h.rt.dma.stale_rx_discarded == 1u);
    assert(h.rt.dma.completed_rx_frames == prev_frames);
    assert(h.rt.uac.pcm.capture_count == 0u);
    uint8_t in_pkt[96];
    assert(suf_audio_runtime_usb_in(&h.rt, 10u, in_pkt, sizeof(in_pkt)) == 0u);

    /* Also verify direct token mismatch while rx_busy is still true. */
    suf_sai_edma_t dma;
    suf_sai_edma_init(&dma, &h.dma_ops, true);
    assert(suf_sai_edma_start(&dma, false, true));
    assert(!suf_sai_edma_submit_rx(&dma, 0u)); /* Zero token rejected. */
    assert(suf_sai_edma_submit_rx(&dma, 42u));
    for (size_t i = 0u; i < 48u; i++) {
        dma.bufs->rx_buf[0][i] = 321;
    }
    int16_t out[48];
    uint32_t out_tok = 99u;
    assert(suf_sai_edma_on_rx_done(&dma, 0u, 43u, 48u, out, &out_tok) == 0u);
    assert(out_tok == 0u);
    assert(dma.stale_rx_discarded == 1u);
    for (size_t i = 0u; i < 48u; i++) {
        assert(dma.bufs->rx_buf[0][i] == 0);
    }
}

/* Signal 11: Live volume & mute control (0..63). */
static void test_11_volume_and_mute_control(void) {
    harness_t h;
    harness_setup(&h, true);
    uint32_t plugged_at = 0;
    plug_jack(&h, SUF_TS3A227E_BIT_DET | SUF_TS3A227E_BIT_TRS, &plugged_at);
    assert(suf_audio_runtime_set_alt(&h.rt, false, 1u));

    suf_audio_runtime_set_volume(&h.rt, 100u); /* Clamps to 63. */
    assert(h.rt.mgr.state.volume == 63u);
    suf_audio_runtime_step_volume(&h.rt, -32); /* 31. */
    assert(h.rt.mgr.state.volume == 31u);
    suf_audio_runtime_step_volume(&h.rt, -100); /* Clamps to 0. */
    assert(h.rt.mgr.state.volume == 0u);

    suf_pcm_stereo_t full[48];
    for (size_t i = 0u; i < 48u; i++) {
        full[i].left = 20000;
        full[i].right = -20000;
    }
    uint8_t pkt[48u * 4u];
    pack_stereo(pkt, full, 48u);

    assert(suf_audio_runtime_usb_out(&h.rt, pkt, sizeof(pkt)) == sizeof(pkt));
    suf_audio_runtime_pump_playback(&h.rt, 48u);
    assert(h.dma_state.last_tx[0] == 0 && h.dma_state.last_tx[1] == 0);
    suf_audio_runtime_on_dma_tx_done(&h.rt, 0u, 48u);

    suf_audio_runtime_set_volume(&h.rt, 32u);
    assert(suf_audio_runtime_usb_out(&h.rt, pkt, sizeof(pkt)) == sizeof(pkt));
    suf_audio_runtime_pump_playback(&h.rt, 48u);
    int16_t expected_l = (int16_t)((20000 * 32) / 63);
    assert(h.dma_state.last_tx[0] == expected_l);
    assert(h.dma_state.last_tx[1] == -expected_l);
    suf_audio_runtime_on_dma_tx_done(&h.rt, 1u, 48u);

    assert(suf_wm8904_set_hp_mute(&h.rt.mgr.codec, true) == 0);
    assert(suf_audio_runtime_usb_out(&h.rt, pkt, sizeof(pkt)) == sizeof(pkt));
    suf_audio_runtime_pump_playback(&h.rt, 48u);
    assert(h.dma_state.last_tx[0] == 0 && h.dma_state.last_tx[1] == 0);
}

/* Signal 12: Adaptive 48 vs 49 frame packets under USB clock drift. */
static void test_12_adaptive_48_49_packets(void) {
    harness_t h;
    harness_setup(&h, true);
    uint32_t now = 0u;
    plug_jack(&h, SUF_TS3A227E_BIT_DET | SUF_TS3A227E_BIT_MIC, &now);
    assert(suf_audio_runtime_set_alt(&h.rt, false, 1u));
    assert(suf_audio_runtime_set_alt(&h.rt, true, 1u));
    assert(suf_audio_runtime_set_mic_muted(&h.rt, false));

    /* Accept both 48-frame (192 B) and 49-frame (196 B) OUT packets; reject 50-frame (200 B). */
    uint8_t pkt49[49u * 4u] = {0};
    uint8_t pkt50[50u * 4u] = {0};
    assert(suf_audio_runtime_usb_out(&h.rt, pkt49, 48u * 4u) == 48u * 4u);
    assert(suf_audio_runtime_usb_out(&h.rt, pkt49, 49u * 4u) == 49u * 4u);
    assert(suf_audio_runtime_usb_out(&h.rt, pkt50, sizeof(pkt50)) == 0u);

    /* Feed fast capture rate (+6250 ppm, ~48.3 frames/SOF) and verify 48 vs 49 frame IN packets. */
    h.rt.dma.completed_rx_frames = 0u;
    suf_audio_runtime_on_sof(&h.rt, 0u);
    h.rt.dma.completed_rx_frames = 128u * 48u + 38u; /* ~48.297 frames/SOF */
    suf_audio_runtime_on_sof(&h.rt, 128u);
    assert(h.rt.uac.capture_clock.valid);

    bool saw_48 = false;
    bool saw_49 = false;
    uint8_t in_pkt[SUF_PCM_USB_MAX_FRAMES * 2u];
    int16_t fill[48] = {0};
    assert(suf_uac_submit_capture(&h.rt.uac, suf_uac_capture_token(&h.rt.uac), fill, 48u) == 48u);
    for (uint32_t sof = 129u; sof < 145u; sof++) {
        assert(suf_uac_submit_capture(&h.rt.uac, suf_uac_capture_token(&h.rt.uac), fill, 48u) == 48u);
        size_t n = suf_audio_runtime_usb_in(&h.rt, sof, in_pkt, sizeof(in_pkt));
        if (n == 96u) saw_48 = true;
        if (n == 98u) saw_49 = true;
    }
    assert(saw_48 && saw_49);
}

/* Signal 13: Playback buffer overrun & capture overrun accounting. */
static void test_13_overrun_accounting(void) {
    harness_t h;
    harness_setup(&h, true);
    uint32_t now = 0u;
    plug_jack(&h, SUF_TS3A227E_BIT_DET | SUF_TS3A227E_BIT_MIC, &now);
    assert(suf_audio_runtime_set_alt(&h.rt, false, 1u));
    assert(suf_audio_runtime_set_alt(&h.rt, true, 1u));
    assert(suf_audio_runtime_set_mic_muted(&h.rt, false));

    uint8_t pkt[48u * 4u] = {0};
    for (size_t i = 0u; i < 5u; i++) {
        assert(suf_audio_runtime_usb_out(&h.rt, pkt, sizeof(pkt)) == sizeof(pkt));
    }
    assert(suf_audio_runtime_usb_out(&h.rt, pkt, sizeof(pkt)) == 0u);
    assert(h.rt.uac.pcm.stats.playback_dropped == 48u);
    assert(h.rt.playback_packets_accepted == 5u);

    /* Push 6 x 48 = 288 capture frames into 256-frame ring -> 32 dropped. */
    for (uint8_t b = 0u; b < 6u; b++) {
        suf_audio_runtime_on_dma_rx_done(&h.rt, (uint8_t)(b & 1u), 48u);
    }
    assert(h.rt.uac.pcm.stats.capture_dropped == 32u);
}

static uint32_t read_le24(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8u) | ((uint32_t)p[2] << 16u);
}

static void run_drift_window(uint32_t frames_per_128_sof, uint32_t *q16, uint32_t *uac1, uint32_t *uac2) {
    harness_t h;
    harness_setup(&h, true);
    assert(suf_audio_runtime_set_alt(&h.rt, false, 1u));

    /* Submit frames WITHOUT completing DMA: feedback must remain invalid. */
    uint8_t pkt[48u * 4u] = {0};
    assert(suf_audio_runtime_usb_out(&h.rt, pkt, sizeof(pkt)) == sizeof(pkt));
    suf_audio_runtime_pump_playback(&h.rt, 48u);
    suf_audio_runtime_on_sof(&h.rt, 0u);
    suf_audio_runtime_on_sof(&h.rt, 128u);
    assert(!h.rt.uac.playback_clock.valid);
    assert(h.rt.last_feedback_q16 == 0u);

    /* Now advance ONLY via completed DMA frame callbacks. */
    h.rt.dma.completed_tx_frames = 0u;
    suf_audio_runtime_on_sof(&h.rt, 256u);
    h.rt.dma.completed_tx_frames = frames_per_128_sof;
    suf_audio_runtime_on_sof(&h.rt, 384u);
    assert(h.rt.uac.playback_clock.valid);

    *q16 = h.rt.last_feedback_q16;
    *uac1 = read_le24(h.rt.last_feedback_uac1);
    *uac2 = suf_read_le32(h.rt.last_feedback_uac2);
}

/* Signal 14: USB packet loss recovery + +/-500 ppm feedback convergence + I2C fault isolation. */
static void test_14_recovery_drift_feedback_and_i2c_fault(void) {
    /* USB packet loss underrun recovery. */
    harness_t h;
    harness_setup(&h, true);
    uint32_t plugged_at = 0;
    plug_jack(&h, SUF_TS3A227E_BIT_DET | SUF_TS3A227E_BIT_TRS, &plugged_at);
    suf_audio_runtime_set_volume(&h.rt, 63u);
    assert(suf_audio_runtime_set_alt(&h.rt, false, 1u));
    suf_audio_runtime_pump_playback(&h.rt, 48u);
    assert(h.rt.underrun_events == 1u);
    suf_audio_runtime_on_dma_tx_done(&h.rt, 0u, 48u);

    suf_pcm_stereo_t rec[48];
    for (size_t i = 0u; i < 48u; i++) {
        rec[i].left = 4321;
        rec[i].right = -4321;
    }
    uint8_t pkt[48u * 4u];
    pack_stereo(pkt, rec, 48u);
    assert(suf_audio_runtime_usb_out(&h.rt, pkt, sizeof(pkt)) == sizeof(pkt));
    suf_audio_runtime_pump_playback(&h.rt, 48u);
    assert(h.rt.underrun_events == 1u);
    assert(h.dma_state.last_tx[0] == 4321 && h.dma_state.last_tx[1] == -4321);

    /* Disconnect revokes everything cleanly. */
    suf_audio_runtime_usb_disconnect(&h.rt);
    assert(!h.rt.uac.playback_alt && !h.rt.uac.capture_alt);
    assert(h.rt.last_feedback_q16 == 0u);
    assert(h.rt.mgr.state.mic_muted);

    /* +500 ppm (48024 Hz -> 6147 frames / 128 SOF) and -500 ppm (47976 Hz -> 6141 frames / 128 SOF). */
    uint32_t q16_p = 0u, uac1_p = 0u, uac2_p = 0u;
    uint32_t q16_m = 0u, uac1_m = 0u, uac2_m = 0u;
    run_drift_window(6147u, &q16_p, &uac1_p, &uac2_p);
    run_drift_window(6141u, &q16_m, &uac1_m, &uac2_m);

    assert(q16_p == 0x00300600u && uac2_p == 0x00300600u && uac1_p == 0x000C0180u);
    assert(q16_m == 0x002FFA00u && uac2_m == 0x002FFA00u && uac1_m == 0x000BFE80u);

    /* I2C fault isolation on init. */
    harness_t f;
    memset(&f, 0, sizeof(f));
    sim_i2c_init(&f.i2c_state);
    f.i2c_state.fail_wm_probe = true;
    f.i2c_bus.ctx = &f.i2c_state;
    f.i2c_bus.write = sim_i2c_write;
    f.i2c_bus.read = sim_i2c_read;
    f.dma_ops.ctx = &f.dma_state;
    f.dma_ops.start = sim_dma_start;
    f.dma_ops.stop = sim_dma_stop;
    f.dma_ops.clean_dcache = sim_dma_clean;
    f.dma_ops.invalidate_dcache = sim_dma_invalidate;
    f.dma_ops.submit_tx = sim_dma_submit_tx;
    f.dma_ops.submit_rx = sim_dma_submit_rx;

    assert(!suf_audio_runtime_init(&f.rt, &f.i2c_bus, &f.dma_ops, true, true, true));
    assert(f.rt.rt_state == SUF_AUDIO_STATE_FAULT);
    assert(f.rt.fault_count == 1u);
    assert(f.rt.mgr.state.mic_muted);
    assert(!f.rt.mgr.state.usb_uac_enabled);
    assert(!suf_audio_runtime_set_alt(&f.rt, false, 1u));
    assert(!suf_audio_runtime_set_mic_muted(&f.rt, false));
    assert(f.dma_state.start_calls == 0u);
}

/* Signal 15: Detached DMA buffers fail closed; attaching external buffers restores TX/RX. */
static bool reject_stop(void *ctx, bool tx, bool rx) {
    (void)ctx;
    (void)tx;
    (void)rx;
    return false;
}

static void test_15_external_dma_buffers_attach(void) {
    harness_t h;
    harness_setup(&h, true);

    suf_sai_edma_t dma;
    suf_sai_edma_init(&dma, &h.dma_ops, true);
    assert(dma.bufs == &dma.fallback_bufs);

    suf_sai_edma_attach_buffers(&dma, NULL);
    assert(dma.bufs == NULL);
    assert(!suf_sai_edma_start(&dma, true, true));
    assert(!dma.tx_running && !dma.rx_running);
    assert(h.dma_state.start_calls == 0u);

    suf_pcm_stereo_t tx_in[48];
    int16_t rx_out[48];
    uint32_t out_tok = 55u;
    for (size_t i = 0u; i < 48u; i++) {
        tx_in[i].left = (int16_t)(100 + (int)i);
        tx_in[i].right = (int16_t)(-200 - (int)i);
    }
    assert(!suf_sai_edma_submit_tx(&dma, tx_in, 48u));
    assert(!suf_sai_edma_submit_rx(&dma, 77u));
    assert(suf_sai_edma_on_rx_done(&dma, 0u, 77u, 48u, rx_out, &out_tok) == 0u);
    assert(out_tok == 0u);

    suf_sai_dma_buffers_t ext_bufs;
    memset(&ext_bufs, 0x5A, sizeof(ext_bufs));
    suf_sai_edma_attach_buffers(&dma, &ext_bufs);
    assert(dma.bufs == &ext_bufs);
    assert(ext_bufs.tx_buf[0][0] == 0 && ext_bufs.rx_buf[0][0] == 0);

    assert(suf_sai_edma_start(&dma, true, true));
    /* Ignored while TX or RX is running. */
    suf_sai_edma_attach_buffers(&dma, NULL);
    assert(dma.bufs == &ext_bufs);

    assert(suf_sai_edma_submit_tx(&dma, tx_in, 48u));
    assert(ext_bufs.tx_buf[0][0] == 100 && ext_bufs.tx_buf[0][1] == -200);
    assert(h.dma_state.last_tx[0] == 100 && h.dma_state.last_tx[1] == -200);
    suf_sai_edma_on_tx_done(&dma, 0u, 48u);
    assert(dma.completed_tx_frames == 48u);

    assert(suf_sai_edma_submit_rx(&dma, 77u));
    assert(h.dma_state.rx_slot_ptr[0] == ext_bufs.rx_buf[0]);
    for (size_t i = 0u; i < 48u; i++) {
        ext_bufs.rx_buf[0][i] = (int16_t)(500 + (int)i);
    }
    assert(suf_sai_edma_on_rx_done(&dma, 0u, 77u, 48u, rx_out, &out_tok) == 48u);
    assert(out_tok == 77u);
    assert(dma.completed_rx_frames == 48u);
    for (size_t i = 0u; i < 48u; i++) {
        assert(rx_out[i] == (int16_t)(500 + (int)i));
        assert(ext_bufs.rx_buf[0][i] == 0);
    }

    suf_sai_edma_stop(&dma, true, true);
    suf_sai_edma_attach_buffers(&dma, NULL);
    assert(dma.bufs == NULL);
    assert(!suf_sai_edma_start(&dma, true, true));

    h.dma_ops.stop = reject_stop;
    suf_sai_edma_attach_buffers(&dma, &ext_bufs);
    assert(suf_sai_edma_start(&dma, true, true));
    assert(suf_sai_edma_submit_rx(&dma, 55u));
    ext_bufs.rx_buf[0][0] = 123;
    suf_sai_edma_stop(&dma, true, true);
    assert(dma.fault && dma.bufs == NULL);
    suf_sai_edma_attach_buffers(&dma, &ext_bufs);
    assert(dma.bufs == NULL && ext_bufs.rx_buf[0][0] == 123);
    assert(!suf_sai_edma_start(&dma, true, true));
}

static void test_16_sequencer_and_capture_faults(void) {
    harness_t h;
    harness_setup(&h,true);
    assert(h.rt.mgr.codec.hp_muted && h.i2c_state.wm_regs[0x12]==0);
    uint32_t now=0;
    plug_jack(&h,12,&now);
    assert(suf_audio_runtime_set_alt(&h.rt,true,1));
    assert(suf_audio_runtime_set_mic_muted(&h.rt,false));
    assert(h.i2c_state.wm_regs[0x12]==15);
    h.i2c_state.fail_ts=true;
    assert(!suf_audio_runtime_poll(&h.rt,++now));
    assert(!h.rt.user_capture_consent && !h.rt.dma.rx_running);
    assert(h.i2c_state.wm_regs[0x12]==12 && !h.i2c_state.wm_regs[0x0c]);
    assert(!suf_audio_runtime_set_mic_muted(&h.rt,false));
    h.i2c_state.fail_ts=false;
    assert(!suf_audio_runtime_poll(&h.rt,++now));
    assert(!h.rt.user_capture_consent);
    assert(suf_audio_runtime_set_mic_muted(&h.rt,false));
    h.i2c_state.ts_reg_0b=0;
    assert(!suf_audio_runtime_poll(&h.rt,++now));
    assert(!h.rt.user_capture_consent && !h.rt.dma.rx_running);
    h.i2c_state.fail_wm_write=true;
    assert(!suf_audio_runtime_poll(&h.rt,now+100));
    assert(h.rt.rt_state==SUF_AUDIO_STATE_FAULT);
    sim_i2c_init(&h.i2c_state);
    h.i2c_state.busy=true;
    assert(!suf_audio_runtime_init(&h.rt,&h.i2c_bus,&h.dma_ops,true,true,true));
    assert(h.rt.rt_state==SUF_AUDIO_STATE_FAULT && !h.rt.mgr.codec.initialized);
    assert(h.i2c_state.wm_regs[0x6f]==0x200 && h.i2c_state.read_calls < 8200);
}

static void test_passive_keys(void) {
    harness_t h;
    uint32_t t = 0;
    harness_setup(&h, true);
    plug_jack(&h, 0x0c, &t);
    unsigned writes = h.i2c_state.write_calls;
    h.i2c_state.ts_events = 0x11;
    suf_audio_runtime_poll(&h.rt, ++t);
    assert(!h.rt.mgr.state.inline_buttons && h.i2c_state.ts_events);
    h.i2c_state.ts_mode = 4;
    suf_audio_runtime_poll(&h.rt, ++t);
    assert(h.rt.mgr.state.inline_buttons == 3 && !h.i2c_state.ts_events);
    h.i2c_state.ts_events = 0x22;
    suf_audio_runtime_poll(&h.rt, ++t);
    assert(!h.rt.mgr.state.inline_buttons);
    h.i2c_state.ts_events = 0x40;
    suf_audio_runtime_poll(&h.rt, ++t);
    assert(h.rt.mgr.state.inline_buttons == 4);
    t += 3001;
    suf_audio_runtime_poll(&h.rt, t);
    assert(!h.rt.mgr.state.inline_buttons);
    h.i2c_state.ts_events = 1;
    suf_audio_runtime_poll(&h.rt, ++t);
    h.i2c_state.fail_ts = true;
    suf_audio_runtime_poll(&h.rt, ++t);
    assert(!h.rt.mgr.state.inline_buttons && !h.rt.mgr.state.mic_active);
    assert(writes == h.i2c_state.write_calls);
}

int main(void) {
    test_passive_keys();
    test_01_unverified_safety_gate();
    test_02_deterministic_pattern_roundtrip();
    test_03_sine_1khz();
    test_04_dirac_impulse();
    test_05_ramp_waveform();
    test_06_underrun_silence_vs_unauth_zero_bytes();
    test_07_stereo_lr_separation();
    test_08_consent_gate_all_four_conditions();
    test_09_saturation_clamping();
    test_10_unplug_mid_capture_and_stale_rx();
    test_11_volume_and_mute_control();
    test_12_adaptive_48_49_packets();
    test_13_overrun_accounting();
    test_14_recovery_drift_feedback_and_i2c_fault();
    test_15_external_dma_buffers_attach();
    test_16_sequencer_and_capture_faults();

    printf("PASS: 17/17 audio integration tests | sizeof(suf_sai_edma_t)=%zu | sizeof(suf_sai_dma_buffers_t)=%zu | sizeof(suf_audio_runtime_t)=%zu\n",
           sizeof(suf_sai_edma_t), sizeof(suf_sai_dma_buffers_t), sizeof(suf_audio_runtime_t));
    return 0;
}
