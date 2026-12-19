/* SPDX-License-Identifier: MIT */
#include "profile.h"

static size_t stadia_encode_input(
    const suf_input_state_t *s,
    suf_profile_runtime_t *rt,
    uint8_t *buf,
    size_t max_len) {
    if (max_len < 11u) {
        return 0u;
    }
    buf[0] = 0x03u; /* Google Stadia Input Report ID */
    buf[1] = suf_dpad_to_hat(s->buttons);

    uint8_t b2 = 0u;
    if (s->buttons & SUF_BTN_CAPTURE)   b2 |= (1u << 0);
    if (s->buttons & SUF_BTN_ASSISTANT) b2 |= (1u << 1);
    if (s->lt >= 32768u)                b2 |= (1u << 2); /* L2 digital */
    if (s->rt >= 32768u)                b2 |= (1u << 3); /* R2 digital */
    if (s->buttons & SUF_BTN_STADIA)    b2 |= (1u << 4);
    if (s->buttons & SUF_BTN_MENU)      b2 |= (1u << 5);
    if (s->buttons & SUF_BTN_OPTIONS)   b2 |= (1u << 6);
    if (s->buttons & SUF_BTN_R3)        b2 |= (1u << 7);

    uint8_t b3 = 0u;
    if (s->buttons & SUF_BTN_L3)        b3 |= (1u << 0);
    if (s->buttons & SUF_BTN_R1)        b3 |= (1u << 1);
    if (s->buttons & SUF_BTN_L1)        b3 |= (1u << 2);
    if (s->buttons & SUF_BTN_Y)         b3 |= (1u << 3);
    if (s->buttons & SUF_BTN_X)         b3 |= (1u << 4);
    if (s->buttons & SUF_BTN_B)         b3 |= (1u << 5);
    if (s->buttons & SUF_BTN_A)         b3 |= (1u << 6);

    buf[2] = b2;
    buf[3] = b3;
    buf[4] = suf_axis_to_u8(s->lx, false);
    buf[5] = suf_axis_to_u8(s->ly, true);
    buf[6] = suf_axis_to_u8(s->rx, false);
    buf[7] = suf_axis_to_u8(s->ry, true);
    buf[8] = (uint8_t)(s->lt >> 8);
    buf[9] = (uint8_t)(s->rt >> 8);
    /* The USB axes range from 1 through 255. Zero is valid for triggers. */
    for (unsigned i = 4; i <= 7; ++i) if (!buf[i]) buf[i] = 1u;
    uint8_t keys = rt ? rt->inline_buttons : 0u;
    buf[10] = (uint8_t)(((keys >> 1) & 3u) | ((keys & 1u) << 2));
    return 11u;
}

size_t suf_stadia_encode_battery(uint8_t pct, bool charging, uint8_t *buf, size_t max_len) {
    if (buf == NULL || max_len < 2u) {
        return 0u;
    }
    if (pct > 100u) {
        pct = 100u;
    }
    buf[0] = 0x04u;
    buf[1] = (uint8_t)(pct | (charging ? 0x80u : 0x00u));
    return 2u;
}

static bool stadia_decode_output(
    const uint8_t *buf,
    size_t len,
    suf_profile_runtime_t *rt,
    suf_haptics_cmd_t *haptics_out,
    suf_led_cue_t *led_out) {
    (void)rt;
    (void)led_out;
    /* Linux hid-google-stadiaff Report ID 0x05: [0x05, strong_lo, strong_hi, weak_lo, weak_hi]. */
    if (len >= 5u && buf[0] == 0x05u) {
        if (haptics_out != NULL) {
            haptics_out->left_heavy = suf_read_le16(buf + 1);
            haptics_out->right_light = suf_read_le16(buf + 3);
        }
        return true;
    }
    return false;
}

const suf_profile_ops_t suf_profile_stadia_ops = {
    .id = SUF_PROFILE_STADIA,
    .name = "Stadia HID",
    .vid = 0x18D1u,
    .pid = 0x9400u,
    .encode_input = stadia_encode_input,
    .decode_output = stadia_decode_output
};
