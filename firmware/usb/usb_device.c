/* SPDX-License-Identifier: MIT */
#include "usb_device.h"
#include "usb_descriptors.h"
#include "usb_audio.h"
#include "tud_xinput.h"
#include "tusb.h"

static suf_usb_ctx_t *g_usb = NULL;

static suf_jack_state_t current_jack(const suf_usb_ctx_t *ctx) {
    if (ctx->audio_rt != NULL) {
        return ctx->audio_rt->mgr.state.jack;
    }
    return (ctx->audio != NULL) ? ctx->audio->state.jack : SUF_JACK_NONE;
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
    suf_usb_audio_init(NULL);

    suf_jack_state_t jack = current_jack(ctx);
    suf_usb_desc_configure((suf_profile_id_t)settings->active_profile,
                           settings->poll_rate_hz,
                           jack,
                           settings->usb_audio_enable != 0u);
    (void)tusb_init();
}

void suf_usb_attach_audio_runtime(suf_usb_ctx_t *ctx, suf_audio_runtime_t *audio_rt) {
    if (ctx == NULL) {
        return;
    }
    ctx->audio_rt = audio_rt;
    suf_usb_audio_init(audio_rt);
}

void suf_usb_request_reenum(suf_usb_ctx_t *ctx, uint32_t now_ms) {
    if (ctx == NULL || ctx->settings == NULL) {
        return;
    }
    suf_haptics_init(ctx->haptics);
#if CFG_TUD_AUDIO
    suf_usb_audio_disconnect();
#endif
    (void)tud_disconnect();
    ctx->vendor_resp_pending = false;
    ctx->switch_pending = false;
    ctx->change_pending = false;
    suf_jack_state_t jack = current_jack(ctx);
    suf_usb_desc_configure((suf_profile_id_t)ctx->settings->active_profile,
                           ctx->settings->poll_rate_hz,
                           jack,
                           ctx->settings->usb_audio_enable != 0u);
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
    ctx->now_ms = now_ms;
    tud_task();
    if (!tud_ready()) {
        suf_haptics_init(ctx->haptics);
        if (!tud_mounted()) {
            ctx->switch_pending = false;
            ctx->vendor_resp_pending = false;
            /* Keep an already applied profile/rate coupled to its descriptors. */
            if (ctx->change_pending) suf_usb_request_reenum(ctx, now_ms);
            if (ctx->profile_rt) ctx->profile_rt->rumble_enabled = false;
        }
    }

    if (ctx->reenum_pending) return;
    if (ctx->switch_pending && tud_hid_n_ready(0u) &&
        tud_hid_n_report(0u, 0u, ctx->switch_resp, sizeof(ctx->switch_resp))) {
        ctx->switch_pending = false;
    }
    uint8_t vendor = suf_usb_vendor_instance();
    if (ctx->change_pending && !ctx->vendor_resp_pending && tud_hid_n_ready(vendor)) {
        suf_usb_request_reenum(ctx, now_ms);
        return;
    }
    if (ctx->vendor_resp_pending && tud_hid_n_ready(vendor)) {
        if (tud_hid_n_report(vendor, 0u, ctx->last_vendor_resp, SUF_VENDOR_PACKET_SIZE)) {
            ctx->vendor_resp_pending = false;
        }
    }
}

void suf_usb_send_input(suf_usb_ctx_t *ctx, const suf_input_state_t *state, uint32_t now_ms) {
    if (ctx == NULL || ctx->settings == NULL || state == NULL) {
        return;
    }
    if (ctx->reenum_pending || ctx->change_pending || ctx->switch_pending) return;
    uint32_t iv = suf_usb_interval_ms(ctx->settings->poll_rate_hz);
    if ((uint32_t)(now_ms - ctx->last_input_ms) < iv) {
        return;
    }

    suf_profile_id_t prof = (suf_profile_id_t)ctx->settings->active_profile;
    /* Schedule on a separate IN transaction. The gamepad transfer claims the endpoint. */
    if (prof == SUF_PROFILE_STADIA && ctx->profile_rt != NULL &&
        (uint32_t)(now_ms - ctx->last_bat_report_ms) >= 5000u && tud_hid_n_ready(0u)) {
        uint8_t bat[2];
        size_t n = suf_stadia_encode_battery(ctx->profile_rt->battery_pct, ctx->profile_rt->charging, bat, sizeof(bat));
        if (n && tud_hid_n_report(0u, 0u, bat, (uint16_t)n)) {
            ctx->last_bat_report_ms = now_ms;
            ctx->last_input_ms = now_ms;
            return;
        }
    }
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

    }
}

static void handle_output_packet(const uint8_t *buf, size_t len) {
    if (g_usb == NULL || g_usb->settings == NULL || g_usb->change_pending || g_usb->reenum_pending || len == 0u) {
        return;
    }
    suf_profile_id_t prof = (suf_profile_id_t)g_usb->settings->active_profile;
    suf_haptics_cmd_t hcmd;
    suf_memset(&hcmd, 0u, sizeof(hcmd));
    suf_led_cue_t lcue;
    suf_memset(&lcue, 0u, sizeof(lcue));

    if (prof == SUF_PROFILE_SWITCH_PRO && (buf[0] == 0x80u || buf[0] == 0x01u)) {
        if (g_usb->switch_pending) return;
        uint8_t resp[64];
        size_t rlen = (buf[0] == 0x80u)
            ? suf_switch_pro_handle_usb_cmd(buf, len, g_usb->profile_rt, resp, sizeof(resp))
            : suf_switch_pro_handle_subcmd(buf, len, g_usb->profile_rt, &hcmd, &lcue, resp, sizeof(resp));
        if (rlen == sizeof(resp)) {
            memcpy(g_usb->switch_resp, resp, rlen);
            g_usb->switch_pending = true;
        }
        /* Zero-filled piggyback means no update. Explicit neutral and
         * vibration-disable commands must stop a previous pulse. */
        bool rumble_update = false;
        if (buf[0] == 0x01u && len >= 11u) {
            for (size_t i = 2; i < 10; ++i) rumble_update |= buf[i] != 0u;
            if (len >= 12u && buf[10] == 0x48u && buf[11] == 0u) rumble_update = true;
        }
        if (g_usb->haptics != NULL && rumble_update) {
            if (!g_usb->profile_rt || !g_usb->profile_rt->rumble_enabled)
                hcmd = (suf_haptics_cmd_t){0};
            suf_haptics_set_cmd(g_usb->haptics, &hcmd, g_usb->now_ms);
        }
        if (lcue.valid) {
            g_usb->last_led_cue = lcue;
        }
        return;
    }

    if (suf_profile_decode_output(prof, buf, len, g_usb->profile_rt, &hcmd, &lcue)) {
        if (prof == SUF_PROFILE_SWITCH_PRO && (!g_usb->profile_rt || !g_usb->profile_rt->rumble_enabled))
            hcmd = (suf_haptics_cmd_t){0};
        if (g_usb->haptics != NULL) {
            suf_haptics_set_cmd(g_usb->haptics, &hcmd, g_usb->now_ms);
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
    if (instance == suf_usb_vendor_instance()) {
        if (g_usb->vendor != NULL && report_type == HID_REPORT_TYPE_FEATURE && report_id == SUF_VENDOR_INFO_TELEMETRY) {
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
    if (instance == 0u && report_type == HID_REPORT_TYPE_FEATURE &&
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
    if (g_usb == NULL || g_usb->settings == NULL || buffer == NULL ||
        g_usb->reenum_pending || g_usb->change_pending || bufsize > 64u ||
        (report_id != 0u && bufsize >= 64u) || report_type != HID_REPORT_TYPE_OUTPUT) {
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
    if (instance == suf_usb_vendor_instance()) {
        if (g_usb->vendor != NULL && len == SUF_VENDOR_PACKET_SIZE && !g_usb->vendor_resp_pending &&
            data[0] >= SUF_VENDOR_INFO_TELEMETRY && data[0] <= SUF_VENDOR_BT_AUDIO_DIAG) {
            uint8_t profile = g_usb->settings->active_profile;
            uint16_t hz = g_usb->settings->poll_rate_hz;
            size_t rlen = suf_vendor_handle_packet(g_usb->vendor, data, len,
                                                   g_usb->last_vendor_resp, sizeof(g_usb->last_vendor_resp));
            if (rlen > 0u) {
                g_usb->vendor_resp_pending = true;
                g_usb->change_pending = profile != g_usb->settings->active_profile ||
                                        hz != g_usb->settings->poll_rate_hz;
            }
        }
        return;
    }
    if (instance == 0u) handle_output_packet(data, len);
}

bool tud_vendor_control_xfer_cb(uint8_t rhport, uint8_t stage, const tusb_control_request_t *request) {
    if (stage != CONTROL_STAGE_SETUP) {
        return true;
    }
    if (suf_usb_desc_is_xinput() && request->bmRequestType == 0xC0u && request->wValue == 0u &&
        request->bRequest == SUF_MS_OS_10_VENDOR_CODE && request->wIndex == 0x0004u) {
        uint16_t len = 0u;
        const uint8_t *desc = suf_usb_ms_os_10_compat_id(&len);
        return tud_control_xfer(rhport, request, (void *)(uintptr_t)desc, len);
    }
    return false;
}

void tud_sof_cb(uint32_t frame_count) {
#if CFG_TUD_AUDIO
    suf_usb_audio_sof_cb(frame_count);
#else
    (void)frame_count;
#endif
}

void tud_umount_cb(void) {
#if CFG_TUD_AUDIO
    suf_usb_audio_disconnect();
#endif
    if (g_usb != NULL) {
        suf_haptics_init(g_usb->haptics);
        g_usb->switch_pending = false;
        g_usb->vendor_resp_pending = false;
        if (g_usb->profile_rt != NULL) {
            g_usb->profile_rt->rumble_enabled = false;
        }
    }
}
