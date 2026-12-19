/* SPDX-License-Identifier: MIT */
#include "profile.h"

static size_t uhid_encode_input(
    const suf_input_state_t *s,
    suf_profile_runtime_t *rt,
    uint8_t *buf,
    size_t max_len) {
    if (max_len < 16u) {
        return 0u;
    }
    suf_memset(buf, 0u, 16u);
    buf[0] = 0x01u; /* Report ID 0x01 */

    uint32_t btns = s->buttons & SUF_BTN_ALL_MASK;
    buf[1] = (uint8_t)(btns & 0xFFu);
    buf[2] = (uint8_t)((btns >> 8) & 0xFFu);
    buf[3] = (uint8_t)((btns >> 16) & 0x01u);
    buf[4] = suf_dpad_to_hat(btns);

    buf[5] = suf_axis_to_u8(s->lx, false);
    buf[6] = suf_axis_to_u8(s->ly, true);
    buf[7] = suf_axis_to_u8(s->rx, false);
    buf[8] = suf_axis_to_u8(s->ry, true);

    suf_write_le16(buf + 9,  s->lt);
    suf_write_le16(buf + 11, s->rt);

    if (rt != NULL) {
        buf[13] = (uint8_t)((rt->battery_pct <= 100u ? rt->battery_pct : 100u) & 0x7Fu);
        if (rt->charging) {
            buf[13] |= 0x80u;
        }
        buf[14] = rt->bt_connected ? 0x01u : 0x00u;
    }
    return 16u;
}

static bool uhid_decode_output(
    const uint8_t *buf,
    size_t len,
    suf_profile_runtime_t *rt,
    suf_haptics_cmd_t *haptics_out,
    suf_led_cue_t *led_out) {
    (void)rt;
    (void)led_out;
    if (len >= 5u && buf[0] == 0x02u) {
        if (haptics_out != NULL) {
            haptics_out->left_heavy = suf_read_le16(buf + 1);
            haptics_out->right_light = suf_read_le16(buf + 3);
        }
        return true;
    }
    return false;
}

const suf_profile_ops_t suf_profile_universal_hid_ops = {
    .id = SUF_PROFILE_UNIVERSAL_HID,
    .name = "Universal HID",
    .vid = 0x1209u,
    .pid = 0x945Fu, /* SUF Universal HID (aligned with usb_descriptors.c / usb_ids.py) */
    .encode_input = uhid_encode_input,
    .decode_output = uhid_decode_output
};
