/* SPDX-License-Identifier: MIT */
#include "profile.h"

static size_t ds4_encode_input(
    const suf_input_state_t *s,
    suf_profile_runtime_t *rt,
    uint8_t *buf,
    size_t max_len) {
    if (max_len < 64u) {
        return 0u;
    }
    suf_memset(buf, 0u, 64u);
    buf[0] = 0x01u; /* DS4 USB Input Report ID */
    buf[1] = suf_axis_to_u8(s->lx, false);
    buf[2] = suf_axis_to_u8(s->ly, true);
    buf[3] = suf_axis_to_u8(s->rx, false);
    buf[4] = suf_axis_to_u8(s->ry, true);

    uint8_t b5 = suf_dpad_to_hat(s->buttons) & 0x0Fu;
    if (s->buttons & SUF_BTN_X) b5 |= (1u << 4); /* Square */
    if (s->buttons & SUF_BTN_A) b5 |= (1u << 5); /* Cross */
    if (s->buttons & SUF_BTN_B) b5 |= (1u << 6); /* Circle */
    if (s->buttons & SUF_BTN_Y) b5 |= (1u << 7); /* Triangle */
    buf[5] = b5;

    uint8_t b6 = 0u;
    if (s->buttons & SUF_BTN_L1)      b6 |= (1u << 0);
    if (s->buttons & SUF_BTN_R1)      b6 |= (1u << 1);
    if (s->lt >= 16384u)              b6 |= (1u << 2); /* L2 digital */
    if (s->rt >= 16384u)              b6 |= (1u << 3); /* R2 digital */
    if (s->buttons & SUF_BTN_OPTIONS) b6 |= (1u << 4); /* Share */
    if (s->buttons & SUF_BTN_MENU)    b6 |= (1u << 5); /* Options */
    if (s->buttons & SUF_BTN_L3)      b6 |= (1u << 6);
    if (s->buttons & SUF_BTN_R3)      b6 |= (1u << 7);
    buf[6] = b6;

    uint8_t b7 = (rt != NULL) ? (uint8_t)((rt->counter++ & 0x3Fu) << 2) : 0u;
    if (s->buttons & SUF_BTN_STADIA)  b7 |= (1u << 0); /* PS */
    if (s->buttons & SUF_BTN_CAPTURE) b7 |= (1u << 1); /* Touchpad click */
    buf[7] = b7;

    buf[8] = (uint8_t)(s->lt >> 8);
    buf[9] = (uint8_t)(s->rt >> 8);

    /* Byte 30: battery level (0..10) + cable bit (0x10). */
    uint8_t pct = (rt != NULL) ? rt->battery_pct : 100u;
    uint8_t level = (uint8_t)(pct / 10u);
    if (level > 10u) level = 10u;
    bool cable = (rt == NULL) || (!rt->bt_connected) || rt->charging;
    buf[30] = (uint8_t)((cable ? 0x10u : 0x00u) | level);

    /* Touchpad inactive flags (no finger pressed). */
    buf[35] = 0x80u;
    buf[39] = 0x80u;
    return 64u;
}

static bool ds4_decode_output(
    const uint8_t *buf,
    size_t len,
    suf_profile_runtime_t *rt,
    suf_haptics_cmd_t *haptics_out,
    suf_led_cue_t *led_out) {
    (void)rt;
    if (len < 11u || buf[0] != 0x05u) {
        return false;
    }
    uint8_t flags = buf[1];
    if ((flags & 0x01u) != 0u && haptics_out != NULL) {
        /* DS4: byte 4 = right (weak), byte 5 = left (strong). */
        haptics_out->right_light = (uint16_t)((uint16_t)buf[4] * 257u);
        haptics_out->left_heavy = (uint16_t)((uint16_t)buf[5] * 257u);
    }
    if (((flags & 0x02u) != 0u || (flags & 0x04u) != 0u) && led_out != NULL) {
        suf_memset(led_out, 0u, sizeof(*led_out));
        led_out->valid = true;
        led_out->r = buf[6];
        led_out->g = buf[7];
        led_out->b = buf[8];
        led_out->flash_on = buf[9];
        led_out->flash_off = buf[10];
    }
    return true;
}

size_t suf_ds4_get_feature_report(
    uint8_t report_id,
    const suf_profile_runtime_t *rt,
    uint8_t *buf, size_t max_len) {
    if (buf == NULL) {
        return 0u;
    }
    switch (report_id) {
    case 0x02u: /* Calibration (37 bytes) */
        if (max_len < 37u) return 0u;
        suf_memset(buf, 0u, 37u);
        buf[0] = 0x02u;
        /* Nominal +/-0x2000 gyro & accel endpoints so hosts never divide by zero. */
        suf_write_le16(buf + 13, 0x2000u);
        suf_write_le16(buf + 15, 0xE000u);
        suf_write_le16(buf + 19, 0x2000u);
        suf_write_le16(buf + 21, 0xE000u);
        suf_write_le16(buf + 25, 0x2000u);
        suf_write_le16(buf + 27, 0xE000u);
        suf_write_le16(buf + 29, 0x2000u);
        suf_write_le16(buf + 31, 0xE000u);
        suf_write_le16(buf + 33, 0x2000u);
        suf_write_le16(buf + 35, 0xE000u);
        return 37u;
    case 0x12u: /* BT MAC pairing info (16 bytes) */
        if (max_len < 16u) return 0u;
        suf_memset(buf, 0u, 16u);
        buf[0] = 0x12u;
        if (rt != NULL) {
            suf_memcpy(buf + 1, rt->mac, 6u);
        }
        buf[7] = 0x08u;
        buf[8] = 0x25u;
        return 16u;
    case 0xA3u: /* Firmware version/date (49 bytes) */
        if (max_len < 49u) return 0u;
        suf_memset(buf, 0u, 49u);
        buf[0] = 0xA3u;
        suf_memcpy(buf + 1, "SUF-0.1.0", 9u);
        buf[35] = SUF_FW_VERSION_MAJOR;
        buf[36] = SUF_FW_VERSION_MINOR;
        buf[37] = SUF_FW_VERSION_PATCH;
        return 49u;
    case 0xF2u: /* Status / build (16 bytes) */
        if (max_len < 16u) return 0u;
        suf_memset(buf, 0u, 16u);
        buf[0] = 0xF2u;
        buf[1] = 0x64u;
        buf[2] = 0x03u;
        return 16u;
    default:
        return 0u;
    }
}

const suf_profile_ops_t suf_profile_ds4_ops = {
    .id = SUF_PROFILE_DS4,
    .name = "DualShock 4",
    .vid = 0x054Cu,
    .pid = 0x09CCu,
    .encode_input = ds4_encode_input,
    .decode_output = ds4_decode_output
};
