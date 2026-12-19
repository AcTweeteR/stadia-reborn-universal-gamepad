/* SPDX-License-Identifier: MIT */
#include "profile.h"

static size_t xinput_encode_input(
    const suf_input_state_t *s,
    suf_profile_runtime_t *rt,
    uint8_t *buf,
    size_t max_len) {
    (void)rt;
    if (max_len < 20u) {
        return 0u;
    }
    suf_memset(buf, 0u, 20u);
    buf[0] = 0x00u;
    buf[1] = 0x14u;

    uint8_t b2 = 0u;
    if (s->buttons & SUF_BTN_DPAD_UP)    b2 |= (1u << 0);
    if (s->buttons & SUF_BTN_DPAD_DOWN)  b2 |= (1u << 1);
    if (s->buttons & SUF_BTN_DPAD_LEFT)  b2 |= (1u << 2);
    if (s->buttons & SUF_BTN_DPAD_RIGHT) b2 |= (1u << 3);
    if (s->buttons & SUF_BTN_MENU)       b2 |= (1u << 4);
    if (s->buttons & SUF_BTN_OPTIONS)    b2 |= (1u << 5);
    if (s->buttons & SUF_BTN_L3)         b2 |= (1u << 6);
    if (s->buttons & SUF_BTN_R3)         b2 |= (1u << 7);

    uint8_t b3 = 0u;
    if (s->buttons & SUF_BTN_L1)         b3 |= (1u << 0);
    if (s->buttons & SUF_BTN_R1)         b3 |= (1u << 1);
    if (s->buttons & SUF_BTN_STADIA)     b3 |= (1u << 2);
    if (s->buttons & SUF_BTN_A)          b3 |= (1u << 4);
    if (s->buttons & SUF_BTN_B)          b3 |= (1u << 5);
    if (s->buttons & SUF_BTN_X)          b3 |= (1u << 6);
    if (s->buttons & SUF_BTN_Y)          b3 |= (1u << 7);

    buf[2] = b2;
    buf[3] = b3;
    buf[4] = (uint8_t)(s->lt >> 8);
    buf[5] = (uint8_t)(s->rt >> 8);

    suf_write_le16(buf + 6,  (uint16_t)s->lx);
    suf_write_le16(buf + 8,  (uint16_t)s->ly);
    suf_write_le16(buf + 10, (uint16_t)s->rx);
    suf_write_le16(buf + 12, (uint16_t)s->ry);
    return 20u;
}

static bool xinput_decode_output(
    const uint8_t *buf,
    size_t len,
    suf_profile_runtime_t *rt,
    suf_haptics_cmd_t *haptics_out,
    suf_led_cue_t *led_out) {
    (void)rt;
    if (len >= 8u && buf[0] == 0x00u && buf[1] == 0x08u) {
        if (haptics_out != NULL) {
            haptics_out->left_heavy = (uint16_t)((uint16_t)buf[3] * 257u);
            haptics_out->right_light = (uint16_t)((uint16_t)buf[4] * 257u);
        }
        return true;
    }
    if (len >= 3u && buf[0] == 0x01u && buf[1] == 0x03u) {
        if (led_out != NULL) {
            suf_memset(led_out, 0u, sizeof(*led_out));
            led_out->valid = true;
            /* Standard XInput player LED patterns (0x06..0x09 = P1..P4 steady, 0x02..0x05 = blink). */
            uint8_t pat = buf[2];
            if (pat >= 0x06u && pat <= 0x09u) {
                led_out->player_led = (uint8_t)(pat - 0x05u);
            } else if (pat >= 0x02u && pat <= 0x05u) {
                led_out->player_led = (uint8_t)(pat - 0x01u);
                led_out->flash_on = 1u;
            }
        }
        return true;
    }
    return false;
}

const suf_profile_ops_t suf_profile_xinput_ops = {
    .id = SUF_PROFILE_XINPUT,
    .name = "XInput",
    .vid = 0x045Eu,
    .pid = 0x02F0u,
    .encode_input = xinput_encode_input,
    .decode_output = xinput_decode_output
};
