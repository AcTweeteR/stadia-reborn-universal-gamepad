/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../../firmware/bluetooth/hid_classic.h"
#include "../../firmware/bluetooth/sdp_classic.h"

typedef struct {
    uint16_t cid[32];
    uint8_t frames[32][300];
    size_t len[32];
    size_t count;
    bool fail;
} cap_t;

static bool cap_tx(void *ctx, uint16_t cid, const uint8_t *pdu, size_t len) {
    cap_t *c = (cap_t *)ctx;
    if (c->fail) {
        return false;
    }
    assert(c->count < 32u);
    assert(len <= sizeof(c->frames[0]));
    c->cid[c->count] = cid;
    memcpy(c->frames[c->count], pdu, len);
    c->len[c->count] = len;
    c->count++;
    return true;
}

static size_t build_sdp_req(uint8_t *out, uint8_t pdu_id, uint16_t tid,
                            const uint8_t *params, size_t plen) {
    out[0] = pdu_id;
    suf_write_be16(out + 1, tid);
    suf_write_be16(out + 3, (uint16_t)plen);
    if (plen > 0u) {
        memcpy(out + 5, params, plen);
    }
    return 5u + plen;
}

static void assert_sdp_err(suf_profile_id_t prof, const uint8_t *req, size_t rlen,
                           uint16_t tid, uint16_t expected_err) {
    cap_t cap = {0};
    assert(suf_sdp_classic_handle(prof, req, rlen, 256u, cap_tx, &cap, 0x40u));
    assert(cap.count == 1u && cap.cid[0] == 0x40u);
    assert(cap.len[0] == 7u);
    assert(cap.frames[0][0] == 0x01u);
    assert(suf_read_be16(cap.frames[0] + 1) == tid);
    assert(suf_read_be16(cap.frames[0] + 3) == 2u);
    assert(suf_read_be16(cap.frames[0] + 5) == expected_err);
}

static bool buf_has_seq(const uint8_t *buf, size_t len, const uint8_t *pat, size_t plen) {
    if (plen > len) return false;
    for (size_t i = 0u; i + plen <= len; i++) {
        if (memcmp(buf + i, pat, plen) == 0) return true;
    }
    return false;
}

static void test_sdp_records_and_search(void) {
    uint8_t sw_hid[400], sw_pnp[100], uh_hid[400], uh_pnp[100];
    size_t sw_hid_len = suf_sdp_build_hid_record(SUF_PROFILE_SWITCH_PRO, sw_hid, sizeof(sw_hid));
    size_t sw_pnp_len = suf_sdp_build_pnp_record(SUF_PROFILE_SWITCH_PRO, sw_pnp, sizeof(sw_pnp));
    size_t uh_hid_len = suf_sdp_build_hid_record(SUF_PROFILE_UNIVERSAL_HID, uh_hid, sizeof(uh_hid));
    size_t uh_pnp_len = suf_sdp_build_pnp_record(SUF_PROFILE_UNIVERSAL_HID, uh_pnp, sizeof(uh_pnp));

    assert(sw_hid_len == 302u && sw_hid[0] == 0x36u && suf_read_be16(sw_hid + 1) == 299u);
    assert(sw_pnp_len == 53u && sw_pnp[0] == 0x35u && sw_pnp[1] == 51u);
    assert(uh_hid_len > 200u && uh_hid[0] == 0x36u);
    assert(uh_pnp_len == 53u);

    /* Non-Switch profiles map to Universal HID 1209:945F. */
    uint8_t st_pnp[100];
    assert(suf_sdp_build_pnp_record(SUF_PROFILE_STADIA, st_pnp, sizeof(st_pnp)) == uh_pnp_len);
    assert(memcmp(st_pnp, uh_pnp, uh_pnp_len) == 0);

    const uint8_t sw_vid_pid[] = { 0x09, 0x02, 0x01, 0x09, 0x05, 0x7E, 0x09, 0x02, 0x02, 0x09, 0x20, 0x09 };
    const uint8_t uh_vid_pid[] = { 0x09, 0x02, 0x01, 0x09, 0x12, 0x09, 0x09, 0x02, 0x02, 0x09, 0x94, 0x5F };
    const uint8_t usb_if[] = { 0x09, 0x02, 0x05, 0x09, 0x00, 0x02 };
    assert(buf_has_seq(sw_pnp, sw_pnp_len, sw_vid_pid, sizeof(sw_vid_pid)));
    assert(buf_has_seq(uh_pnp, uh_pnp_len, uh_vid_pid, sizeof(uh_vid_pid)));
    assert(buf_has_seq(sw_pnp, sw_pnp_len, usb_if, sizeof(usb_if)));

    /* Undersized output buffer returns 0 safely. */
    assert(suf_sdp_build_hid_record(SUF_PROFILE_SWITCH_PRO, sw_hid, 50u) == 0u);
    assert(suf_sdp_build_pnp_record(SUF_PROFILE_SWITCH_PRO, sw_pnp, 10u) == 0u);

    /* ServiceSearchRequest (0x02) for L2CAP 0x0100 returns both handles. */
    const uint8_t p_l2cap[] = { 0x35, 0x03, 0x19, 0x01, 0x00, 0x00, 0x05, 0x00 };
    uint8_t req[64];
    size_t rlen = build_sdp_req(req, 0x02u, 0x0011u, p_l2cap, sizeof(p_l2cap));
    cap_t cap = {0};
    assert(suf_sdp_classic_handle(SUF_PROFILE_SWITCH_PRO, req, rlen, 256u, cap_tx, &cap, 0x41u));
    assert(cap.count == 1u && cap.frames[0][0] == 0x03u);
    assert(suf_read_be16(cap.frames[0] + 5) == 2u && suf_read_be16(cap.frames[0] + 7) == 2u);
    assert(cap.frames[0][12] == 0x00u && cap.frames[0][16] == 0x01u && cap.frames[0][17] == 0x00u);

    /* Respect MaxServiceRecordCount = 1. */
    const uint8_t p_l2cap_1[] = { 0x35, 0x03, 0x19, 0x01, 0x00, 0x00, 0x01, 0x00 };
    rlen = build_sdp_req(req, 0x02u, 0x0012u, p_l2cap_1, sizeof(p_l2cap_1));
    memset(&cap, 0, sizeof(cap));
    assert(suf_sdp_classic_handle(SUF_PROFILE_SWITCH_PRO, req, rlen, 256u, cap_tx, &cap, 0x41u));
    assert(suf_read_be16(cap.frames[0] + 5) == 2u && suf_read_be16(cap.frames[0] + 7) == 1u);
    assert(cap.len[0] == 14u);

    /* Search for 0x1124 -> HID only; 0x1200 -> PnP only; 0x9999 -> none. */
    const uint8_t p_hid[] = { 0x35, 0x03, 0x19, 0x11, 0x24, 0x00, 0x04, 0x00 };
    const uint8_t p_pnp[] = { 0x35, 0x03, 0x19, 0x12, 0x00, 0x00, 0x04, 0x00 };
    const uint8_t p_unk[] = { 0x35, 0x03, 0x19, 0x99, 0x99, 0x00, 0x04, 0x00 };
    rlen = build_sdp_req(req, 0x02u, 0x0013u, p_hid, sizeof(p_hid));
    memset(&cap, 0, sizeof(cap));
    assert(suf_sdp_classic_handle(SUF_PROFILE_UNIVERSAL_HID, req, rlen, 256u, cap_tx, &cap, 0x41u));
    assert(suf_read_be16(cap.frames[0] + 5) == 1u && cap.frames[0][12] == 0x00u);

    rlen = build_sdp_req(req, 0x02u, 0x0014u, p_pnp, sizeof(p_pnp));
    memset(&cap, 0, sizeof(cap));
    assert(suf_sdp_classic_handle(SUF_PROFILE_UNIVERSAL_HID, req, rlen, 256u, cap_tx, &cap, 0x41u));
    assert(suf_read_be16(cap.frames[0] + 5) == 1u && cap.frames[0][12] == 0x01u);

    rlen = build_sdp_req(req, 0x02u, 0x0015u, p_unk, sizeof(p_unk));
    memset(&cap, 0, sizeof(cap));
    assert(suf_sdp_classic_handle(SUF_PROFILE_UNIVERSAL_HID, req, rlen, 256u, cap_tx, &cap, 0x41u));
    assert(suf_read_be16(cap.frames[0] + 5) == 0u && suf_read_be16(cap.frames[0] + 7) == 0u);

    /* Compound {0x1124, 0x0100} returns only HID (not PnP). */
    const uint8_t p_both_hid[] = { 0x35, 0x06, 0x19, 0x11, 0x24, 0x19, 0x01, 0x00, 0x00, 0x04, 0x00 };
    rlen = build_sdp_req(req, 0x02u, 0x0016u, p_both_hid, sizeof(p_both_hid));
    memset(&cap, 0, sizeof(cap));
    assert(suf_sdp_classic_handle(SUF_PROFILE_SWITCH_PRO, req, rlen, 256u, cap_tx, &cap, 0x41u));
    assert(suf_read_be16(cap.frames[0] + 5) == 1u && cap.frames[0][12] == 0x00u);
}

static void walk_attr_chunks(suf_profile_id_t prof, uint8_t pdu_id,
                             const uint8_t *prefix, size_t prefix_len,
                             uint16_t peer_mtu, const uint8_t *expected, size_t expected_len) {
    uint8_t reasm[512];
    size_t got = 0u;
    uint8_t cont[3] = { 0x00u, 0u, 0u };
    size_t cont_len = 1u;
    uint16_t tid = 1u;
    size_t chunks = 0u;

    for (;;) {
        uint8_t params[64], req[80];
        memcpy(params, prefix, prefix_len);
        memcpy(params + prefix_len, cont, cont_len);
        size_t rlen = build_sdp_req(req, pdu_id, tid++, params, prefix_len + cont_len);
        cap_t cap = {0};
        assert(suf_sdp_classic_handle(prof, req, rlen, peer_mtu, cap_tx, &cap, 0x42u));
        assert(cap.count == 1u && cap.frames[0][0] == (uint8_t)(pdu_id + 1u));
        assert(cap.len[0] <= peer_mtu);

        uint16_t chunk_len = suf_read_be16(cap.frames[0] + 5);
        assert(chunk_len <= 256u && chunk_len <= peer_mtu - 12u);
        assert(got + chunk_len <= sizeof(reasm));
        memcpy(reasm + got, cap.frames[0] + 7, chunk_len);
        got += chunk_len;
        chunks++;

        const uint8_t *cstate = cap.frames[0] + 7 + chunk_len;
        if (cstate[0] == 0x00u) {
            assert(cap.len[0] == 8u + chunk_len);
            break;
        }
        assert(cstate[0] == 0x02u && cap.len[0] == 10u + chunk_len);
        memcpy(cont, cstate, 3u);
        cont_len = 3u;
        assert(chunks < 20u);
    }
    assert(chunks >= 2u);
    assert(got == expected_len);
    assert(memcmp(reasm, expected, expected_len) == 0);
}

static void test_sdp_pagination_and_errors(void) {
    uint8_t sw_hid[400], uh_all[450];
    size_t sw_hid_len = suf_sdp_build_hid_record(SUF_PROFILE_SWITCH_PRO, sw_hid, sizeof(sw_hid));

    /* Multi-chunk ServiceAttributeRequest (0x04) with max_attr_bytes = 64. */
    const uint8_t attr_sw_64[] = {
        0x00, 0x01, 0x00, 0x00,
        0x00, 0x40,
        0x35, 0x05, 0x0A, 0x00, 0x00, 0xFF, 0xFF
    };
    walk_attr_chunks(SUF_PROFILE_SWITCH_PRO, 0x04u, attr_sw_64, sizeof(attr_sw_64), 672u, sw_hid, sw_hid_len);

    /* MTU-capped chunking when peer_mtu = 60 (cap = 48 < max_attr_bytes 256). */
    const uint8_t attr_sw_256[] = {
        0x00, 0x01, 0x00, 0x00,
        0x01, 0x00,
        0x35, 0x05, 0x0A, 0x00, 0x00, 0xFF, 0xFF
    };
    walk_attr_chunks(SUF_PROFILE_SWITCH_PRO, 0x04u, attr_sw_256, sizeof(attr_sw_256), 60u, sw_hid, sw_hid_len);

    /* Multi-chunk ServiceSearchAttributeRequest (0x06) for Universal HID + PnP. */
    uh_all[0] = 0x36u;
    size_t off = 3u;
    off += suf_sdp_build_hid_record(SUF_PROFILE_UNIVERSAL_HID, uh_all + off, sizeof(uh_all) - off);
    off += suf_sdp_build_pnp_record(SUF_PROFILE_UNIVERSAL_HID, uh_all + off, sizeof(uh_all) - off);
    suf_write_be16(uh_all + 1, (uint16_t)(off - 3u));
    const uint8_t ssa_l2cap_64[] = {
        0x35, 0x03, 0x19, 0x01, 0x00,
        0x00, 0x40,
        0x35, 0x05, 0x0A, 0x00, 0x00, 0xFF, 0xFF
    };
    walk_attr_chunks(SUF_PROFILE_UNIVERSAL_HID, 0x06u, ssa_l2cap_64, sizeof(ssa_l2cap_64), 672u, uh_all, off);

    /* Error 0x0002: invalid service record handle. */
    uint8_t req[64];
    const uint8_t bad_handle[] = {
        0x00, 0x01, 0x99, 0x99, 0x00, 0x40,
        0x35, 0x05, 0x0A, 0x00, 0x00, 0xFF, 0xFF, 0x00
    };
    size_t rlen = build_sdp_req(req, 0x04u, 0x0020u, bad_handle, sizeof(bad_handle));
    assert_sdp_err(SUF_PROFILE_SWITCH_PRO, req, rlen, 0x0020u, 0x0002u);

    /* Error 0x0003: malformed syntax (truncated DE, wrong param_len, unknown PDU). */
    const uint8_t trunc_de[] = { 0x35, 0x0A, 0x19, 0x11, 0x24, 0x00, 0x01, 0x00 };
    rlen = build_sdp_req(req, 0x02u, 0x0021u, trunc_de, sizeof(trunc_de));
    assert_sdp_err(SUF_PROFILE_SWITCH_PRO, req, rlen, 0x0021u, 0x0003u);

    const uint8_t bad_len[] = { 0x02, 0x00, 0x22, 0x00, 0x10, 0x00 };
    assert_sdp_err(SUF_PROFILE_SWITCH_PRO, bad_len, sizeof(bad_len), 0x0022u, 0x0003u);

    const uint8_t unk_pdu[] = { 0x08, 0x00, 0x23, 0x00, 0x00 };
    assert_sdp_err(SUF_PROFILE_SWITCH_PRO, unk_pdu, sizeof(unk_pdu), 0x0023u, 0x0003u);

    /* Error 0x0005: bad continuation state (wrong length, offset >= full_len, cont on 0x02). */
    const uint8_t bad_cont_len[] = {
        0x00, 0x01, 0x00, 0x00, 0x00, 0x40,
        0x35, 0x05, 0x0A, 0x00, 0x00, 0xFF, 0xFF, 0x01, 0xAA
    };
    rlen = build_sdp_req(req, 0x04u, 0x0024u, bad_cont_len, sizeof(bad_cont_len));
    assert_sdp_err(SUF_PROFILE_SWITCH_PRO, req, rlen, 0x0024u, 0x0005u);

    const uint8_t bad_cont_off[] = {
        0x00, 0x01, 0x00, 0x00, 0x00, 0x40,
        0x35, 0x05, 0x0A, 0x00, 0x00, 0xFF, 0xFF, 0x02, 0x09, 0x00
    };
    rlen = build_sdp_req(req, 0x04u, 0x0025u, bad_cont_off, sizeof(bad_cont_off));
    assert_sdp_err(SUF_PROFILE_SWITCH_PRO, req, rlen, 0x0025u, 0x0005u);

    const uint8_t cont_on_search[] = {
        0x35, 0x03, 0x19, 0x11, 0x24, 0x00, 0x04, 0x02, 0x00, 0x01
    };
    rlen = build_sdp_req(req, 0x02u, 0x0026u, cont_on_search, sizeof(cont_on_search));
    assert_sdp_err(SUF_PROFILE_SWITCH_PRO, req, rlen, 0x0026u, 0x0005u);

    /* peer_mtu <= 12 fails safely without TX. */
    cap_t cap = {0};
    assert(!suf_sdp_classic_handle(SUF_PROFILE_SWITCH_PRO, req, rlen, 12u, cap_tx, &cap, 0x40u));
    assert(cap.count == 0u);
}

static void test_hid_control_protocol_and_lifecycle(void) {
    suf_profile_runtime_t rt = { .battery_pct = 75u, .charging = true, .bt_connected = true };
    suf_haptics_ctx_t hap;
    suf_haptics_init(&hap);
    suf_hid_classic_t hid;
    suf_hid_classic_init(&hid, SUF_PROFILE_UNIVERSAL_HID, &rt, &hap);
    suf_input_state_t in = { .buttons = SUF_BTN_A | SUF_BTN_DPAD_UP, .lx = 10000, .lt = 40000u };

    cap_t cap = {0};
    const uint8_t get_proto[] = { 0x60u };
    assert(suf_hid_classic_on_control(&hid, get_proto, 1u, 0x51u, 672u, cap_tx, &cap, &in, 10u));
    assert(cap.count == 1u && cap.len[0] == 2u && cap.frames[0][0] == 0xA0u && cap.frames[0][1] == 1u);

    const uint8_t set_boot[] = { 0x70u };
    memset(&cap, 0, sizeof(cap));
    assert(suf_hid_classic_on_control(&hid, set_boot, 1u, 0x51u, 672u, cap_tx, &cap, &in, 11u));
    assert(cap.frames[0][0] == 0x00u && hid.protocol_mode == 0u);

    const uint8_t set_bad_proto[] = { 0x72u };
    memset(&cap, 0, sizeof(cap));
    assert(suf_hid_classic_on_control(&hid, set_bad_proto, 1u, 0x51u, 672u, cap_tx, &cap, &in, 12u));
    assert(cap.frames[0][0] == 0x04u && hid.protocol_mode == 0u);

    /* GET_REPORT input 0x41 (valid & invalid report ID) + feature 0x43. */
    const uint8_t get_in_ok[] = { 0x41u, 0x01u };
    memset(&cap, 0, sizeof(cap));
    assert(suf_hid_classic_on_control(&hid, get_in_ok, 2u, 0x51u, 672u, cap_tx, &cap, &in, 13u));
    assert(cap.len[0] == 17u && cap.frames[0][0] == 0xA1u && cap.frames[0][1] == 0x01u);
    assert(cap.frames[0][14] == (uint8_t)(75u | 0x80u));

    const uint8_t get_in_bad[] = { 0x41u, 0x77u };
    memset(&cap, 0, sizeof(cap));
    assert(suf_hid_classic_on_control(&hid, get_in_bad, 2u, 0x51u, 672u, cap_tx, &cap, &in, 14u));
    assert(cap.len[0] == 1u && cap.frames[0][0] == 0x02u);

    const uint8_t get_in_sized[] = { 0x49u, 0x01u, 0x08u, 0x00u };
    memset(&cap, 0, sizeof(cap));
    assert(suf_hid_classic_on_control(&hid, get_in_sized, 4u, 0x51u, 672u, cap_tx, &cap, &in, 15u));
    assert(cap.len[0] == 9u && cap.frames[0][0] == 0xA1u);

    /* SET_REPORT output 0x52 triggers Universal HID rumble; bad report returns 0x04. */
    const uint8_t set_out_ok[] = { 0x52u, 0x02u, 0x34u, 0x12u, 0x78u, 0x56u };
    memset(&cap, 0, sizeof(cap));
    assert(suf_hid_classic_on_control(&hid, set_out_ok, sizeof(set_out_ok), 0x51u, 672u, cap_tx, &cap, &in, 20u));
    assert(cap.frames[0][0] == 0x00u);
    assert(hap.raw_left == 0x1234u && hap.raw_right == 0x5678u && hid.rx_output_count == 1u);

    const uint8_t set_out_bad[] = { 0x52u, 0x99u, 0x00u };
    memset(&cap, 0, sizeof(cap));
    assert(suf_hid_classic_on_control(&hid, set_out_bad, sizeof(set_out_bad), 0x51u, 672u, cap_tx, &cap, &in, 21u));
    assert(cap.frames[0][0] == 0x04u);

    /* SUSPEND drops sends; EXIT_SUSPEND resumes; VIRTUAL_CABLE_UNPLUG stops motors. */
    const uint8_t susp[] = { 0x13u };
    const uint8_t exit_susp[] = { 0x14u };
    const uint8_t unplug[] = { 0x15u };
    assert(suf_hid_classic_on_control(&hid, susp, 1u, 0x51u, 672u, cap_tx, &cap, &in, 22u));
    assert(hid.suspended);
    memset(&cap, 0, sizeof(cap));
    assert(!suf_hid_classic_send_input(&hid, &in, 0x52u, 672u, cap_tx, &cap));
    assert(hid.tx_drop_count == 1u && cap.count == 0u);

    assert(suf_hid_classic_on_control(&hid, exit_susp, 1u, 0x51u, 672u, cap_tx, &cap, &in, 23u));
    assert(suf_hid_classic_send_input(&hid, &in, 0x52u, 672u, cap_tx, &cap));
    assert(hid.tx_input_count == 1u && cap.len[0] == 17u);

    assert(suf_hid_classic_on_control(&hid, unplug, 1u, 0x51u, 672u, cap_tx, &cap, &in, 24u));
    assert(hid.unplug_requested && !hap.active);

    /* DS4 Feature 0xA3 and Stadia battery 0x04 work over GET_REPORT. */
    suf_hid_classic_init(&hid, SUF_PROFILE_DS4, &rt, &hap);
    const uint8_t ds4_a3[] = { 0x43u, 0xA3u };
    memset(&cap, 0, sizeof(cap));
    assert(suf_hid_classic_on_control(&hid, ds4_a3, 2u, 0x51u, 672u, cap_tx, &cap, &in, 30u));
    assert(cap.len[0] == 50u && cap.frames[0][0] == 0xA3u && cap.frames[0][1] == 0xA3u);

    /* DS4 LED-only output preserves active rumble. */
    const uint8_t ds4_rumble[] = { 0xA2u, 0x05u, 0x01u, 0x00u, 0x00u, 0x10u, 0x80u, 0u, 0u, 0u, 0u, 0u };
    const uint8_t ds4_led[] = { 0xA2u, 0x05u, 0x02u, 0x00u, 0x00u, 0x00u, 0x00u, 11u, 22u, 33u, 0u, 0u };
    assert(suf_hid_classic_on_interrupt(&hid, ds4_rumble, sizeof(ds4_rumble), &in, 31u));
    assert(hap.raw_left == 0x80u * 257u && hap.raw_right == 0x10u * 257u);
    assert(suf_hid_classic_on_interrupt(&hid, ds4_led, sizeof(ds4_led), &in, 32u));
    assert(hap.raw_left == 0x80u * 257u && hid.last_led_cue.valid && hid.last_led_cue.r == 11u);

    suf_hid_classic_init(&hid, SUF_PROFILE_STADIA, &rt, &hap);
    const uint8_t st_bat[] = { 0x41u, 0x04u };
    memset(&cap, 0, sizeof(cap));
    assert(suf_hid_classic_on_control(&hid, st_bat, 2u, 0x51u, 672u, cap_tx, &cap, &in, 33u));
    assert(cap.len[0] == 3u && cap.frames[0][0] == 0xA1u && cap.frames[0][1] == 0x04u);

    /* XInput falls back cleanly to Universal HID. */
    suf_hid_classic_init(&hid, SUF_PROFILE_XINPUT, &rt, &hap);
    assert(hid.profile == SUF_PROFILE_UNIVERSAL_HID);
}

static void test_switch_pro_handshake_and_rumble(void) {
    suf_profile_runtime_t rt = {
        .battery_pct = 90u,
        .charging = false,
        .bt_connected = true,
        .mac = { 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF }
    };
    suf_haptics_ctx_t hap;
    suf_haptics_init(&hap);
    suf_hid_classic_t hid;
    suf_hid_classic_init(&hid, SUF_PROFILE_SWITCH_PRO, &rt, &hap);
    assert(rt.input_mode == 0x3Fu);

    suf_input_state_t in = {
        .buttons = SUF_BTN_B | SUF_BTN_A | SUF_BTN_DPAD_RIGHT,
        .lx = 0, .ly = 0, .rx = 0, .ry = 0,
        .lt = 40000u, .rt = 0u
    };

    /* Initial 0x3F report is 13 bytes with A1 header. */
    cap_t cap = {0};
    assert(suf_hid_classic_send_input(&hid, &in, 0x62u, 672u, cap_tx, &cap));
    assert(cap.count == 1u && cap.len[0] == 13u);
    assert(cap.frames[0][0] == 0xA1u && cap.frames[0][1] == 0x3Fu);
    uint16_t btns = suf_read_le16(cap.frames[0] + 2);
    assert((btns & ((1u << 0) | (1u << 1) | (1u << 6))) == ((1u << 0) | (1u << 1) | (1u << 6)));
    assert(cap.frames[0][4] == 2u); /* Right hat */
    assert(suf_read_le16(cap.frames[0] + 5) == (uint16_t)(2048u << 4));
    assert(suf_read_le16(cap.frames[0] + 7) == (uint16_t)((4095u - 2048u) << 4));

    /* Subcmd 0x01 -> ACK 0x81, data 0x03. */
    uint8_t sc01[13] = { 0xA2, 0x01, 0x00, 0,0,0,0, 0,0,0,0, 0x01, 0x01 };
    assert(suf_hid_classic_on_interrupt(&hid, sc01, sizeof(sc01), &in, 100u));
    assert(hid.subcmd_pending);
    memset(&cap, 0, sizeof(cap));
    assert(suf_hid_classic_pump(&hid, 0x62u, 672u, cap_tx, &cap));
    assert(!hid.subcmd_pending && cap.len[0] == 50u);
    assert(cap.frames[0][0] == 0xA1u && cap.frames[0][1] == 0x21u);
    assert(cap.frames[0][14] == 0x81u && cap.frames[0][15] == 0x01u && cap.frames[0][16] == 0x03u);
    /* Live button state copied into 0x21 reply byte 4 (right buttons: A|B). */
    assert((cap.frames[0][4] & 0x0Cu) == 0x0Cu);

    /* Subcmd 0x02 -> Device info with MAC. */
    uint8_t sc02[12] = { 0xA2, 0x01, 0x01, 0,0,0,0, 0,0,0,0, 0x02 };
    assert(suf_hid_classic_on_interrupt(&hid, sc02, sizeof(sc02), &in, 101u));
    memset(&cap, 0, sizeof(cap));
    assert(suf_hid_classic_pump(&hid, 0x62u, 672u, cap_tx, &cap));
    assert(cap.frames[0][14] == 0x82u && cap.frames[0][15] == 0x02u);
    assert(memcmp(cap.frames[0] + 20, rt.mac, 6u) == 0);

    /* Subcmd 0x10 -> SPI read 0x603D (18 bytes factory stick cal). */
    uint8_t sc10[17] = { 0xA2, 0x01, 0x02, 0,0,0,0, 0,0,0,0, 0x10, 0x3D, 0x60, 0x00, 0x00, 18u };
    assert(suf_hid_classic_on_interrupt(&hid, sc10, sizeof(sc10), &in, 102u));
    memset(&cap, 0, sizeof(cap));
    assert(suf_hid_classic_pump(&hid, 0x62u, 672u, cap_tx, &cap));
    assert(cap.frames[0][14] == 0x90u && cap.frames[0][15] == 0x10u);
    assert(suf_read_le32(cap.frames[0] + 16) == 0x603Du && cap.frames[0][20] == 18u);
    assert(cap.frames[0][21] == 0x40u && cap.frames[0][24] == 0x00u && cap.frames[0][25] == 0x08u);

    /* Subcmd 0x03 0x30 -> full 50-byte 0x30 report mode; send_input drains pending reply first. */
    uint8_t sc03[13] = { 0xA2, 0x01, 0x03, 0,0,0,0, 0,0,0,0, 0x03, 0x30 };
    assert(suf_hid_classic_on_interrupt(&hid, sc03, sizeof(sc03), &in, 103u));
    assert(rt.input_mode == 0x30u);
    memset(&cap, 0, sizeof(cap));
    assert(suf_hid_classic_send_input(&hid, &in, 0x62u, 672u, cap_tx, &cap));
    assert(cap.count == 2u);
    assert(cap.len[0] == 50u && cap.frames[0][1] == 0x21u && cap.frames[0][14] == 0x80u);
    assert(cap.len[1] == 50u && cap.frames[1][1] == 0x30u);
    assert(cap.frames[1][3] == (uint8_t)(4u << 5)); /* 90% => level 4, not charging */

    /* Subcmd 0x48 0x01 enables HD rumble; 0x10 drives it. */
    uint8_t sc48_on[13] = { 0xA2, 0x01, 0x04, 0,0,0,0, 0,0,0,0, 0x48, 0x01 };
    assert(suf_hid_classic_on_interrupt(&hid, sc48_on, sizeof(sc48_on), &in, 104u));
    assert(rt.rumble_enabled);
    uint8_t r10[11] = { 0xA2, 0x10, 0x05, 0x00, 0xC8, 0x40, 0x40, 0x00, 0x64, 0x40, 0x40 };
    assert(suf_hid_classic_on_interrupt(&hid, r10, sizeof(r10), &in, 105u));
    assert(hap.active && hap.raw_left == 65535u && hap.raw_right == 32767u);

    /* Interleaved 0x01 LED subcmd with all-zero piggyback rumble does NOT clip active rumble. */
    uint8_t sc30[13] = { 0xA2, 0x01, 0x06, 0,0,0,0, 0,0,0,0, 0x30, 0x03 };
    assert(suf_hid_classic_on_interrupt(&hid, sc30, sizeof(sc30), &in, 106u));
    assert(hap.active && hap.raw_left == 65535u && hid.last_led_cue.player_led == 2u);
    memset(&cap, 0, sizeof(cap));
    assert(suf_hid_classic_pump(&hid, 0x62u, 672u, cap_tx, &cap));
    assert(cap.frames[0][14] == 0x80u && cap.frames[0][15] == 0x30u);

    /* Explicit 0x48 0x00 disables AND immediately stops rumble. */
    uint8_t sc48_off[13] = { 0xA2, 0x01, 0x07, 0,0,0,0, 0,0,0,0, 0x48, 0x00 };
    assert(suf_hid_classic_on_interrupt(&hid, sc48_off, sizeof(sc48_off), &in, 107u));
    assert(!rt.rumble_enabled && !hap.active && hap.raw_left == 0u && hap.raw_right == 0u);

    /* 0x10 rumble while disabled stays zero. */
    assert(suf_hid_classic_on_interrupt(&hid, r10, sizeof(r10), &in, 108u));
    assert(!hap.active && hap.raw_left == 0u);

    /* MTU smaller than 50 bytes drops pending 0x21 and 0x30 cleanly. */
    assert(suf_hid_classic_on_interrupt(&hid, sc03, sizeof(sc03), &in, 109u));
    assert(!suf_hid_classic_send_input(&hid, &in, 0x62u, 30u, cap_tx, &cap));
    assert(!hid.subcmd_pending && hid.tx_drop_count == 2u);
}

int main(void) {
    test_sdp_records_and_search();
    test_sdp_pagination_and_errors();
    test_hid_control_protocol_and_lifecycle();
    test_switch_pro_handshake_and_rumble();
    puts("PASS: 4 test groups (bt classic sdp + hidp)");
    return 0;
}
