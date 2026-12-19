/* SPDX-License-Identifier: MIT */
#include "usb_device.h"
#include "usb_descriptors.h"
#include "tud_xinput.h"
#include "tusb.h"

static suf_usb_ctx_t *g_usb = NULL;

static uint32_t poll_interval_ms(uint16_t hz) {
    if (hz <= 250u) return 4u;
    if (hz <= 500u) return 2u;
    return 1u;
}

void suf_usb_init(
    suf_usb_ctx_t *ctx,
    suf_settings_t *settings,
    suf_profile_runtime_t *profile_rt,
    suf_vendor_ctx_t *vendor,
    suf_haptics_ctx_t *haptics,
    suf_audio_manager_t *audio) {
    if (ctx == NULL || settings == NULL) {
        return;
    }
    suf_memset(ctx, 0u, sizeof(*ctx));
    ctx->settings = settings;
    ctx->profile_rt = profile_rt;
    ctx->vendor = vendor;
    ctx->haptics = haptics;
    ctx->audio = audio;
    g_usb = ctx;

    suf_jack_state_t jack = (audio != NULL) ? audio->state.jack : SUF_JACK_NONE;
    suf_usb_desc_configure((suf_profile_id_t)settings->active_profile,
                           settings->poll_rate_hz,
                           jack,
                           settings->usb_audio_enable != 0u);
    (void)tusb_init();
}

void suf_usb_request_reenum(suf_usb_ctx_t *ctx, uint32_t now_ms) {
    if (ctx == NULL || ctx->settings == NULL) {
        return;
    }
    suf_jack_state_t jack = (ctx->audio != NULL) ? ctx->audio->state.jack : SUF_JACK_NONE;
    suf_usb_desc_configure((suf_profile_id_t)ctx->settings->active_profile,
                           ctx->settings->poll_rate_hz,
                           jack,
                           ctx->settings->usb_audio_enable != 0u);
    (void)tud_disconnect();
    ctx->reenum_pending = true;
    ctx->reenum_until_ms = now_ms + 250u;
}

void suf_usb_task(suf_usb_ctx_t *ctx, uint32_t now_ms) {
    if (ctx == NULL) {
        return;
    }
    if (ctx->reenum_pending && (int32_t)(now_ms - ctx->reenum_until_ms) >= 0) {
        ctx->reenum_pending = false;
        (void)tud_connect();
    }
    tud_task();

    if (ctx->vendor_resp_pending && tud_hid_n_ready(1u)) {
        if (tud_hid_n_report(1u, 0u, ctx->last_vendor_resp, SUF_VENDOR_PACKET_SIZE)) {
            ctx->vendor_resp_pending = false;
        }
    }
}

void suf_usb_send_input(suf_usb_ctx_t *ctx, const suf_input_state_t *state, uint32_t now_ms) {
    if (ctx == NULL || ctx->settings == NULL || state == NULL) {
        return;
    }
    uint32_t iv = poll_interval_ms(ctx->settings->poll_rate_hz);
    if ((uint32_t)(now_ms - ctx->last_input_ms) < iv) {
        return;
    }

    suf_profile_id_t prof = (suf_profile_id_t)ctx->settings->active_profile;
    uint8_t report[64];
    size_t len = suf_profile_encode_input(prof, state, ctx->profile_rt, report, sizeof(report));
    if (len == 0u) {
        return;
    }

    if (suf_usb_desc_is_xinput()) {
        if (tud_xinput_ready() && tud_xinput_send_report(report, (uint16_t)len)) {
            ctx->last_input_ms = now_ms;
        }
    } else if (tud_hid_n_ready(0u)) {
        /* report_id=0 because profile encoders already place Report ID in report[0]. */
        if (tud_hid_n_report(0u, 0u, report, (uint16_t)len)) {
            ctx->last_input_ms = now_ms;
        } else {
            return;
        }
        if (prof == SUF_PROFILE_STADIA && (uint32_t)(now_ms - ctx->last_bat_report_ms) >= 5000u) {
            uint8_t bat_buf[2];
            uint8_t pct = (ctx->profile_rt != NULL) ? ctx->profile_rt->battery_pct : 100u;
            bool chg = (ctx->profile_rt != NULL) && ctx->profile_rt->charging;
            size_t blen = suf_stadia_encode_battery(pct, chg, bat_buf, sizeof(bat_buf));
            if (blen > 0u && tud_hid_n_ready(0u)) {
                (void)tud_hid_n_report(0u, 0u, bat_buf, (uint16_t)blen);
                ctx->last_bat_report_ms = now_ms;
            }
        }
    }
}

static void handle_output_packet(const uint8_t *buf, size_t len) {
    if (g_usb == NULL || g_usb->settings == NULL || len == 0u) {
        return;
    }
    suf_profile_id_t prof = (suf_profile_id_t)g_usb->settings->active_profile;
    suf_haptics_cmd_t hcmd;
    suf_memset(&hcmd, 0u, sizeof(hcmd));
    suf_led_cue_t lcue;
    suf_memset(&lcue, 0u, sizeof(lcue));

    if (prof == SUF_PROFILE_SWITCH_PRO && (buf[0] == 0x80u || buf[0] == 0x01u)) {
        uint8_t resp[64];
        size_t rlen = (buf[0] == 0x80u)
            ? suf_switch_pro_handle_usb_cmd(buf, len, g_usb->profile_rt, resp, sizeof(resp))
            : suf_switch_pro_handle_subcmd(buf, len, g_usb->profile_rt, &hcmd, &lcue, resp, sizeof(resp));
        if (rlen > 0u && tud_hid_n_ready(0u)) {
            (void)tud_hid_n_report(0u, 0u, resp, (uint16_t)rlen);
        }
        if (g_usb->haptics != NULL && (hcmd.left_heavy || hcmd.right_light)) {
            suf_haptics_set_cmd(g_usb->haptics, &hcmd, g_usb->last_input_ms);
        }
        if (lcue.valid) {
            g_usb->last_led_cue = lcue;
        }
        return;
    }

    if (suf_profile_decode_output(prof, buf, len, g_usb->profile_rt, &hcmd, &lcue)) {
        if (g_usb->haptics != NULL) {
            suf_haptics_set_cmd(g_usb->haptics, &hcmd, g_usb->last_input_ms);
        }
        if (lcue.valid) {
            g_usb->last_led_cue = lcue;
        }
    }
}

/* -------- TinyUSB Callbacks -------- */
void tud_xinput_rx_cb(const uint8_t *data, uint16_t len) {
    handle_output_packet(data, len);
}

uint16_t tud_hid_get_report_cb(
    uint8_t instance,
    uint8_t report_id,
    hid_report_type_t report_type,
    uint8_t *buffer,
    uint16_t reqlen) {
    if (g_usb == NULL || g_usb->settings == NULL) {
        return 0u;
    }
    if (instance == 1u) {
        if (g_usb->vendor != NULL) {
            uint8_t req[2] = { report_id, 0x00u };
            uint8_t resp[SUF_VENDOR_PACKET_SIZE];
            size_t rlen = suf_vendor_handle_packet(g_usb->vendor, req, sizeof(req), resp, sizeof(resp));
            size_t off = (report_id != 0u && rlen > 0u) ? 1u : 0u;
            size_t n = (rlen > off) ? (rlen - off) : 0u;
            if (n > reqlen) n = reqlen;
            memcpy(buffer, resp + off, n);
            return (uint16_t)n;
        }
        return 0u;
    }
    if (report_type == HID_REPORT_TYPE_FEATURE &&
        (suf_profile_id_t)g_usb->settings->active_profile == SUF_PROFILE_DS4) {
        uint8_t resp[64];
        size_t rlen = suf_ds4_get_feature_report(report_id, g_usb->profile_rt, resp, sizeof(resp));
        size_t off = (report_id != 0u && rlen > 0u) ? 1u : 0u;
        size_t n = (rlen > off) ? (rlen - off) : 0u;
        if (n > reqlen) n = reqlen;
        memcpy(buffer, resp + off, n);
        return (uint16_t)n;
    }
    return 0u;
}

void tud_hid_set_report_cb(
    uint8_t instance,
    uint8_t report_id,
    hid_report_type_t report_type,
    const uint8_t *buffer,
    uint16_t bufsize) {
    (void)report_type;
    if (g_usb == NULL || buffer == NULL) {
        return;
    }
    uint8_t pkt[64];
    const uint8_t *data = buffer;
    size_t len = bufsize;
    if (report_id != 0u && bufsize < sizeof(pkt)) {
        pkt[0] = report_id;
        memcpy(pkt + 1, buffer, bufsize);
        data = pkt;
        len = (size_t)bufsize + 1u;
    }
    if (instance == 1u) {
        if (g_usb->vendor != NULL) {
            size_t rlen = suf_vendor_handle_packet(g_usb->vendor, data, len,
                                                   g_usb->last_vendor_resp, sizeof(g_usb->last_vendor_resp));
            if (rlen > 0u) {
                g_usb->vendor_resp_pending = true;
            }
        }
        return;
    }
    handle_output_packet(data, len);
}

bool tud_vendor_control_xfer_cb(uint8_t rhport, uint8_t stage, const tusb_control_request_t *request) {
    if (stage != CONTROL_STAGE_SETUP) {
        return true;
    }
    if (request->bRequest == SUF_MS_OS_10_VENDOR_CODE && request->wIndex == 0x0004u) {
        uint16_t len = 0u;
        const uint8_t *desc = suf_usb_ms_os_10_compat_id(&len);
        return tud_control_xfer(rhport, request, (void *)(uintptr_t)desc, len);
    }
    if (request->bRequest == SUF_MS_OS_20_VENDOR_CODE && request->wIndex == 0x0007u) {
        uint16_t len = 0u;
        const uint8_t *desc = suf_usb_ms_os_20_desc_set(&len);
        return tud_control_xfer(rhport, request, (void *)(uintptr_t)desc, len);
    }
    return false;
}

/* -------- TinyUSB Audio Class Callbacks -------- */
bool tud_audio_set_req_entity_cb(uint8_t rhport, const tusb_control_request_t *p_request, uint8_t *pBuff) {
    (void)rhport;
    if (g_usb == NULL || g_usb->audio == NULL || pBuff == NULL) {
        return false;
    }
    uint8_t entity_id = TU_U16_HIGH(p_request->wIndex);
    uint8_t ctrl_sel = TU_U16_HIGH(p_request->wValue);
    if (p_request->bRequest == AUDIO_CS_REQ_CUR) {
        if (entity_id == 0x12u && ctrl_sel == AUDIO_FU_CTRL_MUTE) {
            suf_audio_set_mic_muted(g_usb->audio, pBuff[0] != 0u);
            return true;
        }
        if (entity_id == 0x02u && ctrl_sel == AUDIO_FU_CTRL_MUTE) {
            (void)suf_wm8904_set_hp_mute(&g_usb->audio->codec, pBuff[0] != 0u);
            return true;
        }
        if (entity_id == 0x02u && ctrl_sel == AUDIO_FU_CTRL_VOLUME && p_request->wLength >= 2u) {
            int16_t vol_db = (int16_t)suf_read_le16(pBuff);
            /* Map -63..0 dB (1/256 dB units) linearly onto WM8904 0..63 scale. */
            int32_t mapped = 63 + (vol_db / 256);
            if (mapped < 0) mapped = 0;
            if (mapped > 63) mapped = 63;
            suf_audio_set_volume(g_usb->audio, (uint8_t)mapped);
            return true;
        }
    }
    return false;
}

bool tud_audio_get_req_entity_cb(uint8_t rhport, const tusb_control_request_t *p_request) {
    if (g_usb == NULL || g_usb->audio == NULL) {
        return false;
    }
    uint8_t entity_id = TU_U16_HIGH(p_request->wIndex);
    uint8_t ctrl_sel = TU_U16_HIGH(p_request->wValue);
    if (entity_id == 0x04u && ctrl_sel == AUDIO_CS_CTRL_SAM_FREQ) {
        if (p_request->bRequest == AUDIO_CS_REQ_CUR) {
            uint32_t freq = 48000u;
            return tud_control_xfer(rhport, p_request, &freq, sizeof(freq));
        }
        if (p_request->bRequest == AUDIO_CS_REQ_RANGE) {
            struct { uint16_t wNum; uint32_t min, max, res; } TU_ATTR_PACKED rng = { 1u, 48000u, 48000u, 0u };
            return tud_control_xfer(rhport, p_request, &rng, sizeof(rng));
        }
    }
    if (entity_id == 0x12u && ctrl_sel == AUDIO_FU_CTRL_MUTE && p_request->bRequest == AUDIO_CS_REQ_CUR) {
        uint8_t mute = g_usb->audio->state.mic_muted ? 1u : 0u;
        return tud_control_xfer(rhport, p_request, &mute, 1u);
    }
    if (entity_id == 0x02u && ctrl_sel == AUDIO_FU_CTRL_MUTE && p_request->bRequest == AUDIO_CS_REQ_CUR) {
        uint8_t mute = g_usb->audio->codec.hp_muted ? 1u : 0u;
        return tud_control_xfer(rhport, p_request, &mute, 1u);
    }
    if (entity_id == 0x02u && ctrl_sel == AUDIO_FU_CTRL_VOLUME) {
        if (p_request->bRequest == AUDIO_CS_REQ_CUR) {
            int16_t cur = (int16_t)(((int32_t)g_usb->audio->state.volume - 63) * 256);
            return tud_control_xfer(rhport, p_request, &cur, sizeof(cur));
        }
        if (p_request->bRequest == AUDIO_CS_REQ_RANGE) {
            struct { uint16_t wNum; int16_t min, max, res; } TU_ATTR_PACKED rng = { 1u, -16128, 0, 256 };
            return tud_control_xfer(rhport, p_request, &rng, sizeof(rng));
        }
    }
    return false;
}

bool tud_audio_rx_done_pre_read_cb(uint8_t rhport, uint16_t n_bytes_received, uint8_t func_id, uint8_t ep_out, uint8_t cur_alt_setting) {
    (void)rhport; (void)n_bytes_received; (void)func_id; (void)ep_out; (void)cur_alt_setting;
    return true;
}

bool tud_audio_tx_done_pre_load_cb(uint8_t rhport, uint8_t func_id, uint8_t ep_in, uint8_t cur_alt_setting) {
    (void)rhport; (void)func_id; (void)ep_in; (void)cur_alt_setting;
    /* shortcut: transmit silence until SAI1 DMA RX ring buffer feeds live 4-pole mic PCM. */
    static const uint8_t silence[96] = { 0 };
    (void)tud_audio_write(silence, sizeof(silence));
    return true;
}
