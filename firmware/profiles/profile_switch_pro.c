/* SPDX-License-Identifier: MIT */
#include "profile.h"
#include "../haptics/haptics.h"

/* Virtual SPI factory calibration & parameters (0x6000..0x60AF). */
static const uint8_t k_spi_6000[16] = {
    'X', 'A', 'W', '1', '0', '0', '0', '0', '0', '0', '0', '0', '0', '1', 0x00u, 0x00u
};
static const uint8_t k_spi_6012[1] = { 0x03u }; /* Pro Controller type */

/* Left/Right factory stick calibration at 0x603D (18 bytes). */
static const uint8_t k_spi_603d[18] = {
    /* Left stick: max-above, center, max-below around 2048 (+/-1600) */
    0x40u, 0x06u, 0x64u, 0x00u, 0x08u, 0x80u, 0x40u, 0x06u, 0x64u,
    /* Right stick: */
    0x00u, 0x08u, 0x80u, 0x40u, 0x06u, 0x64u, 0x40u, 0x06u, 0x64u
};

/* Body, buttons, left grip, right grip RGB colors at 0x6050 (12 bytes). */
static const uint8_t k_spi_6050[12] = {
    0x32u, 0x32u, 0x32u, /* Body: charcoal */
    0xFFu, 0xFFu, 0xFFu, /* Buttons: white */
    0x20u, 0x20u, 0x20u, /* Left grip */
    0x20u, 0x20u, 0x20u  /* Right grip */
};

/* 6-axis horizontal offset at 0x6080 (6 bytes). */
static const uint8_t k_spi_6080[6] = {
    0x50u, 0xFDu, 0x00u, 0x00u, 0xC6u, 0x0Fu
};

/* Stick parameters 0x6086 and 0x6098 (18 bytes each). */
static const uint8_t k_spi_stick_params[18] = {
    0x0Fu, 0x30u, 0x61u, 0xAEu, 0x90u, 0xD9u, 0xD4u, 0x14u, 0x54u,
    0x41u, 0x15u, 0x54u, 0xC7u, 0x79u, 0x9Cu, 0x33u, 0x36u, 0x63u
};

static uint8_t spi_read_byte(uint32_t addr) {
    if (addr >= 0x6000u && addr < 0x6000u + sizeof(k_spi_6000)) {
        return k_spi_6000[addr - 0x6000u];
    }
    if (addr == 0x6012u) {
        return k_spi_6012[0];
    }
    if (addr >= 0x603Du && addr < 0x603Du + sizeof(k_spi_603d)) {
        return k_spi_603d[addr - 0x603Du];
    }
    if (addr >= 0x6050u && addr < 0x6050u + sizeof(k_spi_6050)) {
        return k_spi_6050[addr - 0x6050u];
    }
    if (addr >= 0x6080u && addr < 0x6080u + sizeof(k_spi_6080)) {
        return k_spi_6080[addr - 0x6080u];
    }
    if (addr >= 0x6086u && addr < 0x6086u + sizeof(k_spi_stick_params)) {
        return k_spi_stick_params[addr - 0x6086u];
    }
    if (addr >= 0x6098u && addr < 0x6098u + sizeof(k_spi_stick_params)) {
        return k_spi_stick_params[addr - 0x6098u];
    }
    return 0xFFu;
}

static uint16_t axis_to_12bit(int16_t v) {
    int32_t s = 2048 + (((int32_t)v * 1600) / SUF_AXIS_MAX);
    if (s < 0) return 0u;
    if (s > 4095) return 4095u;
    return (uint16_t)s;
}

static void pack_stick_12bit(uint16_t x, uint16_t y, uint8_t out[3]) {
    out[0] = (uint8_t)(x & 0xFFu);
    out[1] = (uint8_t)(((x >> 8) & 0x0Fu) | ((y & 0x0Fu) << 4));
    out[2] = (uint8_t)((y >> 4) & 0xFFu);
}

static uint8_t battery_nibble(const suf_profile_runtime_t *rt) {
    if (rt == NULL) {
        return 0u; /* No battery measurement. */
    }
    uint8_t level = 0u;
    if (rt->battery_pct >= 80u) level = 4u;
    else if (rt->battery_pct >= 55u) level = 3u;
    else if (rt->battery_pct >= 30u) level = 2u;
    else if (rt->battery_pct >= 10u) level = 1u;
    uint8_t bat = (uint8_t)((level << 1) | (rt->charging ? 1u : 0u));
    return (uint8_t)(bat << 4); /* Lower nibble 0x0 = Pro Controller connection info. */
}

uint8_t suf_switch_pro_crc8(const uint8_t *data, size_t len) {
    uint8_t crc = 0u;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++) {
            crc = (crc & 0x80u) ? (uint8_t)((crc << 1) ^ 0x07u) : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

static void fill_buttons_and_sticks(const suf_input_state_t *s, uint8_t buf[12]) {
    buf[2] = 0u; /* Caller sets battery nibble */
    uint8_t right_b = 0u;
    uint8_t shared_b = 0u;
    uint8_t left_b = 0u;

    /* Nintendo face layout matches positions (physical A->B, B->A, X->Y, Y->X or direct). */
    if (s->buttons & SUF_BTN_Y)          right_b |= (1u << 0);
    if (s->buttons & SUF_BTN_X)          right_b |= (1u << 1);
    if (s->buttons & SUF_BTN_B)          right_b |= (1u << 2);
    if (s->buttons & SUF_BTN_A)          right_b |= (1u << 3);
    if (s->buttons & SUF_BTN_R1)         right_b |= (1u << 6);
    if (s->rt >= 32768u)                 right_b |= (1u << 7);

    if (s->buttons & SUF_BTN_OPTIONS)    shared_b |= (1u << 0); /* Minus */
    if (s->buttons & SUF_BTN_MENU)       shared_b |= (1u << 1); /* Plus */
    if (s->buttons & SUF_BTN_R3)         shared_b |= (1u << 2);
    if (s->buttons & SUF_BTN_L3)         shared_b |= (1u << 3);
    if (s->buttons & SUF_BTN_STADIA)     shared_b |= (1u << 4); /* Home */
    if (s->buttons & SUF_BTN_CAPTURE)    shared_b |= (1u << 5); /* Capture */

    if (s->buttons & SUF_BTN_DPAD_DOWN)  left_b |= (1u << 0);
    if (s->buttons & SUF_BTN_DPAD_UP)    left_b |= (1u << 1);
    if (s->buttons & SUF_BTN_DPAD_RIGHT) left_b |= (1u << 2);
    if (s->buttons & SUF_BTN_DPAD_LEFT)  left_b |= (1u << 3);
    if (s->buttons & SUF_BTN_L1)         left_b |= (1u << 6);
    if (s->lt >= 32768u)                 left_b |= (1u << 7);

    buf[3] = right_b;
    buf[4] = shared_b;
    buf[5] = left_b;

    pack_stick_12bit(axis_to_12bit(s->lx), axis_to_12bit(s->ly), buf + 6);
    pack_stick_12bit(axis_to_12bit(s->rx), axis_to_12bit(s->ry), buf + 9);
}

static uint16_t axis_to_u16(int16_t v, bool invert) {
    int32_t s = invert ? -(int32_t)v : (int32_t)v;
    int32_t u = s + 32768;
    if (u < 0) return 0u;
    if (u > 65535) return 65535u;
    return (uint16_t)u;
}

static size_t switch_pro_encode_input(
    const suf_input_state_t *s,
    suf_profile_runtime_t *rt,
    uint8_t *buf,
    size_t max_len) {
    if (rt != NULL && rt->input_mode == 0x3Fu) {
        if (max_len < 12u) {
            return 0u;
        }
        uint8_t lo = 0u;
        uint8_t hi = 0u;
        if (s->buttons & SUF_BTN_B)       lo |= (1u << 0);
        if (s->buttons & SUF_BTN_A)       lo |= (1u << 1);
        if (s->buttons & SUF_BTN_Y)       lo |= (1u << 2);
        if (s->buttons & SUF_BTN_X)       lo |= (1u << 3);
        if (s->buttons & SUF_BTN_L1)      lo |= (1u << 4);
        if (s->buttons & SUF_BTN_R1)      lo |= (1u << 5);
        if (s->lt >= 32768u)              lo |= (1u << 6);
        if (s->rt >= 32768u)              lo |= (1u << 7);

        if (s->buttons & SUF_BTN_OPTIONS) hi |= (1u << 0);
        if (s->buttons & SUF_BTN_MENU)    hi |= (1u << 1);
        if (s->buttons & SUF_BTN_L3)      hi |= (1u << 2);
        if (s->buttons & SUF_BTN_R3)      hi |= (1u << 3);
        if (s->buttons & SUF_BTN_STADIA)  hi |= (1u << 4);
        if (s->buttons & SUF_BTN_CAPTURE) hi |= (1u << 5);

        buf[0] = 0x3Fu;
        buf[1] = lo;
        buf[2] = hi;
        buf[3] = suf_dpad_to_hat(s->buttons);
        suf_write_le16(buf + 4, axis_to_u16(s->lx, false));
        suf_write_le16(buf + 6, axis_to_u16(s->ly, true));
        suf_write_le16(buf + 8, axis_to_u16(s->rx, false));
        suf_write_le16(buf + 10, axis_to_u16(s->ry, true));
        return 12u;
    }
    if (max_len < 64u) {
        return 0u;
    }
    suf_memset(buf, 0u, 64u);
    buf[0] = 0x30u;
    buf[1] = (rt != NULL) ? rt->counter++ : 0u;
    fill_buttons_and_sticks(s, buf);
    buf[2] = battery_nibble(rt);
    buf[12] = 0x09u; /* Vibrator input report */
    return 64u;
}

static bool switch_pro_decode_output(
    const uint8_t *buf,
    size_t len,
    suf_profile_runtime_t *rt,
    suf_haptics_cmd_t *haptics_out,
    suf_led_cue_t *led_out) {
    if (len < 10u) {
        return false;
    }
    if (buf[0] == 0x01u || buf[0] == 0x10u) {
        bool has_rumble = (buf[0] == 0x10u);
        if (!has_rumble) {
            for (size_t i = 2u; i < 10u; i++) {
                if (buf[i] != 0u) {
                    has_rumble = true;
                    break;
                }
            }
        }
        if (has_rumble && haptics_out != NULL) {
            suf_haptics_decode_switch_hd(buf + 2, haptics_out);
        }
        if (buf[0] == 0x01u && len >= 12u) {
            uint8_t subcmd = buf[10];
            if (subcmd == 0x30u && led_out != NULL) {
                suf_memset(led_out, 0u, sizeof(*led_out));
                led_out->valid = true;
                uint8_t p = buf[11] & 0x0Fu;
                led_out->player_led = (p == 0x01u) ? 1u :
                                      (p == 0x03u) ? 2u :
                                      (p == 0x07u) ? 3u :
                                      (p == 0x0Fu) ? 4u : 0u;

            } else if (subcmd == 0x48u && buf[11] <= 1u) {
                if (rt != NULL) {
                    rt->rumble_enabled = (buf[11] != 0u);
                }
                if (buf[11] == 0u && haptics_out != NULL) {
                    suf_memset(haptics_out, 0u, sizeof(*haptics_out));
                }
            }
        }
        return true;
    }
    return false;
}

size_t suf_switch_pro_handle_usb_cmd(
    const uint8_t *req, size_t req_len,
    suf_profile_runtime_t *rt,
    uint8_t *resp, size_t resp_max) {
    if (req == NULL || resp == NULL || req_len < 2u || resp_max < 64u || req[0] != 0x80u) {
        return 0u;
    }
    suf_memset(resp, 0u, 64u);
    resp[0] = 0x81u;
    resp[1] = req[1];
    switch (req[1]) {
    case 0x01u: /* Request MAC */
        resp[2] = 0x00u;
        resp[3] = 0x03u; /* Pro Controller */
        if (rt != NULL) {
            suf_memcpy(resp + 4, rt->mac, 6u);
        }
        return 64u;
    case 0x02u: /* Handshake */
    case 0x03u: /* Set high baud */
    case 0x04u: /* Force USB */
    case 0x05u: /* Enable USB timeout */
        return 64u;
    default:
        return 0u;
    }
}

size_t suf_switch_pro_handle_subcmd(
    const uint8_t *req, size_t req_len,
    suf_profile_runtime_t *rt,
    suf_haptics_cmd_t *haptics_out,
    suf_led_cue_t *led_out,
    uint8_t *resp, size_t resp_max) {
    if (req == NULL || resp == NULL || req_len < 11u || resp_max < 64u || req[0] != 0x01u) {
        return 0u;
    }
    (void)switch_pro_decode_output(req, req_len, rt, haptics_out, led_out);

    uint8_t subcmd = req[10];
    const uint8_t *arg = req + 11;
    size_t arg_len = req_len - 11u;

    suf_memset(resp, 0u, 64u);
    resp[0] = 0x21u; /* Subcommand reply */
    resp[1] = (rt != NULL) ? rt->counter++ : 0u;
    resp[2] = battery_nibble(rt);
    resp[12] = 0x09u;
    resp[14] = subcmd;

    switch (subcmd) {
    case 0x01u:
        /* Switch 2 / Horizon OS panic 2162-0002 fix: ACK 0x81 with data 0x03. */
        resp[13] = 0x81u;
        resp[15] = 0x03u;
        break;
    case 0x02u: /* Request Device Info */
        resp[13] = 0x82u;
        resp[15] = 0x04u; /* FW major 4 */
        resp[16] = 0x21u; /* FW minor 33 */
        resp[17] = 0x03u; /* Pro Controller */
        resp[18] = 0x02u;
        if (rt != NULL) {
            suf_memcpy(resp + 19, rt->mac, 6u);
        }
        resp[25] = 0x01u;
        resp[26] = 0x02u; /* Use colors from SPI 0x6050 */
        break;
    case 0x03u: /* Set input report mode */
        if (arg_len >= 1u && (arg[0] == 0x30u || arg[0] == 0x3Fu)) {
            if (rt) rt->input_mode = arg[0];
            resp[13] = 0x80u;
        }
        break;
    case 0x04u: /* Trigger buttons elapsed time (14 zero bytes already cleared). */
        resp[13] = 0x83u;
        break;
    case 0x30u: /* Set player lights */
        if (arg_len >= 1u) resp[13] = 0x80u;
        break;
    case 0x40u: /* Turning off an absent IMU is already satisfied. */
        if (arg_len >= 1u && arg[0] == 0u) resp[13] = 0x80u;
        break;
    case 0x48u:
        if (arg_len >= 1u && arg[0] <= 1u) resp[13] = 0x80u;
        break;
    case 0x10u: /* SPI Flash read */
        if (arg_len >= 5u) {
            uint32_t addr = suf_read_le32(arg);
            uint8_t size = arg[4];
            if (!size || size > 29u || addr < 0x6000u || addr > 0x60b0u - size) break;
            resp[13] = 0x90u;
            suf_write_le32(resp + 15, addr);
            resp[19] = size;
            for (uint8_t i = 0; i < size; i++) {
                resp[20 + i] = spi_read_byte(addr + i);
            }
        }
        break;
    default:
        /* ACK bit clear. No NFC/IR, shipment mode or arbitrary SPI access. */
        break;
    }
    return 64u;
}

const suf_profile_ops_t suf_profile_switch_pro_ops = {
    .id = SUF_PROFILE_SWITCH_PRO,
    .name = "Switch Pro",
    .vid = 0x057Eu,
    .pid = 0x2009u,
    .encode_input = switch_pro_encode_input,
    .decode_output = switch_pro_decode_output
};
