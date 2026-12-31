/* SPDX-License-Identifier: MIT */
#include "profile.h"

/* Vendor protocol status codes in resp[1]. */
#define VENDOR_OK      0x00u
#define VENDOR_ERR_ARG 0x01u
#define VENDOR_ERR_CMD 0x02u

/* Request operation byte in req[1]: 0x00 = GET, 0x01 = SET. */
#define VENDOR_OP_GET  0x00u
#define VENDOR_OP_SET  0x01u

size_t suf_vendor_handle_packet(
    suf_vendor_ctx_t *ctx,
    const uint8_t *req, size_t req_len,
    uint8_t *resp, size_t resp_max) {
    if (ctx == NULL || ctx->settings == NULL || req == NULL || resp == NULL ||
        req_len < 2u || req_len > SUF_VENDOR_PACKET_SIZE || resp_max < SUF_VENDOR_PACKET_SIZE) {
        return 0u;
    }

    suf_settings_t *s = ctx->settings;
    suf_memset(resp, 0u, SUF_VENDOR_PACKET_SIZE);
    uint8_t id = req[0];
    uint8_t op = req[1];
    resp[0] = id;
    resp[1] = VENDOR_OK;

    if ((id <= SUF_VENDOR_HW_OPTIONS && op > VENDOR_OP_SET) ||
        (id == SUF_VENDOR_INFO_TELEMETRY && op != VENDOR_OP_GET) ||
        (id == SUF_VENDOR_SELF_TEST && op != VENDOR_OP_SET) ||
        (id == SUF_VENDOR_NOR_READ && op > VENDOR_OP_SET)) {
        resp[1] = VENDOR_ERR_ARG;
        return SUF_VENDOR_PACKET_SIZE;
    }
    switch (id) {
    case SUF_VENDOR_INFO_TELEMETRY:
        resp[2] = SUF_FW_VERSION_MAJOR;
        resp[3] = SUF_FW_VERSION_MINOR;
        resp[4] = SUF_FW_VERSION_PATCH;
        resp[5] = s->active_profile;
        suf_write_le16(resp + 6, s->poll_rate_hz);
        resp[8] = ctx->battery.soc_pct;
        suf_write_le16(resp + 9, ctx->battery.voltage_mv);
        suf_write_le16(resp + 11, (uint16_t)ctx->battery.current_ma);
        resp[13] = (uint8_t)((ctx->battery.charging ? 0x01u : 0u) |
                             (ctx->battery.usb_power ? 0x02u : 0u) |
                             (ctx->battery.battery_present ? 0x04u : 0u) |
                             (ctx->battery.gauge_valid ? 0x08u : 0u) |
                             (ctx->battery.charger_valid ? 0x10u : 0u));
        resp[14] = (uint8_t)ctx->audio.jack;
        resp[15] = (uint8_t)((ctx->audio.mic_muted ? 0x01u : 0u) |
                             (ctx->audio.mic_active ? 0x02u : 0u) |
                             (ctx->audio.usb_uac_enabled ? 0x04u : 0u));
        resp[16] = ctx->audio.volume;
        suf_write_le32(resp + 17, ctx->uptime_ms);
        if (ctx->raw_valid) {
            resp[21] = 1u;
            suf_write_le32(resp + 22, ctx->raw_sequence);
            for (size_t channel = 0; channel < 4; ++channel)
                suf_write_le16(resp + 26 + 2 * channel, ctx->raw.stick_adc[channel]);
            for (size_t channel = 0; channel < 2; ++channel)
                suf_write_le16(resp + 34 + 2 * channel, ctx->raw.trig_adc[channel]);
        }
        resp[40] = ctx->bt_state;
        resp[41] = ctx->bt_mode;
        resp[42] = ctx->bt_active_slot;
        resp[43] = ctx->bt_slot_valid_mask;
        resp[44] = ctx->bt_connected ? 1u : 0u;
        resp[45] = ctx->audio_rt_state;
        resp[46] = ctx->persistence_mode;
        resp[47] = ctx->fault_mask;
        resp[48] = ctx->bt_fault_count;
        return SUF_VENDOR_PACKET_SIZE;

    case SUF_VENDOR_PROFILE_RATE:
        if (op == VENDOR_OP_SET) {
            if (req_len < 5u) {
                resp[1] = VENDOR_ERR_ARG;
                return SUF_VENDOR_PACKET_SIZE;
            }
            uint8_t prof = req[2];
            uint16_t rate = suf_read_le16(req + 3);
            if (prof >= SUF_PROFILE_COUNT ||
                (rate != SUF_POLL_125HZ && rate != SUF_POLL_250HZ && rate != SUF_POLL_500HZ && rate != SUF_POLL_1000HZ)) {
                resp[1] = VENDOR_ERR_ARG;
                return SUF_VENDOR_PACKET_SIZE;
            }
            s->active_profile = prof;
            s->poll_rate_hz = rate;
            suf_settings_refresh_crc(s);
        }
        resp[2] = s->active_profile;
        suf_write_le16(resp + 3, s->poll_rate_hz);
        return SUF_VENDOR_PACKET_SIZE;

    case SUF_VENDOR_STICK_CONFIG:
        if (op == VENDOR_OP_SET) {
            if (req_len < 39u) {
                resp[1] = VENDOR_ERR_ARG;
                return SUF_VENDOR_PACKET_SIZE;
            }
            uint16_t dz_l = suf_read_le16(req + 2);
            uint16_t dz_r = suf_read_le16(req + 4);
            uint8_t dz_mode = req[6];
            uint8_t curve = req[7];
            uint8_t sens_l = req[8];
            uint8_t sens_r = req[9];
            uint8_t prec = req[10];
            uint16_t tdz_l = suf_read_le16(req + 11);
            uint16_t tdz_r = suf_read_le16(req + 13);
            if ((req_len >= 40u && req[39] != 0u && (req[39] & 0xF0u) != 0x80u) || dz_l > 15000u || dz_r > 15000u ||
                dz_mode > SUF_DZ_SQUARE_IKUN || curve > SUF_CURVE_AGGRESSIVE ||
                sens_l < 50u || sens_l > 200u || sens_r < 50u || sens_r > 200u ||
                prec < 10u || prec > 100u || tdz_l > 30000u || tdz_r > 30000u) {
                resp[1] = VENDOR_ERR_ARG;
                return SUF_VENDOR_PACKET_SIZE;
            }
            suf_settings_t candidate = *s;
            s = &candidate;
            s->stick_dz_left = dz_l;
            s->stick_dz_right = dz_r;
            s->stick_dz_mode = dz_mode;
            s->stick_curve = curve;
            s->stick_sens_left = sens_l;
            s->stick_sens_right = sens_r;
            s->precision_scale_pct = prec;
            s->trig_dz_left = tdz_l;
            s->trig_dz_right = tdz_r;
            if (req_len >= 40u && req[39] != 0u) s->axis_invert_mask = req[39] & 0x0Fu;
            for (size_t i = 0; i < 4u; i++) {
                uint16_t c = suf_read_le16(req + 15 + i * 2u);
                uint16_t h = suf_read_le16(req + 23 + i * 2u);
                if (c <= 4095u && h >= 100u && h <= 4095u) {
                    s->stick_center[i] = c;
                    s->stick_halfspan[i] = h;
                } else {
                    resp[1] = VENDOR_ERR_ARG;
                    return SUF_VENDOR_PACKET_SIZE;
                }
            }
            for (size_t i = 0; i < 2u; i++) {
                uint16_t ti = suf_read_le16(req + 31 + i * 2u);
                uint16_t tf = suf_read_le16(req + 35 + i * 2u);
                if (ti <= 4095u && tf <= 4095u && ti != tf) {
                    s->trig_idle_adc[i] = ti;
                    s->trig_full_adc[i] = tf;
                } else {
                    resp[1] = VENDOR_ERR_ARG;
                    return SUF_VENDOR_PACKET_SIZE;
                }
            }
            *ctx->settings = candidate;
            s = ctx->settings;
            suf_settings_refresh_crc(s);
        }
        suf_write_le16(resp + 2, s->stick_dz_left);
        suf_write_le16(resp + 4, s->stick_dz_right);
        resp[6] = s->stick_dz_mode;
        resp[7] = s->stick_curve;
        resp[8] = s->stick_sens_left;
        resp[9] = s->stick_sens_right;
        resp[10] = s->precision_scale_pct;
        suf_write_le16(resp + 11, s->trig_dz_left);
        suf_write_le16(resp + 13, s->trig_dz_right);
        for (size_t i = 0; i < 4u; i++) {
            suf_write_le16(resp + 15 + i * 2u, s->stick_center[i]);
            suf_write_le16(resp + 23 + i * 2u, s->stick_halfspan[i]);
        }
        for (size_t i = 0; i < 2u; i++) {
            suf_write_le16(resp + 31 + i * 2u, s->trig_idle_adc[i]);
            suf_write_le16(resp + 35 + i * 2u, s->trig_full_adc[i]);
        }
        resp[39] = s->axis_invert_mask;
        return SUF_VENDOR_PACKET_SIZE;

    case SUF_VENDOR_REMAP:
        if (op == VENDOR_OP_SET) {
            if (req_len < (2u + SUF_BTN_COUNT + 4u)) {
                resp[1] = VENDOR_ERR_ARG;
                return SUF_VENDOR_PACKET_SIZE;
            }
            for (size_t i = 0; i < SUF_BTN_COUNT; i++) {
                if (req[2 + i] >= SUF_BTN_COUNT && req[2 + i] != SUF_BTN_IDX_NONE) {
                    resp[1] = VENDOR_ERR_ARG;
                    return SUF_VENDOR_PACKET_SIZE;
                }
            }
            for (size_t i = 0; i < 4u; i++) {
                if (req[2 + SUF_BTN_COUNT + i] > SUF_SPECIAL_PRECISION) {
                    resp[1] = VENDOR_ERR_ARG;
                    return SUF_VENDOR_PACKET_SIZE;
                }
            }
            suf_memcpy(s->remap, req + 2, SUF_BTN_COUNT);
            s->assistant_short_action = req[2 + SUF_BTN_COUNT + 0];
            s->assistant_long_action  = req[2 + SUF_BTN_COUNT + 1];
            s->capture_short_action   = req[2 + SUF_BTN_COUNT + 2];
            s->capture_long_action    = req[2 + SUF_BTN_COUNT + 3];
            suf_settings_refresh_crc(s);
        }
        suf_memcpy(resp + 2, s->remap, SUF_BTN_COUNT);
        resp[2 + SUF_BTN_COUNT + 0] = s->assistant_short_action;
        resp[2 + SUF_BTN_COUNT + 1] = s->assistant_long_action;
        resp[2 + SUF_BTN_COUNT + 2] = s->capture_short_action;
        resp[2 + SUF_BTN_COUNT + 3] = s->capture_long_action;
        return SUF_VENDOR_PACKET_SIZE;

    case SUF_VENDOR_HW_OPTIONS:
        if (op == VENDOR_OP_SET) {
            if (req_len < 12u) {
                resp[1] = VENDOR_ERR_ARG;
                return SUF_VENDOR_PACKET_SIZE;
            }
            if (req[2] > 100u || req[3] > SUF_HAPTICS_PROF_STRONG ||
                req[4] > SUF_LED_OFF || req[5] > 100u ||
                req[8] > 1u || req[9] != 1u || req[10] != 0u ||
                (req_len >= 12u && req[11] != 1u) || suf_read_le16(req + 6) > 120u) {
                resp[1] = VENDOR_ERR_ARG;
                return SUF_VENDOR_PACKET_SIZE;
            }
            s->haptics_intensity_pct = req[2];
            s->haptics_profile = req[3];
            s->led_mode = req[4];
            s->led_brightness_pct = req[5];
            s->auto_sleep_min = suf_read_le16(req + 6);
            s->support_no_bat = req[8] ? 1u : 0u;
            s->mic_default_muted = req[9] ? 1u : 0u;
            s->usb_audio_enable = req[10] ? 1u : 0u;
            ctx->audio.mic_muted = true;
            suf_settings_refresh_crc(s);
        }
        resp[2] = s->haptics_intensity_pct;
        resp[3] = s->haptics_profile;
        resp[4] = s->led_mode;
        resp[5] = s->led_brightness_pct;
        suf_write_le16(resp + 6, s->auto_sleep_min);
        resp[8] = s->support_no_bat;
        resp[9] = s->mic_default_muted;
        resp[10] = s->usb_audio_enable;
        resp[11] = ctx->audio.mic_muted ? 1u : 0u;
        return SUF_VENDOR_PACKET_SIZE;

    case SUF_VENDOR_SELF_TEST:
#ifndef SUF_HOST_TEST
        resp[1] = VENDOR_ERR_CMD; /* PWM disabled on board. */
        return SUF_VENDOR_PACKET_SIZE;
#else
        if (req_len < 9u || suf_read_le16(req + 6) > 2000u) {
            resp[1] = VENDOR_ERR_ARG;
            return SUF_VENDOR_PACKET_SIZE;
        }
        ctx->test_haptics_requested = true;
        ctx->test_left = suf_read_le16(req + 2);
        ctx->test_right = suf_read_le16(req + 4);
        ctx->test_duration_ms = suf_read_le16(req + 6);
        ctx->test_led_pattern = req[8];
        resp[2] = 1u; /* Accepted */
        return SUF_VENDOR_PACKET_SIZE;

#endif
    case SUF_VENDOR_PERSIST:
        if (op == 0x01u) {
            if (ctx->persistence_mode == 1u) {
                ctx->save_requested = true;
                resp[2] = 0x01u;
            } else {
                resp[1] = VENDOR_ERR_CMD; /* No verified NOR backend. */
            }
        } else if (op == 0x02u) {
            if (req_len < 4u || suf_read_le16(req + 2) != SUF_VENDOR_RESET_MAGIC) {
                resp[1] = VENDOR_ERR_ARG;
                return SUF_VENDOR_PACKET_SIZE;
            }
            suf_settings_factory_reset(s);
            ctx->factory_reset_requested = true;
            resp[2] = 0x02u;
        } else {
            resp[1] = VENDOR_ERR_ARG;
        }
        return SUF_VENDOR_PACKET_SIZE;

    case SUF_VENDOR_REBOOT:
        if (op == SUF_REBOOT_NORMAL || op == SUF_REBOOT_SDP_RECOVERY) {
            ctx->reboot_request = (suf_reboot_mode_t)op;
            resp[2] = op;
        } else {
            resp[1] = VENDOR_ERR_ARG;
        }
        return SUF_VENDOR_PACKET_SIZE;

    case SUF_VENDOR_BT_AUDIO_DIAG:
        if (op == 0x00u) {
            resp[2] = ctx->bt_state;
            resp[3] = ctx->bt_mode;
            resp[4] = ctx->bt_active_slot;
            resp[5] = ctx->bt_slot_valid_mask;
            resp[6] = ctx->bt_connected ? 1u : 0u;
            resp[7] = ctx->bt_fault_count;
            if (ctx->bt_slots_ro != NULL) {
                for (size_t i = 0u; i < SUF_BT_SLOT_COUNT; ++i) {
                    const suf_bt_host_slot_t *slot = &ctx->bt_slots_ro[i];
                    uint8_t *dst = resp + 8u + i * 5u;
                    dst[0] = slot->valid;
                    dst[1] = slot->addr_type;
                    dst[2] = slot->profile;
                    dst[3] = slot->bd_addr[4];
                    dst[4] = slot->bd_addr[5];
                }
            }
            resp[28] = ctx->audio_rt_state;
            resp[29] = ctx->audio_fault_count;
            resp[30] = ctx->persistence_mode;
            resp[31] = ctx->fault_mask;
            suf_write_le32(resp + 32u, ctx->audio_playback_missing);
            suf_write_le32(resp + 36u, ctx->audio_playback_dropped);
            suf_write_le32(resp + 40u, ctx->audio_capture_dropped);
            suf_write_le32(resp + 44u, ctx->audio_feedback_q16);
            resp[48] = ctx->bt_last_error;
            resp[49] = ctx->bt_boot_state;
            resp[50] = ctx->bt_boot_error;
        } else if (op == 0x01u) {
            if (req_len < 3u || req[2] >= SUF_BT_SLOT_COUNT) {
                resp[1] = VENDOR_ERR_ARG;
                return SUF_VENDOR_PACKET_SIZE;
            }
            ctx->bt_switch_slot_requested = true;
            ctx->bt_target_slot = req[2];
            resp[2] = req[2];
        } else if (op == 0x02u) {
            if (req_len < 3u || req[2] >= SUF_BT_SLOT_COUNT) {
                resp[1] = VENDOR_ERR_ARG;
                return SUF_VENDOR_PACKET_SIZE;
            }
            ctx->bt_clear_slot_requested = true;
            ctx->bt_clear_slot_idx = req[2];
            resp[2] = req[2];
        } else if (op == 0x03u) {
            ctx->bt_clear_all_requested = true;
            resp[2] = 1u;
        } else if (op == 0x04u) {
            if (req_len < 3u || (req[2] != 0u && req[2] != 1u)) {
                resp[1] = VENDOR_ERR_ARG;
                return SUF_VENDOR_PACKET_SIZE;
            }
            if (req[2] == 0u) {
                ctx->bt_disconnect_requested = true;
            } else {
                ctx->bt_reconnect_requested = true;
            }
            resp[2] = req[2];
        } else {
            resp[1] = VENDOR_ERR_ARG;
        }
        return SUF_VENDOR_PACKET_SIZE;

    case SUF_VENDOR_NOR_READ:
        if (req_len < 7u) {
            resp[1] = VENDOR_ERR_ARG;
            return SUF_VENDOR_PACKET_SIZE;
        }
        if (ctx->nor_read == NULL) {
            resp[1] = VENDOR_ERR_CMD;
            return SUF_VENDOR_PACKET_SIZE;
        }
        {
            uint32_t offset = suf_read_le32(req + 2);
            uint8_t len = req[6];
            if (op == 0x01u && offset == 0u && len == 20u) {
                /* RAM-only Bootloader A & HAB diagnostic probe (read-only). */
                if (ctx->nor_read(ctx->nor_ctx, 0xFFFFFFFFu, resp + 4, 20u) != 0) {
                    resp[1] = VENDOR_ERR_CMD;
                    return SUF_VENDOR_PACKET_SIZE;
                }
                resp[2] = 20u;
                return SUF_VENDOR_PACKET_SIZE;
            }
            if (len == 0u || len > 56u || (offset & 3u) != 0u ||
                offset > 0x1000000u || (uint32_t)len > (0x1000000u - offset)) {
                resp[1] = VENDOR_ERR_ARG;
                return SUF_VENDOR_PACKET_SIZE;
            }
            if (ctx->nor_read(ctx->nor_ctx, offset, resp + 4, len) != 0) {
                resp[1] = VENDOR_ERR_CMD;
                return SUF_VENDOR_PACKET_SIZE;
            }
            resp[2] = len;
        }
        return SUF_VENDOR_PACKET_SIZE;

    case SUF_VENDOR_NOR_ERASE_4K:
        /* Strictly locked to Application Slot A (0x040000..0x7FFFFF), 4 KiB aligned, magic "ER". */
        if (op != VENDOR_OP_SET || req_len < 8u || suf_read_le16(req + 6) != 0x4552u) {
            resp[1] = VENDOR_ERR_ARG;
            return SUF_VENDOR_PACKET_SIZE;
        }
        if (ctx->nor_erase_4k == NULL) {
            resp[1] = VENDOR_ERR_CMD;
            return SUF_VENDOR_PACKET_SIZE;
        }
        {
            uint32_t offset = suf_read_le32(req + 2);
            if (offset < 0x040000u || offset >= 0x800000u || (offset & 0xFFFu) != 0u) {
                resp[1] = VENDOR_ERR_ARG;
                return SUF_VENDOR_PACKET_SIZE;
            }
            if (ctx->nor_erase_4k(ctx->nor_ctx, offset) != 0) {
                resp[1] = VENDOR_ERR_CMD;
                return SUF_VENDOR_PACKET_SIZE;
            }
        }
        return SUF_VENDOR_PACKET_SIZE;

    case SUF_VENDOR_NOR_PROG_PAGE:
        /* op=0: stage chunk (req[2]=off_in_page, req[3]=len<=56, req[4..]=data).
         * op=1: commit 256 B page to Slot A (0x040000..0x7FFF00), magic "PG". */
        if (op == VENDOR_OP_GET) {
            if (req_len < 4u) {
                resp[1] = VENDOR_ERR_ARG;
                return SUF_VENDOR_PACKET_SIZE;
            }
            uint16_t pos = req[2];
            uint16_t len = req[3];
            if (len == 0u || len > 56u || pos + len > 256u || (size_t)(4u + len) > req_len) {
                resp[1] = VENDOR_ERR_ARG;
                return SUF_VENDOR_PACKET_SIZE;
            }
            suf_memcpy(ctx->nor_page_buf + pos, req + 4, len);
            resp[2] = (uint8_t)len;
        } else if (op == VENDOR_OP_SET) {
            if (req_len < 8u || suf_read_le16(req + 6) != 0x5047u) {
                resp[1] = VENDOR_ERR_ARG;
                return SUF_VENDOR_PACKET_SIZE;
            }
            if (ctx->nor_prog_page == NULL) {
                resp[1] = VENDOR_ERR_CMD;
                return SUF_VENDOR_PACKET_SIZE;
            }
            uint32_t offset = suf_read_le32(req + 2);
            if (offset < 0x040000u || offset > (0x800000u - 256u) || (offset & 0xFFu) != 0u) {
                resp[1] = VENDOR_ERR_ARG;
                return SUF_VENDOR_PACKET_SIZE;
            }
            if (ctx->nor_prog_page(ctx->nor_ctx, offset, ctx->nor_page_buf) != 0) {
                resp[1] = VENDOR_ERR_CMD;
                return SUF_VENDOR_PACKET_SIZE;
            }
        } else {
            resp[1] = VENDOR_ERR_ARG;
        }
        return SUF_VENDOR_PACKET_SIZE;

    default:
        resp[1] = VENDOR_ERR_CMD;
        return SUF_VENDOR_PACKET_SIZE;
    }
}
