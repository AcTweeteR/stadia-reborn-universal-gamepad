/* SPDX-License-Identifier: MIT
 * Switch Pro 0x3F report format and BT HIDP output handling adapted from
 * bt_hid.h, gomezluisj/stadia-controller-re.
 * Revision 94a19710032d820ab80d636a974c0f32e98e25d9.
 *
 * MIT License
 *
 * Copyright (c) 2026 Luis Gomez Arraga
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */
#include "hid_classic.h"

enum {
    HIDP_HANDSHAKE_SUCCESS = 0x00u,
    HIDP_HANDSHAKE_ERR_INVALID_REPORT_ID = 0x02u,
    HIDP_HANDSHAKE_ERR_UNSUPPORTED = 0x03u,
    HIDP_HANDSHAKE_ERR_INVALID_PARAM = 0x04u,

    HIDP_TRANS_CONTROL = 0x01u,
    HIDP_TRANS_GET_REPORT = 0x04u,
    HIDP_TRANS_SET_REPORT = 0x05u,
    HIDP_TRANS_GET_PROTOCOL = 0x06u,
    HIDP_TRANS_SET_PROTOCOL = 0x07u,
    HIDP_TRANS_DATA = 0x0Au,

    HIDP_CTRL_SUSPEND = 0x03u,
    HIDP_CTRL_EXIT_SUSPEND = 0x04u,
    HIDP_CTRL_VIRTUAL_CABLE_UNPLUG = 0x05u,

    HIDP_RPT_INPUT = 0x01u,
    HIDP_RPT_OUTPUT = 0x02u,
    HIDP_RPT_FEATURE = 0x03u,

    SWITCH_BT_REPORT_LEN = 50u,
    SWITCH_BT_3F_LEN = 13u
};

static uint16_t axis_to_12bit(int16_t v) {
    int32_t s = 2048 + (((int32_t)v * 1600) / SUF_AXIS_MAX);
    if (s < 0) return 0u;
    if (s > 4095) return 4095u;
    return (uint16_t)s;
}

static size_t encode_switch_3f(const suf_input_state_t *s, uint8_t out[12]) {
    uint16_t btns = 0u;
    if (s->buttons & SUF_BTN_B)       btns |= (1u << 0);
    if (s->buttons & SUF_BTN_A)       btns |= (1u << 1);
    if (s->buttons & SUF_BTN_Y)       btns |= (1u << 2);
    if (s->buttons & SUF_BTN_X)       btns |= (1u << 3);
    if (s->buttons & SUF_BTN_L1)      btns |= (1u << 4);
    if (s->buttons & SUF_BTN_R1)      btns |= (1u << 5);
    if (s->lt >= 32768u)              btns |= (1u << 6);
    if (s->rt >= 32768u)              btns |= (1u << 7);
    if (s->buttons & SUF_BTN_OPTIONS) btns |= (1u << 8);
    if (s->buttons & SUF_BTN_MENU)    btns |= (1u << 9);
    if (s->buttons & SUF_BTN_L3)      btns |= (1u << 10);
    if (s->buttons & SUF_BTN_R3)      btns |= (1u << 11);
    if (s->buttons & SUF_BTN_STADIA)  btns |= (1u << 12);
    if (s->buttons & SUF_BTN_CAPTURE) btns |= (1u << 13);

    uint16_t lx16 = (uint16_t)(axis_to_12bit(s->lx) << 4);
    uint16_t ly16 = (uint16_t)((4095u - axis_to_12bit(s->ly)) << 4);
    uint16_t rx16 = (uint16_t)(axis_to_12bit(s->rx) << 4);
    uint16_t ry16 = (uint16_t)((4095u - axis_to_12bit(s->ry)) << 4);

    out[0] = 0x3Fu;
    suf_write_le16(out + 1, btns);
    out[3] = suf_dpad_to_hat(s->buttons);
    suf_write_le16(out + 4, lx16);
    suf_write_le16(out + 6, ly16);
    suf_write_le16(out + 8, rx16);
    suf_write_le16(out + 10, ry16);
    return 12u;
}

static bool send_handshake(suf_classic_tx_fn tx, void *tx_ctx, uint16_t cid, uint16_t mtu, uint8_t code) {
    if (tx == NULL || mtu < 1u) {
        return false;
    }
    return tx(tx_ctx, cid, &code, 1u);
}

static bool handle_hid_output(
    suf_hid_classic_t *hid,
    const uint8_t *report,
    size_t report_len,
    const suf_input_state_t *input,
    uint32_t now_ms) {
    if (report_len == 0u) {
        return false;
    }

    suf_haptics_cmd_t hcmd = { 0u, 0u, now_ms };
    suf_led_cue_t lcue;
    suf_memset(&lcue, 0u, sizeof(lcue));

    if (hid->profile == SUF_PROFILE_SWITCH_PRO) {
        uint8_t rpt_id = report[0];
        if ((rpt_id != 0x01u && rpt_id != 0x10u) || report_len < 10u) {
            return false;
        }
        hid->rx_output_count++;

        if (rpt_id == 0x10u) {
            suf_haptics_decode_switch_hd(report + 2, &hcmd);
            if (hid->haptics != NULL) {
                if (hid->rt == NULL || !hid->rt->rumble_enabled) {
                    hcmd = (suf_haptics_cmd_t){ 0u, 0u, now_ms };
                }
                suf_haptics_set_cmd(hid->haptics, &hcmd, now_ms);
            }
            return true;
        }

        /* 0x01 subcommand packet: ignore all-zero piggyback rumble so active
         * 0x10 rumble is not clipped; explicit 0x48 0x00 stops rumble. */
        uint8_t rumble_or = 0u;
        for (size_t i = 2u; i < 10u; i++) {
            rumble_or |= report[i];
        }

        if (report_len < 11u) {
            if (hid->haptics != NULL && rumble_or != 0u) {
                if (hid->rt != NULL && hid->rt->rumble_enabled) {
                    suf_haptics_decode_switch_hd(report + 2, &hcmd);
                }
                suf_haptics_set_cmd(hid->haptics, &hcmd, now_ms);
            }
            return true;
        }

        uint8_t resp64[64];
        size_t rlen = suf_switch_pro_handle_subcmd(
            report, report_len, hid->rt, &hcmd, &lcue, resp64, sizeof(resp64));
        if (rlen == 0u) {
            return false;
        }

        uint8_t subcmd = report[10];
        const uint8_t *arg = report + 11;
        size_t arg_len = report_len - 11u;

        /* BT-specific ACKs omitted by USB-oriented profile_switch_pro.c. */
        if (subcmd == 0x03u && arg_len >= 1u && arg[0] == 0x3Fu) {
            if (hid->rt != NULL) {
                hid->rt->input_mode = 0x3Fu;
            }
            resp64[13] = 0x80u;
        } else if (subcmd == 0x30u && arg_len >= 1u) {
            resp64[13] = 0x80u;
        }

        if (input != NULL) {
            suf_profile_runtime_t tmp_rt = { 0 };
            uint8_t tmp64[64];
            if (suf_profile_encode_input(SUF_PROFILE_SWITCH_PRO, input, &tmp_rt, tmp64, sizeof(tmp64)) >= 12u) {
                suf_memcpy(resp64 + 3, tmp64 + 3, 9u);
            }
        }

        hid->subcmd_resp[0] = 0xA1u;
        suf_memcpy(hid->subcmd_resp + 1, resp64, SWITCH_BT_REPORT_LEN - 1u);
        hid->subcmd_pending = true;

        bool rumble_update = (rumble_or != 0u) || (subcmd == 0x48u && arg_len >= 1u && arg[0] == 0x00u);
        if (hid->haptics != NULL && rumble_update) {
            if (hid->rt == NULL || !hid->rt->rumble_enabled) {
                hcmd = (suf_haptics_cmd_t){ 0u, 0u, now_ms };
            }
            suf_haptics_set_cmd(hid->haptics, &hcmd, now_ms);
        }
        if (lcue.valid) {
            hid->last_led_cue = lcue;
        }
        return true;
    }

    if (suf_profile_decode_output(hid->profile, report, report_len, hid->rt, &hcmd, &lcue)) {
        hid->rx_output_count++;
        bool apply_haptics = (hid->profile != SUF_PROFILE_DS4) ||
                             (report_len >= 2u && (report[1] & 0x01u) != 0u);
        if (hid->haptics != NULL && apply_haptics) {
            suf_haptics_set_cmd(hid->haptics, &hcmd, now_ms);
        }
        if (lcue.valid) {
            hid->last_led_cue = lcue;
        }
        return true;
    }
    return false;
}

void suf_hid_classic_init(
    suf_hid_classic_t *hid,
    suf_profile_id_t profile,
    suf_profile_runtime_t *rt,
    suf_haptics_ctx_t *haptics) {
    if (hid == NULL) {
        return;
    }
    suf_memset(hid, 0u, sizeof(*hid));
    if ((uint32_t)profile >= (uint32_t)SUF_PROFILE_COUNT || profile == SUF_PROFILE_XINPUT) {
        profile = SUF_PROFILE_UNIVERSAL_HID;
    }
    hid->profile = profile;
    hid->rt = rt;
    hid->haptics = haptics;
    suf_hid_classic_reset_link(hid);
}

void suf_hid_classic_reset_link(suf_hid_classic_t *hid) {
    if (hid == NULL) {
        return;
    }
    hid->protocol_mode = 1u;
    hid->suspended = false;
    hid->unplug_requested = false;
    hid->subcmd_pending = false;
    if (hid->rt != NULL && hid->profile == SUF_PROFILE_SWITCH_PRO) {
        hid->rt->input_mode = 0x3Fu;
    }
}

static size_t build_input_report_for_id(
    suf_hid_classic_t *hid,
    const suf_input_state_t *input,
    bool has_id,
    uint8_t report_id,
    uint8_t *dst,
    size_t max_len,
    bool *invalid_id_out) {
    *invalid_id_out = false;
    if (max_len < 2u || input == NULL) {
        return 0u;
    }
    dst[0] = (uint8_t)((HIDP_TRANS_DATA << 4) | HIDP_RPT_INPUT);

    if (hid->profile == SUF_PROFILE_SWITCH_PRO) {
        if (!has_id) {
            report_id = (hid->rt != NULL && hid->rt->input_mode == 0x3Fu) ? 0x3Fu : 0x30u;
        }
        if (report_id == 0x3Fu) {
            if (max_len < SWITCH_BT_3F_LEN) return 0u;
            return 1u + encode_switch_3f(input, dst + 1);
        }
        if (report_id == 0x30u) {
            uint8_t tmp[64];
            size_t n = suf_profile_encode_input(SUF_PROFILE_SWITCH_PRO, input, hid->rt, tmp, sizeof(tmp));
            if (n < 49u || max_len < SWITCH_BT_REPORT_LEN) return 0u;
            suf_memcpy(dst + 1, tmp, SWITCH_BT_REPORT_LEN - 1u);
            return SWITCH_BT_REPORT_LEN;
        }
        if (report_id == 0x21u && hid->subcmd_pending && max_len >= SWITCH_BT_REPORT_LEN) {
            suf_memcpy(dst, hid->subcmd_resp, SWITCH_BT_REPORT_LEN);
            return SWITCH_BT_REPORT_LEN;
        }
        *invalid_id_out = true;
        return 0u;
    }

    if (hid->profile == SUF_PROFILE_STADIA && has_id && report_id == 0x04u) {
        uint8_t pct = (hid->rt != NULL) ? hid->rt->battery_pct : 0u;
        bool charging = (hid->rt != NULL) && hid->rt->charging;
        size_t n = suf_stadia_encode_battery(pct, charging, dst + 1, max_len - 1u);
        return (n > 0u) ? (1u + n) : 0u;
    }

    uint8_t expected_id = (hid->profile == SUF_PROFILE_STADIA) ? 0x03u : 0x01u;
    if (has_id && report_id != expected_id) {
        *invalid_id_out = true;
        return 0u;
    }
    size_t n = suf_profile_encode_input(hid->profile, input, hid->rt, dst + 1, max_len - 1u);
    return (n > 0u) ? (1u + n) : 0u;
}

bool suf_hid_classic_on_control(
    suf_hid_classic_t *hid,
    const uint8_t *pdu,
    size_t len,
    uint16_t peer_ctrl_cid,
    uint16_t peer_ctrl_mtu,
    suf_classic_tx_fn tx,
    void *tx_ctx,
    const suf_input_state_t *input,
    uint32_t now_ms) {
    if (hid == NULL || pdu == NULL || len == 0u || tx == NULL) {
        return false;
    }

    uint8_t trans = (uint8_t)(pdu[0] >> 4);
    uint8_t param = (uint8_t)(pdu[0] & 0x0Fu);

    if (trans == HIDP_TRANS_CONTROL) {
        if (param == HIDP_CTRL_SUSPEND) {
            hid->suspended = true;
            return true;
        }
        if (param == HIDP_CTRL_EXIT_SUSPEND) {
            hid->suspended = false;
            return true;
        }
        if (param == HIDP_CTRL_VIRTUAL_CABLE_UNPLUG) {
            hid->unplug_requested = true;
            if (hid->haptics != NULL) {
                suf_haptics_cmd_t stop = { 0u, 0u, now_ms };
                suf_haptics_set_cmd(hid->haptics, &stop, now_ms);
            }
            return true;
        }
        return false;
    }

    if (trans == HIDP_TRANS_GET_PROTOCOL) {
        if (peer_ctrl_mtu < 2u) {
            return false;
        }
        uint8_t rsp[2] = { (uint8_t)(HIDP_TRANS_DATA << 4), hid->protocol_mode };
        return tx(tx_ctx, peer_ctrl_cid, rsp, sizeof(rsp));
    }

    if (trans == HIDP_TRANS_SET_PROTOCOL) {
        if (param <= 1u) {
            hid->protocol_mode = param;
            return send_handshake(tx, tx_ctx, peer_ctrl_cid, peer_ctrl_mtu, HIDP_HANDSHAKE_SUCCESS);
        }
        return send_handshake(tx, tx_ctx, peer_ctrl_cid, peer_ctrl_mtu, HIDP_HANDSHAKE_ERR_INVALID_PARAM);
    }

    if (trans == HIDP_TRANS_GET_REPORT) {
        uint8_t rpt_type = (uint8_t)(param & 0x03u);
        bool has_size = (param & 0x08u) != 0u;
        uint8_t pkt[65];
        size_t pkt_len = 0u;

        if (rpt_type != HIDP_RPT_INPUT && rpt_type != HIDP_RPT_FEATURE) {
            return send_handshake(tx, tx_ctx, peer_ctrl_cid, peer_ctrl_mtu, HIDP_HANDSHAKE_ERR_INVALID_PARAM);
        }
        if ((has_size && len < 4u) || (rpt_type == HIDP_RPT_FEATURE && len < 2u)) {
            return send_handshake(tx, tx_ctx, peer_ctrl_cid, peer_ctrl_mtu, HIDP_HANDSHAKE_ERR_INVALID_PARAM);
        }

        size_t req_cap = sizeof(pkt) - 1u;
        if (has_size) {
            uint16_t max_bytes = suf_read_le16(pdu + (len >= 4u ? 2u : 1u));
            if (max_bytes < req_cap) {
                req_cap = max_bytes;
            }
        }

        if (rpt_type == HIDP_RPT_FEATURE) {
            uint8_t rpt_id = pdu[1];
            pkt[0] = (uint8_t)((HIDP_TRANS_DATA << 4) | HIDP_RPT_FEATURE);
            size_t n = (hid->profile == SUF_PROFILE_DS4)
                           ? suf_ds4_get_feature_report(rpt_id, hid->rt, pkt + 1, sizeof(pkt) - 1u)
                           : 0u;
            if (n == 0u) {
                return send_handshake(tx, tx_ctx, peer_ctrl_cid, peer_ctrl_mtu,
                                      HIDP_HANDSHAKE_ERR_INVALID_REPORT_ID);
            }
            if (n > req_cap) {
                n = req_cap;
            }
            pkt_len = 1u + n;
        } else {
            bool has_id = (len >= 2u);
            uint8_t rpt_id = has_id ? pdu[1] : 0u;
            bool invalid_id = false;
            pkt_len = build_input_report_for_id(hid, input, has_id, rpt_id, pkt, sizeof(pkt), &invalid_id);
            if (invalid_id) {
                return send_handshake(tx, tx_ctx, peer_ctrl_cid, peer_ctrl_mtu,
                                      HIDP_HANDSHAKE_ERR_INVALID_REPORT_ID);
            }
            if (pkt_len == 0u) {
                return send_handshake(tx, tx_ctx, peer_ctrl_cid, peer_ctrl_mtu,
                                      HIDP_HANDSHAKE_ERR_INVALID_PARAM);
            }
            if (pkt_len - 1u > req_cap) {
                pkt_len = 1u + req_cap;
            }
        }

        if (pkt_len > peer_ctrl_mtu) {
            return send_handshake(tx, tx_ctx, peer_ctrl_cid, peer_ctrl_mtu, HIDP_HANDSHAKE_ERR_INVALID_PARAM);
        }
        return tx(tx_ctx, peer_ctrl_cid, pkt, pkt_len);
    }

    if (trans == HIDP_TRANS_SET_REPORT) {
        uint8_t rpt_type = (uint8_t)(param & 0x03u);
        if (rpt_type == HIDP_RPT_OUTPUT && len >= 2u &&
            handle_hid_output(hid, pdu + 1, len - 1u, input, now_ms)) {
            return send_handshake(tx, tx_ctx, peer_ctrl_cid, peer_ctrl_mtu, HIDP_HANDSHAKE_SUCCESS);
        }
        return send_handshake(tx, tx_ctx, peer_ctrl_cid, peer_ctrl_mtu, HIDP_HANDSHAKE_ERR_INVALID_PARAM);
    }

    return send_handshake(tx, tx_ctx, peer_ctrl_cid, peer_ctrl_mtu, HIDP_HANDSHAKE_ERR_UNSUPPORTED);
}

bool suf_hid_classic_on_interrupt(
    suf_hid_classic_t *hid,
    const uint8_t *pdu,
    size_t len,
    const suf_input_state_t *input,
    uint32_t now_ms) {
    if (hid == NULL || pdu == NULL || len < 2u || pdu[0] != ((HIDP_TRANS_DATA << 4) | HIDP_RPT_OUTPUT)) {
        return false;
    }
    return handle_hid_output(hid, pdu + 1, len - 1u, input, now_ms);
}

bool suf_hid_classic_pump(
    suf_hid_classic_t *hid,
    uint16_t peer_intr_cid,
    uint16_t peer_intr_mtu,
    suf_classic_tx_fn tx,
    void *tx_ctx) {
    if (hid == NULL || tx == NULL || hid->suspended || !hid->subcmd_pending) {
        return false;
    }
    if (peer_intr_mtu < SWITCH_BT_REPORT_LEN) {
        hid->tx_drop_count++;
        hid->subcmd_pending = false;
        return false;
    }
    if (!tx(tx_ctx, peer_intr_cid, hid->subcmd_resp, SWITCH_BT_REPORT_LEN)) {
        hid->tx_drop_count++;
        return false;
    }
    hid->subcmd_pending = false;
    return true;
}

bool suf_hid_classic_send_input(
    suf_hid_classic_t *hid,
    const suf_input_state_t *input,
    uint16_t peer_intr_cid,
    uint16_t peer_intr_mtu,
    suf_classic_tx_fn tx,
    void *tx_ctx) {
    if (hid == NULL || input == NULL || tx == NULL) {
        return false;
    }
    if (hid->suspended) {
        hid->tx_drop_count++;
        return false;
    }
    if (hid->subcmd_pending) {
        (void)suf_hid_classic_pump(hid, peer_intr_cid, peer_intr_mtu, tx, tx_ctx);
        if (hid->subcmd_pending) {
            return false;
        }
    }

    uint8_t pkt[65];
    bool invalid_id = false;
    size_t plen = build_input_report_for_id(hid, input, false, 0u, pkt, sizeof(pkt), &invalid_id);
    if (plen == 0u || plen > peer_intr_mtu) {
        hid->tx_drop_count++;
        return false;
    }
    if (!tx(tx_ctx, peer_intr_cid, pkt, plen)) {
        hid->tx_drop_count++;
        return false;
    }
    hid->tx_input_count++;
    return true;
}
