/* SPDX-License-Identifier: MIT */
#include "settings.h"

uint32_t suf_settings_crc32(const uint8_t *data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    if (data == NULL && len > 0u) {
        return 0u;
    }
    for (size_t i = 0; i < len; i++) {
        crc ^= (uint32_t)data[i];
        for (int b = 0; b < 8; b++) {
            uint32_t mask = -(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

static void encode_settings_body(const suf_settings_t *s, uint8_t *out) {
    size_t o = 0u;
    suf_write_le32(out + o, s->magic); o += 4u;
    suf_write_le16(out + o, s->version); o += 2u;
    suf_write_le16(out + o, SUF_SETTINGS_WIRE_SIZE); o += 2u;

    out[o++] = s->active_profile;
    suf_write_le16(out + o, s->poll_rate_hz); o += 2u;

    suf_write_le16(out + o, s->stick_dz_left); o += 2u;
    suf_write_le16(out + o, s->stick_dz_right); o += 2u;
    suf_write_le16(out + o, s->stick_outer_left); o += 2u;
    suf_write_le16(out + o, s->stick_outer_right); o += 2u;
    out[o++] = s->stick_dz_mode;
    out[o++] = s->stick_curve;
    out[o++] = s->stick_sens_left;
    out[o++] = s->stick_sens_right;
    out[o++] = s->precision_scale_pct;

    for (size_t i = 0; i < 4u; i++) {
        suf_write_le16(out + o, s->stick_center[i]); o += 2u;
    }
    for (size_t i = 0; i < 4u; i++) {
        suf_write_le16(out + o, s->stick_halfspan[i]); o += 2u;
    }
    for (size_t i = 0; i < 2u; i++) {
        suf_write_le16(out + o, s->trig_idle_adc[i]); o += 2u;
    }
    for (size_t i = 0; i < 2u; i++) {
        suf_write_le16(out + o, s->trig_full_adc[i]); o += 2u;
    }
    suf_write_le16(out + o, s->trig_dz_left); o += 2u;
    suf_write_le16(out + o, s->trig_dz_right); o += 2u;

    suf_memcpy(out + o, s->remap, SUF_BTN_COUNT); o += SUF_BTN_COUNT;

    out[o++] = s->assistant_short_action;
    out[o++] = s->assistant_long_action;
    out[o++] = s->capture_short_action;
    out[o++] = s->capture_long_action;

    out[o++] = s->haptics_intensity_pct;
    out[o++] = s->haptics_profile;
    out[o++] = s->led_mode;
    out[o++] = s->led_brightness_pct;

    suf_write_le16(out + o, s->auto_sleep_min); o += 2u;
    out[o++] = s->support_no_bat;
    out[o++] = s->mic_default_muted;
    out[o++] = s->usb_audio_enable;

    for (size_t i = 0; i < SUF_BT_SLOT_COUNT; i++) {
        out[o++] = s->bt_slots[i].valid;
        out[o++] = s->bt_slots[i].addr_type;
        suf_memcpy(out + o, s->bt_slots[i].bd_addr, 6u); o += 6u;
        suf_memcpy(out + o, s->bt_slots[i].link_key, 16u); o += 16u;
        out[o++] = s->bt_slots[i].profile;
        out[o++] = s->bt_slots[i].reserved;
    }
    out[o++] = s->active_bt_slot;
    out[o++] = s->axis_invert_mask;
    /* Pad unused tail bytes deterministically to (SUF_SETTINGS_WIRE_SIZE - 4). */
    while (o < (SUF_SETTINGS_WIRE_SIZE - 4u)) {
        out[o++] = 0u;
    }
}

static bool valid_poll_rate(uint16_t hz) {
    return (hz == SUF_POLL_125HZ || hz == SUF_POLL_250HZ || hz == SUF_POLL_500HZ || hz == SUF_POLL_1000HZ);
}

static bool valid_action(uint8_t act) {
    return act <= SUF_SPECIAL_PRECISION;
}

void suf_settings_defaults(suf_settings_t *s) {
    if (s == NULL) {
        return;
    }
    suf_memset(s, 0u, sizeof(*s));
    s->magic = SUF_SETTINGS_MAGIC;
    s->version = SUF_SETTINGS_VERSION;
    s->length = SUF_SETTINGS_WIRE_SIZE;

    s->active_profile = SUF_PROFILE_XINPUT;
    s->poll_rate_hz = SUF_POLL_1000HZ;

    s->stick_dz_left = 1600u;     /* ~5% */
    s->stick_dz_right = 1600u;
    s->stick_outer_left = SUF_AXIS_MAX;
    s->stick_outer_right = SUF_AXIS_MAX;
    s->stick_dz_mode = SUF_DZ_CIRCULAR;
    s->stick_curve = SUF_CURVE_LINEAR;
    s->stick_sens_left = 100u;
    s->stick_sens_right = 100u;
    s->precision_scale_pct = 50u;

    for (size_t i = 0; i < 4u; i++) {
        s->stick_center[i] = 2048u;
        s->stick_halfspan[i] = 1600u;
    }
    for (size_t i = 0; i < 2u; i++) {
        s->trig_idle_adc[i] = 1740u;
        s->trig_full_adc[i] = 580u;
    }
    s->trig_dz_left = 1024u;
    s->trig_dz_right = 1024u;

    for (uint8_t i = 0; i < SUF_BTN_COUNT; i++) {
        s->remap[i] = i;
    }

    s->assistant_short_action = SUF_SPECIAL_MIC_MUTE;
    s->assistant_long_action = SUF_SPECIAL_PRECISION;
    s->capture_short_action = SUF_SPECIAL_LED_CYCLE;
    s->capture_long_action = SUF_SPECIAL_PROFILE_CYCLE;

    s->haptics_intensity_pct = 100u;
    s->haptics_profile = SUF_HAPTICS_PROF_LINEAR;
    s->led_mode = SUF_LED_SOLID;
    s->led_brightness_pct = 80u;

    s->auto_sleep_min = 15u;
    s->support_no_bat = 0u;
    s->mic_default_muted = 1u;
    s->usb_audio_enable = 0u;
    s->active_bt_slot = 0u;
    suf_settings_refresh_crc(s);
}

void suf_settings_refresh_crc(suf_settings_t *s) {
    if (!s) return;

    uint8_t wire[SUF_SETTINGS_WIRE_SIZE];
    encode_settings_body(s, wire);
    s->crc32 = suf_settings_crc32(wire, SUF_SETTINGS_WIRE_SIZE - 4u);
}

bool suf_settings_validate(const suf_settings_t *s) {
    if (s == NULL) {
        return false;
    }
    if (s->magic != SUF_SETTINGS_MAGIC ||
        s->version != SUF_SETTINGS_VERSION ||
        s->length != SUF_SETTINGS_WIRE_SIZE) {
        return false;
    }
    if (s->active_profile >= SUF_PROFILE_COUNT || !valid_poll_rate(s->poll_rate_hz)) {
        return false;
    }
    if (s->stick_dz_left > 15000u || s->stick_dz_right > 15000u) {
        return false;
    }
    if (s->stick_outer_left < 16384u || s->stick_outer_left > SUF_AXIS_MAX ||
        s->stick_outer_right < 16384u || s->stick_outer_right > SUF_AXIS_MAX) {
        return false;
    }
    if (s->stick_dz_left >= s->stick_outer_left ||
        s->stick_dz_right >= s->stick_outer_right) {
        return false;
    }
    if (s->axis_invert_mask > 15u || s->stick_dz_mode > SUF_DZ_SQUARE_IKUN || s->stick_curve > SUF_CURVE_AGGRESSIVE) {
        return false;
    }
    if (s->stick_sens_left < 50u || s->stick_sens_left > 200u ||
        s->stick_sens_right < 50u || s->stick_sens_right > 200u) {
        return false;
    }
    if (s->precision_scale_pct < 10u || s->precision_scale_pct > 100u) {
        return false;
    }
    for (size_t i = 0; i < 4u; i++) {
        if (s->stick_center[i] > 4095u || s->stick_halfspan[i] < 100u || s->stick_halfspan[i] > 4095u) {
            return false;
        }
    }
    for (size_t i = 0; i < 2u; i++) {
        if (s->trig_idle_adc[i] > 4095u || s->trig_full_adc[i] > 4095u ||
            s->trig_idle_adc[i] == s->trig_full_adc[i]) {
            return false;
        }
    }
    if (s->trig_dz_left > 30000u || s->trig_dz_right > 30000u) {
        return false;
    }
    for (size_t i = 0; i < SUF_BTN_COUNT; i++) {
        if (s->remap[i] >= SUF_BTN_COUNT && s->remap[i] != SUF_BTN_IDX_NONE) {
            return false;
        }
    }
    if (!valid_action(s->assistant_short_action) || !valid_action(s->assistant_long_action) ||
        !valid_action(s->capture_short_action) || !valid_action(s->capture_long_action)) {
        return false;
    }
    if (s->haptics_intensity_pct > 100u || s->haptics_profile > SUF_HAPTICS_PROF_STRONG ||
        s->led_mode > SUF_LED_OFF || s->led_brightness_pct > 100u) {
        return false;
    }
    if (s->support_no_bat > 1u || s->mic_default_muted != 1u || s->usb_audio_enable != 0u ||
        s->auto_sleep_min > 120u || s->active_bt_slot >= SUF_BT_SLOT_COUNT) {
        return false;
    }
    for (size_t i = 0; i < SUF_BT_SLOT_COUNT; i++) {
        if (s->bt_slots[i].valid > 1u || s->bt_slots[i].addr_type > 1u ||
            s->bt_slots[i].reserved || s->bt_slots[i].profile >= SUF_PROFILE_COUNT) {
            return false;
        }
    }

    uint8_t wire[SUF_SETTINGS_WIRE_SIZE];
    encode_settings_body(s, wire);
    uint32_t expected_crc = suf_settings_crc32(wire, SUF_SETTINGS_WIRE_SIZE - 4u);
    return s->crc32 == expected_crc;
}

size_t suf_settings_serialize(const suf_settings_t *s, uint8_t *out, size_t max_len) {
    if (s == NULL || out == NULL || max_len < SUF_SETTINGS_WIRE_SIZE) {
        return 0u;
    }
    encode_settings_body(s, out);
    uint32_t crc = suf_settings_crc32(out, SUF_SETTINGS_WIRE_SIZE - 4u);
    suf_write_le32(out + SUF_SETTINGS_WIRE_SIZE - 4u, crc);
    return SUF_SETTINGS_WIRE_SIZE;
}

bool suf_settings_deserialize(suf_settings_t *out, const uint8_t *buf, size_t len) {
    if (out == NULL) {
        return false;
    }
    if (buf == NULL || len != SUF_SETTINGS_WIRE_SIZE) {
        suf_settings_defaults(out);
        return false;
    }

    uint32_t stored_crc = suf_read_le32(buf + SUF_SETTINGS_WIRE_SIZE - 4u);
    uint32_t calc_crc = suf_settings_crc32(buf, SUF_SETTINGS_WIRE_SIZE - 4u);
    if (stored_crc != calc_crc) {
        suf_settings_defaults(out);
        return false;
    }

    suf_settings_t tmp;
    suf_memset(&tmp, 0u, sizeof(tmp));
    size_t o = 0u;
    tmp.magic = suf_read_le32(buf + o); o += 4u;
    tmp.version = suf_read_le16(buf + o); o += 2u;
    tmp.length = suf_read_le16(buf + o); o += 2u;

    tmp.active_profile = buf[o++];
    tmp.poll_rate_hz = suf_read_le16(buf + o); o += 2u;

    tmp.stick_dz_left = suf_read_le16(buf + o); o += 2u;
    tmp.stick_dz_right = suf_read_le16(buf + o); o += 2u;
    tmp.stick_outer_left = suf_read_le16(buf + o); o += 2u;
    tmp.stick_outer_right = suf_read_le16(buf + o); o += 2u;
    tmp.stick_dz_mode = buf[o++];
    tmp.stick_curve = buf[o++];
    tmp.stick_sens_left = buf[o++];
    tmp.stick_sens_right = buf[o++];
    tmp.precision_scale_pct = buf[o++];

    for (size_t i = 0; i < 4u; i++) {
        tmp.stick_center[i] = suf_read_le16(buf + o); o += 2u;
    }
    for (size_t i = 0; i < 4u; i++) {
        tmp.stick_halfspan[i] = suf_read_le16(buf + o); o += 2u;
    }
    for (size_t i = 0; i < 2u; i++) {
        tmp.trig_idle_adc[i] = suf_read_le16(buf + o); o += 2u;
    }
    for (size_t i = 0; i < 2u; i++) {
        tmp.trig_full_adc[i] = suf_read_le16(buf + o); o += 2u;
    }
    tmp.trig_dz_left = suf_read_le16(buf + o); o += 2u;
    tmp.trig_dz_right = suf_read_le16(buf + o); o += 2u;

    suf_memcpy(tmp.remap, buf + o, SUF_BTN_COUNT); o += SUF_BTN_COUNT;

    tmp.assistant_short_action = buf[o++];
    tmp.assistant_long_action = buf[o++];
    tmp.capture_short_action = buf[o++];
    tmp.capture_long_action = buf[o++];

    tmp.haptics_intensity_pct = buf[o++];
    tmp.haptics_profile = buf[o++];
    tmp.led_mode = buf[o++];
    tmp.led_brightness_pct = buf[o++];

    tmp.auto_sleep_min = suf_read_le16(buf + o); o += 2u;
    tmp.support_no_bat = buf[o++];
    tmp.mic_default_muted = buf[o++];
    tmp.usb_audio_enable = buf[o++];

    for (size_t i = 0; i < SUF_BT_SLOT_COUNT; i++) {
        tmp.bt_slots[i].valid = buf[o++];
        tmp.bt_slots[i].addr_type = buf[o++];
        suf_memcpy(tmp.bt_slots[i].bd_addr, buf + o, 6u); o += 6u;
        suf_memcpy(tmp.bt_slots[i].link_key, buf + o, 16u); o += 16u;
        tmp.bt_slots[i].profile = buf[o++];
        tmp.bt_slots[i].reserved = buf[o++];
    }
    tmp.active_bt_slot = buf[o++];
    tmp.axis_invert_mask = buf[o];
    tmp.crc32 = stored_crc;
    /* Version 1 reserved the mask byte and required canonical zero padding. */
    if (tmp.version == 1u && tmp.axis_invert_mask == 0u) {
        uint8_t canonical[SUF_SETTINGS_WIRE_SIZE];
        encode_settings_body(&tmp, canonical);
        if (suf_settings_crc32(canonical, SUF_SETTINGS_WIRE_SIZE - 4u) == stored_crc) {
            tmp.version = SUF_SETTINGS_VERSION;
            suf_settings_refresh_crc(&tmp);
        }
    }

    if (!suf_settings_validate(&tmp)) {
        suf_settings_defaults(out);
        return false;
    }
    *out = tmp;
    return true;
}

void suf_settings_factory_reset(suf_settings_t *s) {
    suf_settings_defaults(s);
}
