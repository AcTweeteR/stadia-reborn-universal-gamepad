/* SPDX-License-Identifier: MIT */
#include "usb_audio.h"
#include "usb_descriptors.h"

#if CFG_TUD_AUDIO

_Static_assert(SUF_USB_AUDIO_FUNC_DESC_LEN == CFG_TUD_AUDIO_FUNC_1_DESC_LEN,
               "SUF_USB_AUDIO_FUNC_DESC_LEN must match CFG_TUD_AUDIO_FUNC_1_DESC_LEN");

#define SUF_AUDIO_CS_AC_ENTITIES_LEN \
    (TUD_AUDIO_DESC_CLK_SRC_LEN + \
     TUD_AUDIO_DESC_INPUT_TERM_LEN + \
     TUD_AUDIO_DESC_FEATURE_UNIT_TWO_CHANNEL_LEN + \
     TUD_AUDIO_DESC_OUTPUT_TERM_LEN + \
     TUD_AUDIO_DESC_INPUT_TERM_LEN + \
     TUD_AUDIO_DESC_FEATURE_UNIT_ONE_CHANNEL_LEN + \
     TUD_AUDIO_DESC_OUTPUT_TERM_LEN)

static const uint8_t k_uac2_desc[] = {
    /* IAD covering AC (2), AS OUT (3), AS IN (4). */
    TUD_AUDIO_DESC_IAD(SUF_ITF_AUDIO_CTRL, 3u, 0x00u),
    /* Standard AC Interface (bInterfaceProtocol == 0x20 per TinyUSB audio_device.c). */
    TUD_AUDIO_DESC_STD_AC(SUF_ITF_AUDIO_CTRL, 0x00u, 0x00u),
    /* Class-Specific AC Header. */
    TUD_AUDIO_DESC_CS_AC(0x0200u, AUDIO_FUNC_HEADSET, SUF_AUDIO_CS_AC_ENTITIES_LEN, 0x00u),
    /* Fixed 48 kHz internal clock source (read-only). */
    TUD_AUDIO_DESC_CLK_SRC(SUF_AUDIO_CLK_ID,
                           AUDIO_CLOCK_SOURCE_ATT_INT_FIX_CLK,
                           (AUDIO_CTRL_R << AUDIO_CLOCK_SOURCE_CTRL_CLK_FRQ_POS),
                           0x00u, 0x00u),
    /* Speaker playback path: USB OUT -> FU (mute + master vol) -> Headphones. */
    TUD_AUDIO_DESC_INPUT_TERM(SUF_AUDIO_SPK_IT_ID, AUDIO_TERM_TYPE_USB_STREAMING,
                              SUF_AUDIO_SPK_OT_ID, SUF_AUDIO_CLK_ID,
                              2u, AUDIO_CHANNEL_CONFIG_FRONT_LEFT | AUDIO_CHANNEL_CONFIG_FRONT_RIGHT,
                              0x00u, 0x0000u, 0x00u),
    TUD_AUDIO_DESC_FEATURE_UNIT_TWO_CHANNEL(
        SUF_AUDIO_SPK_FU_ID, SUF_AUDIO_SPK_IT_ID,
        (AUDIO_CTRL_RW << AUDIO_FEATURE_UNIT_CTRL_MUTE_POS) |
        (AUDIO_CTRL_RW << AUDIO_FEATURE_UNIT_CTRL_VOLUME_POS),
        AUDIO_CTRL_NONE, AUDIO_CTRL_NONE, 0x00u),
    TUD_AUDIO_DESC_OUTPUT_TERM(SUF_AUDIO_SPK_OT_ID, AUDIO_TERM_TYPE_OUT_HEADPHONES,
                               SUF_AUDIO_SPK_IT_ID, SUF_AUDIO_SPK_FU_ID,
                               SUF_AUDIO_CLK_ID, 0x0000u, 0x00u),
    /* Mic capture path: Generic Mic -> FU (master mute) -> USB IN. */
    TUD_AUDIO_DESC_INPUT_TERM(SUF_AUDIO_MIC_IT_ID, AUDIO_TERM_TYPE_IN_GENERIC_MIC,
                              SUF_AUDIO_MIC_OT_ID, SUF_AUDIO_CLK_ID,
                              1u, AUDIO_CHANNEL_CONFIG_NON_PREDEFINED,
                              0x00u, 0x0000u, 0x00u),
    TUD_AUDIO_DESC_FEATURE_UNIT_ONE_CHANNEL(
        SUF_AUDIO_MIC_FU_ID, SUF_AUDIO_MIC_IT_ID,
        (AUDIO_CTRL_RW << AUDIO_FEATURE_UNIT_CTRL_MUTE_POS),
        AUDIO_CTRL_NONE, 0x00u),
    TUD_AUDIO_DESC_OUTPUT_TERM(SUF_AUDIO_MIC_OT_ID, AUDIO_TERM_TYPE_USB_STREAMING,
                               SUF_AUDIO_MIC_IT_ID, SUF_AUDIO_MIC_FU_ID,
                               SUF_AUDIO_CLK_ID, 0x0000u, 0x00u),
    /* AS OUT (Speaker, stereo S16LE 48 kHz + explicit Q16.16 feedback). */
    TUD_AUDIO_DESC_STD_AS_INT(SUF_ITF_AUDIO_SPK, 0u, 0u, 0x00u),
    TUD_AUDIO_DESC_STD_AS_INT(SUF_ITF_AUDIO_SPK, 1u, 2u, 0x00u),
    TUD_AUDIO_DESC_CS_AS_INT(SUF_AUDIO_SPK_IT_ID, AUDIO_CTRL_NONE, AUDIO_FORMAT_TYPE_I,
                             AUDIO_DATA_FORMAT_TYPE_I_PCM, 2u,
                             AUDIO_CHANNEL_CONFIG_FRONT_LEFT | AUDIO_CHANNEL_CONFIG_FRONT_RIGHT,
                             0x00u),
    TUD_AUDIO_DESC_TYPE_I_FORMAT(2u, 16u),
    TUD_AUDIO_DESC_STD_AS_ISO_EP(SUF_USB_EP_AUDIO_OUT,
                                 (uint8_t)(TUSB_XFER_ISOCHRONOUS | TUSB_ISO_EP_ATT_ASYNCHRONOUS | TUSB_ISO_EP_ATT_DATA),
                                 CFG_TUD_AUDIO_FUNC_1_EP_OUT_SZ_MAX, 1u),
    TUD_AUDIO_DESC_CS_AS_ISO_EP(AUDIO_CS_AS_ISO_DATA_EP_ATT_NON_MAX_PACKETS_OK,
                                AUDIO_CTRL_NONE,
                                AUDIO_CS_AS_ISO_DATA_EP_LOCK_DELAY_UNIT_UNDEFINED, 0x0000u),
    TUD_AUDIO_DESC_STD_AS_ISO_FB_EP(SUF_USB_EP_AUDIO_FB, 4u, 1u),
    /* AS IN (Mic, mono S16LE 48 kHz on high EP 0x87 per ERR050101). */
    TUD_AUDIO_DESC_STD_AS_INT(SUF_ITF_AUDIO_MIC, 0u, 0u, 0x00u),
    TUD_AUDIO_DESC_STD_AS_INT(SUF_ITF_AUDIO_MIC, 1u, 1u, 0x00u),
    TUD_AUDIO_DESC_CS_AS_INT(SUF_AUDIO_MIC_OT_ID, AUDIO_CTRL_NONE, AUDIO_FORMAT_TYPE_I,
                             AUDIO_DATA_FORMAT_TYPE_I_PCM, 1u,
                             AUDIO_CHANNEL_CONFIG_NON_PREDEFINED, 0x00u),
    TUD_AUDIO_DESC_TYPE_I_FORMAT(2u, 16u),
    TUD_AUDIO_DESC_STD_AS_ISO_EP(SUF_USB_EP_AUDIO_IN,
                                 (uint8_t)(TUSB_XFER_ISOCHRONOUS | TUSB_ISO_EP_ATT_ASYNCHRONOUS | TUSB_ISO_EP_ATT_DATA),
                                 CFG_TUD_AUDIO_FUNC_1_EP_IN_SZ_MAX, 1u),
    TUD_AUDIO_DESC_CS_AS_ISO_EP(AUDIO_CS_AS_ISO_DATA_EP_ATT_NON_MAX_PACKETS_OK,
                                AUDIO_CTRL_NONE,
                                AUDIO_CS_AS_ISO_DATA_EP_LOCK_DELAY_UNIT_UNDEFINED, 0x0000u),
};

_Static_assert(sizeof(k_uac2_desc) == SUF_USB_AUDIO_FUNC_DESC_LEN,
               "k_uac2_desc size mismatch");

static suf_audio_runtime_t *g_audio_rt = NULL;
static uint8_t g_spk_alt = 0u;
static uint8_t g_mic_alt = 0u;
static bool g_spk_muted = false;
static uint8_t g_spk_vol = 48u;
static uint16_t g_sof_last_raw = 0u;
static uint32_t g_sof_ext = 0u;
static bool g_sof_init = false;

static int16_t vol_to_db256(uint8_t vol_0_63) {
    if (vol_0_63 > 63u) {
        vol_0_63 = 63u;
    }
    return (int16_t)(((int32_t)vol_0_63 - 63) * 256);
}

static uint8_t db256_to_vol(int16_t db256) {
    if (db256 <= -16128) {
        return 0u;
    }
    if (db256 >= 0) {
        return 63u;
    }
    int32_t v = ((int32_t)db256 / 256) + 63;
    if (v < 0) return 0u;
    if (v > 63) return 63u;
    return (uint8_t)v;
}

static void sync_sof_cb(void) {
    if (tud_inited()) {
        tud_sof_cb_enable(g_spk_alt != 0u || g_mic_alt != 0u);
    }
}

void suf_usb_audio_init(suf_audio_runtime_t *audio_rt) {
    g_audio_rt = audio_rt;
    g_spk_alt = 0u;
    g_mic_alt = 0u;
    g_spk_muted = false;
    g_spk_vol = (audio_rt != NULL) ? audio_rt->mgr.state.volume : 48u;
    if (g_spk_vol > 63u) {
        g_spk_vol = 63u;
    }
    g_sof_last_raw = 0u;
    g_sof_ext = 0u;
    g_sof_init = false;
}

void suf_usb_audio_disconnect(void) {
    g_spk_alt = 0u;
    g_mic_alt = 0u;
    g_sof_last_raw = 0u;
    g_sof_ext = 0u;
    g_sof_init = false;
    sync_sof_cb();
    if (g_audio_rt != NULL) {
        suf_audio_runtime_usb_disconnect(g_audio_rt);
    }
}

void suf_usb_audio_sof_cb(uint32_t frame_count) {
    uint32_t raw = frame_count & 0x7FFu;
    if (!g_sof_init) {
        g_sof_ext = raw;
        g_sof_last_raw = (uint16_t)raw;
        g_sof_init = true;
    } else {
        uint32_t delta = (raw - g_sof_last_raw) & 0x7FFu;
        if (delta == 0u) return; /* No second transfer for a duplicate SOF. */
        g_sof_ext += delta;
        g_sof_last_raw = (uint16_t)raw;
    }
    if (g_audio_rt == NULL) {
        return;
    }
    suf_audio_runtime_on_sof(g_audio_rt, g_sof_ext);
    /* Full speed: one 48-frame block per 1 ms, in TinyUSB task context. */
    if (g_spk_alt == 1u) {
        suf_audio_runtime_pump_playback(g_audio_rt, SUF_SAI_BLOCK_FRAMES);
    }
    if (g_spk_alt != 0u && g_audio_rt->uac.playback_alt &&
        g_audio_rt->uac.playback_clock.valid && g_audio_rt->last_feedback_q16 != 0u) {
        (void)tud_audio_n_fb_set(0u, g_audio_rt->last_feedback_q16);
    }
}

size_t suf_usb_audio_append_uac2_desc(uint8_t *dst, size_t off, size_t cap) {
    if (dst == NULL || off > cap || (cap - off) < sizeof(k_uac2_desc)) {
        return off;
    }
    suf_memcpy(dst + off, k_uac2_desc, sizeof(k_uac2_desc));
    return off + sizeof(k_uac2_desc);
}

/* -------- TinyUSB 0.17.0 Audio Device Callbacks -------- */
bool tud_audio_set_itf_cb(uint8_t rhport, tusb_control_request_t const *p_request) {
    (void)rhport;
    uint8_t itf = TU_U16_LOW(p_request->wIndex);
    uint8_t alt = TU_U16_LOW(p_request->wValue);
    if (alt > 1u) {
        return false;
    }
    if (itf == SUF_ITF_AUDIO_SPK) {
        if (alt == 1u && (g_audio_rt == NULL || !suf_audio_runtime_set_alt(g_audio_rt, false, 1u))) {
            return false;
        }
        if (alt == 0u && g_audio_rt != NULL) {
            (void)suf_audio_runtime_set_alt(g_audio_rt, false, 0u);
        }
        g_spk_alt = alt;
        sync_sof_cb();
        return true;
    }
    if (itf == SUF_ITF_AUDIO_MIC) {
        if (alt == 1u && (g_audio_rt == NULL || !suf_audio_runtime_set_alt(g_audio_rt, true, 1u))) {
            return false;
        }
        if (alt == 0u && g_audio_rt != NULL) {
            (void)suf_audio_runtime_set_alt(g_audio_rt, true, 0u);
        }
        g_mic_alt = alt;
        sync_sof_cb();
        return true;
    }
    return false;
}

bool tud_audio_set_itf_close_EP_cb(uint8_t rhport, tusb_control_request_t const *p_request) {
    (void)rhport;
    uint8_t itf = TU_U16_LOW(p_request->wIndex);
    if (itf == SUF_ITF_AUDIO_SPK) {
        g_spk_alt = 0u;
        if (g_audio_rt != NULL) {
            (void)suf_audio_runtime_set_alt(g_audio_rt, false, 0u);
        }
    } else if (itf == SUF_ITF_AUDIO_MIC) {
        g_mic_alt = 0u;
        if (g_audio_rt != NULL) {
            (void)suf_audio_runtime_set_alt(g_audio_rt, true, 0u);
        }
    }
    sync_sof_cb();
    return true;
}

bool tud_audio_rx_done_pre_read_cb(uint8_t rhport, uint16_t n_bytes_received,
                                   uint8_t func_id, uint8_t ep_out, uint8_t cur_alt_setting) {
    (void)rhport;
    (void)n_bytes_received;
    (void)func_id;
    (void)ep_out;
    (void)cur_alt_setting;
    return true;
}

bool tud_audio_rx_done_post_read_cb(uint8_t rhport, uint16_t n_bytes_received,
                                    uint8_t func_id, uint8_t ep_out, uint8_t cur_alt_setting) {
    (void)rhport;
    (void)ep_out;
    (void)cur_alt_setting;
    /* OPT_MCU_MIMXRT1XXX sets USE_LINEAR_BUFFER_RX=1, so data lands in ep_out_ff after pre_read. */
    uint8_t pkt[CFG_TUD_AUDIO_FUNC_1_EP_OUT_SZ_MAX];
    uint16_t avail = tud_audio_n_available(func_id);
    while (avail > 0u) {
        uint16_t want = (avail > sizeof(pkt)) ? (uint16_t)sizeof(pkt) : avail;
        if (n_bytes_received > 0u && n_bytes_received < want) {
            want = n_bytes_received;
        }
        want = (uint16_t)(want & (uint16_t)~3u);
        if (want == 0u) {
            (void)tud_audio_n_clear_ep_out_ff(func_id);
            break;
        }
        uint16_t got = tud_audio_n_read(func_id, pkt, want);
        if (got == 0u) {
            break;
        }
        if (g_audio_rt != NULL) {
            (void)suf_audio_runtime_usb_out(g_audio_rt, pkt, got);
        }
        avail = tud_audio_n_available(func_id);
        n_bytes_received = 0u;
    }
    return true;
}

bool tud_audio_tx_done_pre_load_cb(uint8_t rhport, uint8_t func_id,
                                   uint8_t ep_in, uint8_t cur_alt_setting) {
    (void)rhport;
    (void)ep_in;
    if (g_audio_rt == NULL || cur_alt_setting == 0u) {
        (void)tud_audio_n_clear_ep_in_ff(func_id);
        return true;
    }
    uint8_t pkt[CFG_TUD_AUDIO_FUNC_1_EP_IN_SZ_MAX];
    size_t n = suf_audio_runtime_usb_in(g_audio_rt, g_sof_ext, pkt, sizeof(pkt));
    if (n == 0u) {
        (void)tud_audio_n_clear_ep_in_ff(func_id);
        return true;
    }
    (void)tud_audio_n_write(func_id, pkt, (uint16_t)n);
    suf_memset(pkt, 0u, n);
    return true;
}

void tud_audio_feedback_params_cb(uint8_t func_id, uint8_t alt_itf,
                                  audio_feedback_params_t *feedback_param) {
    (void)func_id;
    (void)alt_itf;
    feedback_param->method = AUDIO_FEEDBACK_METHOD_DISABLED;
    feedback_param->sample_freq = SUF_PCM_RATE_HZ;
}

bool tud_audio_feedback_format_correction_cb(uint8_t func_id) {
    (void)func_id;
    return false;
}

bool tud_audio_set_req_entity_cb(uint8_t rhport, tusb_control_request_t const *p_request,
                                 uint8_t *pBuff) {
    (void)rhport;
    uint8_t entity_id = TU_U16_HIGH(p_request->wIndex);
    uint8_t ctrl_sel = TU_U16_HIGH(p_request->wValue);
    uint8_t channel_num = TU_U16_LOW(p_request->wValue);
    if (p_request->bRequest != AUDIO_CS_REQ_CUR || channel_num != 0u) {
        return false;
    }

    if (entity_id == SUF_AUDIO_SPK_FU_ID) {
        if (ctrl_sel == AUDIO_FU_CTRL_MUTE && p_request->wLength == 1u) {
            g_spk_muted = (pBuff[0] != 0u);
            if (g_audio_rt != NULL) {
                suf_audio_runtime_set_volume(g_audio_rt, g_spk_muted ? 0u : g_spk_vol);
            }
            return true;
        }
        if (ctrl_sel == AUDIO_FU_CTRL_VOLUME && p_request->wLength == 2u) {
            uint16_t raw = suf_read_le16(pBuff);
            int16_t db256 = (raw <= INT16_MAX) ? (int16_t)raw : (int16_t)((int32_t)raw - 65536);
            g_spk_vol = db256_to_vol(db256);
            if (g_audio_rt != NULL && !g_spk_muted) {
                suf_audio_runtime_set_volume(g_audio_rt, g_spk_vol);
            }
            return true;
        }
        return false;
    }

    if (entity_id == SUF_AUDIO_MIC_FU_ID &&
        ctrl_sel == AUDIO_FU_CTRL_MUTE && p_request->wLength == 1u) {
        if (pBuff[0] != 0u) {
            if (g_audio_rt != NULL) {
                (void)suf_audio_runtime_set_mic_muted(g_audio_rt, true);
            }
        }
        /* Host unmute never grants local capture consent; GET CUR keeps reporting hardware state. */
        return true;
    }

    return false;
}

bool tud_audio_get_req_entity_cb(uint8_t rhport, tusb_control_request_t const *p_request) {
    uint8_t entity_id = TU_U16_HIGH(p_request->wIndex);
    uint8_t ctrl_sel = TU_U16_HIGH(p_request->wValue);
    uint8_t channel_num = TU_U16_LOW(p_request->wValue);

    if (entity_id == SUF_AUDIO_CLK_ID) {
        if (ctrl_sel == AUDIO_CS_CTRL_SAM_FREQ) {
            if (p_request->bRequest == AUDIO_CS_REQ_CUR) {
                audio_control_cur_4_t freq = { .bCur = (int32_t)SUF_PCM_RATE_HZ };
                return tud_audio_buffer_and_schedule_control_xfer(rhport, p_request, &freq, sizeof(freq));
            }
            if (p_request->bRequest == AUDIO_CS_REQ_RANGE) {
                audio_control_range_4_n_t(1) range = {
                    .wNumSubRanges = 1u,
                    .subrange = { { (int32_t)SUF_PCM_RATE_HZ, (int32_t)SUF_PCM_RATE_HZ, 0u } }
                };
                return tud_audio_buffer_and_schedule_control_xfer(rhport, p_request, &range, sizeof(range));
            }
        } else if (ctrl_sel == AUDIO_CS_CTRL_CLK_VALID && p_request->bRequest == AUDIO_CS_REQ_CUR) {
            audio_control_cur_1_t valid = { .bCur = 1 };
            return tud_audio_buffer_and_schedule_control_xfer(rhport, p_request, &valid, sizeof(valid));
        }
        return false;
    }

    if (channel_num != 0u) {
        return false;
    }

    if (entity_id == SUF_AUDIO_SPK_FU_ID) {
        if (ctrl_sel == AUDIO_FU_CTRL_MUTE && p_request->bRequest == AUDIO_CS_REQ_CUR) {
            audio_control_cur_1_t mute = { .bCur = g_spk_muted ? 1 : 0 };
            return tud_audio_buffer_and_schedule_control_xfer(rhport, p_request, &mute, sizeof(mute));
        }
        if (ctrl_sel == AUDIO_FU_CTRL_VOLUME) {
            if (p_request->bRequest == AUDIO_CS_REQ_CUR) {
                uint8_t v = (g_audio_rt != NULL && !g_spk_muted) ? g_audio_rt->mgr.state.volume : g_spk_vol;
                audio_control_cur_2_t vol = { .bCur = vol_to_db256(v) };
                return tud_audio_buffer_and_schedule_control_xfer(rhport, p_request, &vol, sizeof(vol));
            }
            if (p_request->bRequest == AUDIO_CS_REQ_RANGE) {
                audio_control_range_2_n_t(1) range = {
                    .wNumSubRanges = 1u,
                    .subrange = { { -16128, 0, 256u } }
                };
                return tud_audio_buffer_and_schedule_control_xfer(rhport, p_request, &range, sizeof(range));
            }
        }
        return false;
    }

    if (entity_id == SUF_AUDIO_MIC_FU_ID &&
        ctrl_sel == AUDIO_FU_CTRL_MUTE && p_request->bRequest == AUDIO_CS_REQ_CUR) {
        bool muted = (g_audio_rt == NULL) || g_audio_rt->mgr.state.mic_muted;
        audio_control_cur_1_t mute = { .bCur = muted ? 1 : 0 };
        return tud_audio_buffer_and_schedule_control_xfer(rhport, p_request, &mute, sizeof(mute));
    }

    return false;
}

#else /* !CFG_TUD_AUDIO */

void suf_usb_audio_init(suf_audio_runtime_t *audio_rt) {
    (void)audio_rt;
}

void suf_usb_audio_disconnect(void) {
}

void suf_usb_audio_sof_cb(uint32_t frame_count) {
    (void)frame_count;
}

size_t suf_usb_audio_append_uac2_desc(uint8_t *dst, size_t off, size_t cap) {
    (void)dst;
    (void)cap;
    return off;
}

#endif /* CFG_TUD_AUDIO */
