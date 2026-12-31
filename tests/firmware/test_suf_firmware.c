/* SPDX-License-Identifier: MIT */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../firmware/core/suf_types.h"
#include "../../firmware/settings/settings.h"
#include "../../firmware/input/input_pipeline.h"
#include "../../firmware/haptics/haptics.h"
#include "../../firmware/profiles/profile.h"
#include "../../firmware/audio/wm8904.h"
#include "../../firmware/audio/ts3a227e.h"
#include "../../firmware/audio/audio_manager.h"
#include "../../firmware/bluetooth/bt_protocol.h"
#include "../../firmware/power/power.h"
#include "../../firmware/recovery/recovery.h"
#include "../../firmware/wifi/wifi_manager.h"

static int g_pass = 0;
static int g_fail = 0;

#define CHECK(cond, msg) do { \
    if (cond) { \
        g_pass++; \
    } else { \
        g_fail++; \
        fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, (msg)); \
    } \
} while (0)

#define CHECK_EQ_U(a, b, msg) CHECK((uint64_t)(a) == (uint64_t)(b), msg)
#define CHECK_EQ_I(a, b, msg) CHECK((int64_t)(a) == (int64_t)(b), msg)

/* ---- Mock I2C bus for Audio & Power tests ---- */
typedef struct {
    uint16_t wm_regs[128];
    uint8_t ts_reg_0b;
    uint8_t lp_regs[32];
    uint16_t bq27_volt;
    uint16_t bq27_flags;
    int16_t bq27_cur;
    uint16_t bq27_soc;
    uint8_t bq25_stat08;
    bool bq27_nack;
    bool ts_nack;
    int wm_write_count;
} mock_i2c_t;

static int mock_i2c_write(void *ctx, uint8_t addr, uint8_t reg, const uint8_t *data, size_t len) {
    mock_i2c_t *m = (mock_i2c_t *)ctx;
    if (addr == SUF_WM8904_I2C_ADDR && len == 2u && reg < 128u) {
        if (reg == 0x6fu && suf_read_be16(data)==0x100u) m->wm_regs[0x70] = 22u << 4;
        m->wm_regs[reg] = suf_read_be16(data);
        m->wm_write_count++;
        return 0;
    }
    if (addr == SUF_LP5562_I2C_ADDR && len == 1u && reg < 32u) {
        m->lp_regs[reg] = data[0];
        return 0;
    }
    return -1;
}

static int mock_i2c_read(void *ctx, uint8_t addr, uint8_t reg, uint8_t *data, size_t len) {
    mock_i2c_t *m = (mock_i2c_t *)ctx;
    if (addr == SUF_WM8904_I2C_ADDR && len == 2u && reg < 128u) {
        suf_write_be16(data, m->wm_regs[reg]);
        return 0;
    }
    if (addr == SUF_TS3A227E_I2C_ADDR && len == 1u && reg == SUF_TS3A227E_REG_ACCESSORY) {
        if (m->ts_nack) return -1;
        data[0] = m->ts_reg_0b;
        return 0;
    }
    if (addr == SUF_BQ2742X_I2C_ADDR && len == 2u) {
        if (m->bq27_nack) return -1;
        uint16_t v = 0u;
        if (reg == SUF_BQ2742X_REG_VOLT) v = m->bq27_volt;
        else if (reg == SUF_BQ2742X_REG_FLAGS) v = m->bq27_flags;
        else if (reg == SUF_BQ2742X_REG_AVG_CUR) v = (uint16_t)m->bq27_cur;
        else if (reg == SUF_BQ2742X_REG_SOC) v = m->bq27_soc;
        else return -1;
        suf_write_le16(data, v);
        return 0;
    }
    if (addr == SUF_BQ25601_I2C_ADDR && len == 1u && reg == SUF_BQ25601_REG_STATUS) {
        data[0] = m->bq25_stat08;
        return 0;
    }
    return -1;
}

/* ---- Mock UART TX ---- */
typedef struct {
    uint8_t buf[512];
    size_t len;
} mock_uart_t;

static int mock_uart_tx(void *ctx, const uint8_t *data, size_t len) {
    mock_uart_t *u = (mock_uart_t *)ctx;
    if (len > sizeof(u->buf)) return -1;
    memcpy(u->buf, data, len);
    u->len = len;
    return 0;
}

/* ---- Mock Wi-Fi HAL ---- */
typedef struct {
    uint32_t gpr7;
    uint32_t slot_b_w0;
    uint32_t slot_b_w1;
    bool reset_called;
} mock_wifi_hal_t;

static void mock_write_reg32(void *ctx, uint32_t addr, uint32_t val) {
    mock_wifi_hal_t *h = (mock_wifi_hal_t *)ctx;
    if (addr == SUF_SRC_GPR7_ADDR) h->gpr7 = val;
}

static bool mock_verified(void *ctx) { return ctx != NULL; }
static uint32_t mock_read_reg32(void *ctx, uint32_t addr) {
    mock_wifi_hal_t *h = (mock_wifi_hal_t *)ctx;
    if (addr == SUF_SLOT_B_XIP_ADDR) return h->slot_b_w0;
    if (addr == SUF_SLOT_B_XIP_ADDR + 4u) return h->slot_b_w1;
    return 0xFFFFFFFFu;
}

static void mock_sys_reset(void *ctx) {
    ((mock_wifi_hal_t *)ctx)->reset_called = true;
}

/* ---- Tests ---- */
static void test_settings(void) {
    suf_settings_t s, s2;
    suf_settings_defaults(&s);
    CHECK_EQ_U(s.magic, SUF_SETTINGS_MAGIC, "settings magic");
    CHECK(s.support_no_bat == 0u, "support_no_bat default false");
    CHECK(s.mic_default_muted == 1u, "mic_default_muted default true");
    CHECK(s.precision_scale_pct == 50u, "precision default 50%");
    CHECK(suf_settings_validate(&s), "default settings valid");

    /* IEEE CRC-32 standard check vector: "123456789" -> 0xCBF43926 */
    uint32_t crc = suf_settings_crc32((const uint8_t *)"123456789", 9u);
    CHECK_EQ_U(crc, 0xCBF43926u, "CRC-32 IEEE vector");

    /* Round-trip serialize/deserialize with BT slot data */
    s.active_profile = SUF_PROFILE_SWITCH_PRO;
    s.poll_rate_hz = SUF_POLL_500HZ;
    s.stick_dz_mode = SUF_DZ_SQUARE_IKUN;
    s.stick_sens_left = 150u;
    s.bt_slots[2].valid = 1u;
    s.bt_slots[2].profile = SUF_PROFILE_DS4;
    s.bt_slots[2].bd_addr[0] = 0xAAu;
    s.active_bt_slot = 2u;
    uint8_t wire[SUF_SETTINGS_WIRE_SIZE];
    CHECK_EQ_U(suf_settings_serialize(&s, wire, sizeof(wire)), SUF_SETTINGS_WIRE_SIZE, "serialize size");
    CHECK(suf_settings_deserialize(&s2, wire, sizeof(wire)), "deserialize ok");
    CHECK_EQ_U(s2.active_profile, SUF_PROFILE_SWITCH_PRO, "roundtrip profile");
    CHECK_EQ_U(s2.poll_rate_hz, SUF_POLL_500HZ, "roundtrip poll rate");
    CHECK_EQ_U(s2.stick_sens_left, 150u, "roundtrip sens");
    CHECK_EQ_U(s2.bt_slots[2].bd_addr[0], 0xAAu, "roundtrip bt slot");

    /* Corruption recovery */
    wire[12] ^= 0xFFu;
    CHECK(!suf_settings_deserialize(&s2, wire, sizeof(wire)), "corrupt CRC rejected");
    CHECK_EQ_U(s2.active_profile, SUF_PROFILE_XINPUT, "corrupt falls back to defaults");
    CHECK(suf_settings_validate(&s2), "fallback defaults valid");

    /* Factory reset */
    s.active_profile = SUF_PROFILE_DS4;
    suf_settings_factory_reset(&s);
    CHECK_EQ_U(s.active_profile, SUF_PROFILE_XINPUT, "factory reset profile");
}

static void test_input_pipeline(void) {
    int32_t ox = 0, oy = 0;

    /* 1. DZ NONE */
    suf_input_apply_deadzone(1000, -2000, 3000, 32767, SUF_DZ_NONE, &ox, &oy);
    CHECK(ox == 1000 && oy == -2000, "DZ NONE passthrough");

    /* 2. DZ CIRCULAR: inside -> 0, corner clamped to circle (~23170) */
    suf_input_apply_deadzone(2000, 2000, 3000, 32767, SUF_DZ_CIRCULAR, &ox, &oy);
    CHECK(ox == 0 && oy == 0, "DZ CIRCULAR inside");
    suf_input_apply_deadzone(32767, 32767, 0, 32767, SUF_DZ_CIRCULAR, &ox, &oy);
    CHECK(ox >= 23160 && ox <= 23175 && oy >= 23160 && oy <= 23175, "DZ CIRCULAR clamps diagonal");

    /* 3. DZ RADIAL_NO_STRETCH: inside -> 0, pure X hits full, diagonal (23170,23170) stays circular */
    suf_input_apply_deadzone(1500, 0, 2000, 32767, SUF_DZ_RADIAL_NO_STRETCH, &ox, &oy);
    CHECK(ox == 0 && oy == 0, "DZ RADIAL inside");
    suf_input_apply_deadzone(23170, 23170, 0, 32767, SUF_DZ_RADIAL_NO_STRETCH, &ox, &oy);
    CHECK(ox >= 23160 && ox <= 23175 && oy >= 23160 && oy <= 23175, "DZ RADIAL no stretch");

    /* 4. DZ SQUARE_IKUN: inside -> 0, just past dz near zero (no jump!), 45deg circle -> square corner */
    suf_input_apply_deadzone(1000, 1000, 3000, 32767, SUF_DZ_SQUARE_IKUN, &ox, &oy);
    CHECK(ox == 0 && oy == 0, "DZ IKUN inside");
    suf_input_apply_deadzone(3100, 0, 3000, 32767, SUF_DZ_SQUARE_IKUN, &ox, &oy);
    CHECK(ox > 0 && ox < 300 && oy == 0, "DZ IKUN no center jump");
    suf_input_apply_deadzone(23170, 23170, 0, 32767, SUF_DZ_SQUARE_IKUN, &ox, &oy);
    CHECK(ox >= 32760 && oy >= 32760, "DZ IKUN preserves (+32767,+32767)");
    suf_input_apply_deadzone(-23170, 23170, 0, 32767, SUF_DZ_SQUARE_IKUN, &ox, &oy);
    CHECK(ox <= -32760 && oy >= 32760, "DZ IKUN preserves (-32767,+32767)");

    /* Curves */
    CHECK_EQ_I(suf_input_apply_curve(0, SUF_CURVE_EXPO), 0, "curve expo 0");
    CHECK_EQ_I(suf_input_apply_curve(32767, SUF_CURVE_EXPO), 32767, "curve expo max");
    CHECK(suf_input_apply_curve(16384, SUF_CURVE_EXPO) < 16384, "curve expo concave up");
    CHECK_EQ_I(suf_input_apply_curve(-16384, SUF_CURVE_EXPO),
               -suf_input_apply_curve(16384, SUF_CURVE_EXPO), "curve expo odd symmetry");
    CHECK(suf_input_apply_curve(8192, SUF_CURVE_S_CURVE) < 8192, "S-curve slow start");
    CHECK(suf_input_apply_curve(24576, SUF_CURVE_S_CURVE) > 24576, "S-curve fast top");
    CHECK(suf_input_apply_curve(16384, SUF_CURVE_AGGRESSIVE) > 20000, "aggressive fast center");

    /* Full pipeline: Hall trigger inversion, sensitivity, precision mode, remap */
    suf_settings_t cfg;
    suf_settings_defaults(&cfg);
    cfg.stick_dz_left = 0u;
    cfg.stick_dz_right = 0u;
    cfg.trig_dz_left = 0u;
    cfg.trig_dz_right = 0u;
    cfg.stick_sens_left = 150u;
    cfg.remap[SUF_BTN_IDX_A] = SUF_BTN_IDX_B;
    cfg.remap[SUF_BTN_IDX_B] = SUF_BTN_IDX_A;

    suf_input_ctx_t ctx;
    suf_input_init(&ctx);
    suf_raw_input_t raw;
    raw.gpio_active_low = ~(SUF_BTN_A | SUF_BTN_ASSISTANT) & SUF_BTN_ALL_MASK;
    raw.stick_adc[0] = 2048u + 800u; /* +0.5 -> *1.5 sens = +0.75 */
    raw.stick_adc[1] = 2048u;
    raw.stick_adc[2] = 2048u + 1600u; /* +1.0 -> *0.5 precision = +0.5 */
    raw.stick_adc[3] = 2048u;
    raw.trig_adc[0] = 1740u; /* Hall idle -> 0 */
    raw.trig_adc[1] = 580u;  /* Hall full -> 65535 */

    suf_input_state_t st;
    suf_input_process(&ctx, &raw, &cfg, 100u, &st);
    CHECK((st.buttons & SUF_BTN_B) != 0u && (st.buttons & SUF_BTN_A) == 0u, "remap A->B");
    CHECK_EQ_U(st.lt, 0u, "Hall LT idle = 0");
    CHECK_EQ_U(st.rt, 65535u, "Hall RT full = 65535");
    CHECK(st.lx > 24000 && st.lx < 25000, "left stick sensitivity 150%");
    CHECK(st.precision_active, "precision mode active on Assistant hold");
    CHECK(st.rx > 16000 && st.rx < 16600, "precision scales right stick by 50%");

    /* Assistant short press (< 350 ms without right-stick movement) */
    raw.stick_adc[2] = 2048u;
    raw.gpio_active_low = SUF_BTN_ALL_MASK;
    suf_input_process(&ctx, &raw, &cfg, 200u, &st); /* Release after 100 ms, BUT RS had moved */
    CHECK_EQ_U(st.assistant_event, SUF_SPECIAL_NONE, "short press suppressed when RS moved");

    /* Clean short press (< 350 ms, no RS move) */
    raw.gpio_active_low = ~SUF_BTN_ASSISTANT & SUF_BTN_ALL_MASK;
    suf_input_process(&ctx, &raw, &cfg, 1000u, &st);
    CHECK_EQ_U(st.assistant_event, SUF_SPECIAL_NONE, "no event on initial press");
    raw.gpio_active_low = SUF_BTN_ALL_MASK;
    suf_input_process(&ctx, &raw, &cfg, 1250u, &st);
    CHECK_EQ_U(st.assistant_event, SUF_SPECIAL_MIC_MUTE, "short press emits mic mute");

    /* Long press (>= 600 ms) on Capture */
    raw.gpio_active_low = ~SUF_BTN_CAPTURE & SUF_BTN_ALL_MASK;
    suf_input_process(&ctx, &raw, &cfg, 2000u, &st);
    suf_input_process(&ctx, &raw, &cfg, 2650u, &st);
    CHECK_EQ_U(st.capture_event, SUF_SPECIAL_PROFILE_CYCLE, "long press emits profile cycle");
    raw.gpio_active_low = SUF_BTN_ALL_MASK;
    suf_input_process(&ctx, &raw, &cfg, 2700u, &st);
    CHECK_EQ_U(st.capture_event, SUF_SPECIAL_NONE, "no short event after long press");

    /* Tandem mode merge */
    suf_input_state_t sec;
    suf_memset(&sec, 0u, sizeof(sec));
    sec.buttons = SUF_BTN_Y;
    sec.lx = -28000;
    sec.lt = 40000u; /* Primary LT is 0 -> secondary wins */
    sec.rt = 40000u; /* Primary RT is 65535 -> primary wins */
    suf_input_merge_tandem(&st, &sec, false);
    CHECK((st.buttons & SUF_BTN_Y) == 0u, "tandem disabled ignores secondary");
    suf_input_merge_tandem(&st, &sec, true);
    CHECK((st.buttons & SUF_BTN_Y) != 0u && st.lx == -28000 && st.lt == 40000u && st.rt == 65535u,
          "tandem merge ok");
}

static void test_haptics(void) {
    suf_haptics_ctx_t h;
    suf_haptics_init(&h);
    suf_haptics_cmd_t cmd = { 65535u, 32768u, 0u };
    suf_haptics_set_cmd(&h, &cmd, 1000u);
    suf_haptics_update(&h, 50u, SUF_HAPTICS_PROF_LINEAR, 1100u);
    CHECK(h.pwm_left >= 499u && h.pwm_left <= 501u, "haptics 50% intensity L");
    CHECK(h.pwm_right >= 249u && h.pwm_right <= 251u, "haptics 50% intensity R");

    /* Soft curve < Linear < Strong curve at mid-scale */
    cmd.left_heavy = 32768u;
    suf_haptics_set_cmd(&h, &cmd, 1200u);
    suf_haptics_update(&h, 100u, SUF_HAPTICS_PROF_SOFT, 1200u);
    uint16_t soft_pwm = h.pwm_left;
    suf_haptics_update(&h, 100u, SUF_HAPTICS_PROF_LINEAR, 1200u);
    uint16_t lin_pwm = h.pwm_left;
    suf_haptics_update(&h, 100u, SUF_HAPTICS_PROF_STRONG, 1200u);
    uint16_t str_pwm = h.pwm_left;
    CHECK(soft_pwm < lin_pwm && lin_pwm < str_pwm, "haptics curve ordering");

    /* 5-second watchdog */
    suf_haptics_update(&h, 100u, SUF_HAPTICS_PROF_LINEAR, 6200u);
    CHECK(h.pwm_left == 0u && h.pwm_right == 0u && !h.active, "haptics 5s watchdog stops rumble");

    /* Test override */
    suf_haptics_set_test_override(&h, 65535u, 0u, 300u, 7000u);
    suf_haptics_update(&h, 0u, SUF_HAPTICS_PROF_LINEAR, 7100u);
    CHECK_EQ_U(h.pwm_left, 1000u, "test override bypasses intensity");
    suf_haptics_update(&h, 0u, SUF_HAPTICS_PROF_LINEAR, 7350u);
    CHECK_EQ_U(h.pwm_left, 0u, "test override expires");

    /* Switch HD rumble neutral & active decode */
    uint8_t hd_neutral[8] = { 0x00u, 0x01u, 0x40u, 0x40u, 0x00u, 0x01u, 0x40u, 0x40u };
    suf_haptics_decode_switch_hd(hd_neutral, &cmd);
    CHECK(cmd.left_heavy == 0u && cmd.right_light == 0u, "Switch HD neutral = 0");

    uint8_t hd_active[8] = { 0x40u, 0x01u, 0x40u, 0x72u, 0x40u, 0xC8u, 0x40u, 0x40u };
    suf_haptics_decode_switch_hd(hd_active, &cmd);
    CHECK(cmd.left_heavy == 65535u && cmd.right_light == 65535u, "Switch HD max L/R decoded");
}

static void test_profiles(void) {
    suf_input_state_t st;
    suf_memset(&st, 0u, sizeof(st));
    st.buttons = SUF_BTN_A | SUF_BTN_DPAD_UP | SUF_BTN_STADIA | SUF_BTN_CAPTURE;
    st.lx = 32767;
    st.ly = 32767; /* Up */
    st.lt = 65535u;
    st.rt = 32768u;

    suf_profile_runtime_t rt;
    suf_memset(&rt, 0u, sizeof(rt));
    rt.battery_pct = 85u;
    rt.charging = true;
    uint8_t mac[6] = { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66 };
    memcpy(rt.mac, mac, 6u);

    uint8_t buf[64];
    suf_haptics_cmd_t hap;
    suf_led_cue_t led;

    /* 1. XInput */
    CHECK_EQ_U(suf_profile_encode_input(SUF_PROFILE_XINPUT, &st, &rt, buf, sizeof(buf)), 20u, "XInput len");
    CHECK(buf[0] == 0x00u && buf[1] == 0x14u, "XInput header");
    CHECK((buf[2] & 0x01u) != 0u && (buf[3] & 0x14u) == 0x14u, "XInput Up+A+Guide");
    CHECK_EQ_U(buf[4], 255u, "XInput LT");
    CHECK_EQ_I((int16_t)suf_read_le16(buf + 6), 32767, "XInput LX");
    uint8_t xi_out[8] = { 0x00u, 0x08u, 0x00u, 0xFFu, 0x80u, 0, 0, 0 };
    CHECK(suf_profile_decode_output(SUF_PROFILE_XINPUT, xi_out, sizeof(xi_out), &rt, &hap, &led), "XInput rumble");
    CHECK(hap.left_heavy == 65535u && hap.right_light == 32896u, "XInput rumble values");
    uint8_t xi_led[3] = { 0x01u, 0x03u, 0x06u };
    CHECK(suf_profile_decode_output(SUF_PROFILE_XINPUT, xi_led, sizeof(xi_led), &rt, &hap, &led), "XInput LED");
    CHECK(led.valid && led.player_led == 1u, "XInput P1 LED");

    /* 2. Universal HID */
    CHECK_EQ_U(suf_profile_encode_input(SUF_PROFILE_UNIVERSAL_HID, &st, &rt, buf, sizeof(buf)), 16u, "UHID len");
    CHECK(buf[0] == 0x01u && buf[4] == 0u && buf[5] == 255u && buf[6] == 0u, "UHID hat/axes");
    CHECK_EQ_U(buf[13], (85u | 0x80u), "UHID bat+chg");
    uint8_t uh_out[5] = { 0x02u, 0x34u, 0x12u, 0x78u, 0x56u };
    CHECK(suf_profile_decode_output(SUF_PROFILE_UNIVERSAL_HID, uh_out, 5u, &rt, &hap, &led), "UHID rumble");
    CHECK(hap.left_heavy == 0x1234u && hap.right_light == 0x5678u, "UHID rumble values");

    /* 3. Stadia HID */
    CHECK_EQ_U(suf_profile_encode_input(SUF_PROFILE_STADIA, &st, &rt, buf, sizeof(buf)), 11u, "Stadia len");
    CHECK(buf[4]==255 && buf[5]==1 && buf[6]==128 && buf[7]==128 && !buf[10], "Stadia axes and released keys");
    CHECK_EQ_U(suf_profile_encode_input(SUF_PROFILE_STADIA,&st,&rt,buf,10),0u,"Stadia rejects short buffer");
    rt.inline_buttons = SUF_INLINE_BTN_VOL_DOWN | SUF_INLINE_BTN_PLAY;
    CHECK(suf_profile_encode_input(SUF_PROFILE_STADIA,&st,&rt,buf,11)==11 && buf[10]==6,"Stadia media keys");
    rt.inline_buttons = 0;
    CHECK(buf[0] == 0x03u && buf[1] == 0u, "Stadia ID 0x03 + hat N");
    CHECK((buf[2] & 0x1Du) == 0x1Du, "Stadia Capture+L2dig+R2dig+Stadia");
    CHECK((buf[3] & 0x40u) == 0x40u, "Stadia A bit");
    uint8_t bat_rep[2];
    CHECK_EQ_U(suf_stadia_encode_battery(72u, true, bat_rep, 2u), 2u, "Stadia bat len");
    CHECK(bat_rep[0] == 0x04u && bat_rep[1] == (72u | 0x80u), "Stadia bat report 0x04");
    uint8_t st_out[5] = { 0x05u, 0x00u, 0x40u, 0xFFu, 0x00u };
    CHECK(suf_profile_decode_output(SUF_PROFILE_STADIA, st_out, 5u, &rt, &hap, &led), "Stadia rumble 0x05");
    CHECK(hap.left_heavy == 0x4000u && hap.right_light == 0x00FFu, "Stadia rumble LE16");

    /* 4. Switch Pro */
    CHECK_EQ_U(suf_profile_encode_input(SUF_PROFILE_SWITCH_PRO, &st, &rt, buf, sizeof(buf)), 64u, "Switch len");
    CHECK(buf[0] == 0x30u && (buf[2] & 0x90u) == 0x90u, "Switch 0x30 + charging full nibble");
    uint8_t sw_usb[2] = { 0x80u, 0x01u };
    CHECK_EQ_U(suf_switch_pro_handle_usb_cmd(sw_usb, 2u, &rt, buf, 64u), 64u, "Switch 0x80 MAC");
    CHECK(buf[0] == 0x81u && buf[1] == 0x01u && buf[4] == 0x11u && buf[9] == 0x66u, "Switch MAC reply");
    sw_usb[1] = 0x02u;
    CHECK_EQ_U(suf_switch_pro_handle_usb_cmd(sw_usb, 2u, &rt, buf, 64u), 64u, "Switch 0x80 handshake");
    CHECK(buf[0] == 0x81u && buf[1] == 0x02u, "Switch handshake ack");
    /* Subcmd 0x01 (Switch 2 / Horizon fix) */
    uint8_t sc01[12] = { 0x01, 0, 0x00, 0x01, 0x40, 0x40, 0x00, 0x01, 0x40, 0x40, 0x01, 0x00 };
    CHECK_EQ_U(suf_switch_pro_handle_subcmd(sc01, sizeof(sc01), &rt, &hap, &led, buf, 64u), 64u, "Switch subcmd 0x01");
    CHECK(buf[0] == 0x21u && buf[13] == 0x81u && buf[14] == 0x01u && buf[15] == 0x03u, "Switch 0x01 ACK 0x81 data 0x03");
    /* Subcmd 0x10 SPI read 0x603D */
    uint8_t sc10[16] = { 0x01, 0, 0, 0x01, 0x40, 0x40, 0, 0x01, 0x40, 0x40, 0x10, 0x3D, 0x60, 0x00, 0x00, 18 };
    CHECK_EQ_U(suf_switch_pro_handle_subcmd(sc10, sizeof(sc10), &rt, &hap, &led, buf, 64u), 64u, "Switch SPI 0x603D");
    CHECK(buf[13] == 0x90u && suf_read_le32(buf + 15) == 0x603Du && buf[19] == 18u, "Switch SPI header");
    CHECK(buf[20] == 0x40u && buf[21] == 0x06u, "Switch SPI 0x603D data");

    /* Subcmd 0x10 SPI read 0x6086 */
    sc10[11] = 0x86u;
    CHECK_EQ_U(suf_switch_pro_handle_subcmd(sc10, sizeof(sc10), &rt, &hap, &led, buf, 64u), 64u, "Switch SPI 0x6086");
    CHECK(buf[20] == 0x0Fu && buf[21] == 0x30u, "Switch SPI 0x6086 stick params");

    /* Subcmd 0x30, 0x40, 0x48 */
    uint8_t sc_en[12] = { 0x01, 0, 0x00, 0x01, 0x40, 0x40, 0x00, 0x01, 0x40, 0x40, 0x48, 0x01 };
    suf_switch_pro_handle_subcmd(sc_en, sizeof(sc_en), &rt, &hap, &led, buf, 64u);
    CHECK(rt.rumble_enabled, "Switch 0x48 enables rumble");

    sc_en[10] = 0x40u;
    suf_switch_pro_handle_subcmd(sc_en, sizeof(sc_en), &rt, &hap, &led, buf, 64u);
    CHECK(buf[13] == 0u && !rt.imu_enabled, "Switch rejects absent IMU");
    sc_en[10] = 0x03u; sc_en[11] = 0xffu;
    suf_switch_pro_handle_subcmd(sc_en, sizeof(sc_en), &rt, &hap, &led, buf, 64u);
    CHECK(buf[13] == 0u && rt.input_mode != 0xffu, "Switch rejects unsupported report mode");
    sc10[13] = 0xffu;
    suf_switch_pro_handle_subcmd(sc10, sizeof(sc10), &rt, &hap, &led, buf, 64u);
    CHECK(buf[13] == 0u, "Switch rejects out of range virtual SPI access");

    /* 5. DS4 */
    CHECK_EQ_U(suf_profile_encode_input(SUF_PROFILE_DS4, &st, &rt, buf, sizeof(buf)), 64u, "DS4 len");
    CHECK(buf[0] == 0x01u && buf[1] == 255u && buf[2] == 0u, "DS4 header/axes");
    CHECK((buf[5] & 0x20u) != 0u && (buf[5] & 0x0Fu) == 0u, "DS4 Cross + hat N");
    CHECK((buf[7] & 0x03u) == 0x01u, "DS4 PS with no touchpad");
    uint8_t ds4_out[11] = { 0x05u, 0x03u, 0, 0, 0x40u, 0xFFu, 0x10u, 0x20u, 0x30u, 0x05u, 0x06u };
    CHECK(suf_profile_decode_output(SUF_PROFILE_DS4, ds4_out, sizeof(ds4_out), &rt, &hap, &led), "DS4 out");
    CHECK(hap.right_light == 0x4040u && hap.left_heavy == 0xFFFFu && led.valid && led.r == 0x10u, "DS4 rumble+LED");
    CHECK_EQ_U(suf_ds4_get_feature_report(0x02u, &rt, buf, 64u), 0u, "DS4 unsupported feature 0x02");
    CHECK_EQ_U(suf_ds4_get_feature_report(0x12u, &rt, buf, 64u), 0u, "DS4 unsupported feature 0x12");
    CHECK_EQ_U(suf_ds4_get_feature_report(0xA3u, &rt, buf, 64u), 49u, "DS4 feature 0xA3");
    CHECK_EQ_U(suf_ds4_get_feature_report(0xF2u, &rt, buf, 64u), 0u, "DS4 unsupported feature 0xF2");
}

static void test_vendor_protocol(void) {
    suf_settings_t cfg;
    suf_settings_defaults(&cfg);
    suf_vendor_ctx_t vctx;
    suf_memset(&vctx, 0u, sizeof(vctx));
    vctx.settings = &cfg;
    vctx.battery.soc_pct = 64u;
    vctx.battery.voltage_mv = 3920u;
    vctx.audio.jack = SUF_JACK_HEADSET_4POLE;
    vctx.audio.mic_muted = true;

    uint8_t req[64], resp[64];

    /* 0xF0 Telemetry */
    memset(req, 0, sizeof(req));
    req[0] = SUF_VENDOR_INFO_TELEMETRY;
    CHECK_EQ_U(suf_vendor_handle_packet(&vctx, req, 2u, resp, 64u), 64u, "vendor 0xF0");
    CHECK(resp[1] == 0x00u && resp[2] == 0u && resp[3] == 6u && resp[8] == 64u, "0xF0 fields");

    CHECK(resp[21] == 0u && suf_read_le16(resp + 26) == 0u, "invalid ADC telemetry cleared");
    vctx.raw_valid = true;
    vctx.raw_sequence = 42u;
    vctx.raw.stick_adc[0] = 4095u;
    vctx.raw.trig_adc[1] = 1740u;
    suf_vendor_handle_packet(&vctx, req, 2u, resp, 64u);
    CHECK(resp[21] == 1u && suf_read_le32(resp + 22) == 42u &&
          suf_read_le16(resp + 26) == 4095u && suf_read_le16(resp + 36) == 1740u,
          "ADC telemetry sequence and channel order");

    /* 0xF1 Profile & Rate */
    memset(req, 0, sizeof(req));
    req[0] = SUF_VENDOR_PROFILE_RATE; req[1] = 0x01u; req[2] = SUF_PROFILE_DS4;
    suf_write_le16(req + 3, SUF_POLL_500HZ);
    CHECK_EQ_U(suf_vendor_handle_packet(&vctx, req, 5u, resp, 64u), 64u, "vendor 0xF1 set");
    CHECK(resp[1] == 0u && cfg.active_profile == SUF_PROFILE_DS4 && cfg.poll_rate_hz == 500u, "0xF1 applied");

    /* 0xF2 Deadzone/Curve/Cal */
    memset(req, 0, sizeof(req));
    req[0] = SUF_VENDOR_STICK_CONFIG; req[1] = 0x01u;
    suf_write_le16(req + 2, 2500u); suf_write_le16(req + 4, 2600u);
    req[6] = SUF_DZ_SQUARE_IKUN; req[7] = SUF_CURVE_S_CURVE;
    req[8] = 120u; req[9] = 110u; req[10] = 40u;
    suf_vendor_handle_packet(&vctx, req, 39u, resp, 64u);
    CHECK(resp[1] != 0u && cfg.stick_dz_left != 2500u, "invalid calibration atomic");
    for (int i=0;i<4;i++) suf_write_le16(req+23+2*i,1600u);
    for (int i=0;i<2;i++) suf_write_le16(req+31+2*i,1740u);
    CHECK_EQ_U(suf_vendor_handle_packet(&vctx, req, 39u, resp, 64u), 64u, "vendor 0xF2 set");
    CHECK(resp[1] == 0u && cfg.stick_dz_mode == SUF_DZ_SQUARE_IKUN && cfg.stick_curve == SUF_CURVE_S_CURVE, "0xF2 applied");

    /* 0xF3 Remap */
    memset(req, 0, sizeof(req));
    req[0] = SUF_VENDOR_REMAP; req[1] = 0x01u;
    for (uint8_t i = 0; i < SUF_BTN_COUNT; i++) req[2 + i] = i;
    req[2] = SUF_BTN_IDX_Y;
    req[2 + SUF_BTN_COUNT] = SUF_SPECIAL_VOL_UP;
    CHECK_EQ_U(suf_vendor_handle_packet(&vctx, req, 2u + SUF_BTN_COUNT + 4u, resp, 64u), 64u, "vendor 0xF3 set");
    CHECK(resp[1] == 0u && cfg.remap[0] == SUF_BTN_IDX_Y && cfg.assistant_short_action == SUF_SPECIAL_VOL_UP, "0xF3 applied");

    /* 0xF4 HW options + mic mute */
    memset(req, 0, sizeof(req));
    req[0] = SUF_VENDOR_HW_OPTIONS; req[1] = 0x01u;
    req[2] = 75u; req[3] = SUF_HAPTICS_PROF_STRONG; req[4] = SUF_LED_NIGHT; req[5] = 30u;
    suf_write_le16(req + 6, 10u); req[8] = 1u; req[9] = 1u; req[10] = 0u; req[11] = 1u;
    CHECK_EQ_U(suf_vendor_handle_packet(&vctx, req, 12u, resp, 64u), 64u, "vendor 0xF4 set");
    CHECK(resp[1] == 0u && cfg.haptics_intensity_pct == 75u && vctx.audio.mic_muted, "0xF4 applied");

    CHECK(suf_settings_validate(&cfg), "settings CRC after SET");
    /* 0xF5 Self-test */
    memset(req, 0, sizeof(req));
    req[0] = SUF_VENDOR_SELF_TEST; req[1] = 0x01u;
    suf_write_le16(req + 2, 40000u); suf_write_le16(req + 4, 20000u); suf_write_le16(req + 6, 250u); req[8] = 2u;
    CHECK_EQ_U(suf_vendor_handle_packet(&vctx, req, 9u, resp, 64u), 64u, "vendor 0xF5");
    CHECK(vctx.test_haptics_requested && vctx.test_left == 40000u, "0xF5 self-test flag");

    /* 0xF6 Save & Factory Reset */
    memset(req, 0, sizeof(req));
    req[0] = SUF_VENDOR_PERSIST; req[1] = 0x01u;
    suf_vendor_handle_packet(&vctx, req, 2u, resp, 64u);
    CHECK(resp[1] != 0u && !vctx.save_requested, "0xF6 save");
    req[1] = 0x02u; suf_write_le16(req + 2, 0x0000u);
    suf_vendor_handle_packet(&vctx, req, 4u, resp, 64u);
    CHECK(resp[1] != 0u && !vctx.factory_reset_requested, "0xF6 reset rejects bad magic");
    suf_write_le16(req + 2, SUF_VENDOR_RESET_MAGIC);
    suf_vendor_handle_packet(&vctx, req, 4u, resp, 64u);
    CHECK(resp[1] == 0u && vctx.factory_reset_requested && cfg.active_profile == SUF_PROFILE_XINPUT, "0xF6 reset ok");

    /* 0xF7 Reboot Slot B */
    memset(req, 0, sizeof(req));
    req[0] = SUF_VENDOR_REBOOT; req[1] = SUF_REBOOT_SLOT_B_WIFI;
    suf_vendor_handle_packet(&vctx, req, 2u, resp, 64u);
    CHECK(resp[1] != 0u && vctx.reboot_request == SUF_REBOOT_NONE, "0xF7 Slot B reboot");
}

static void test_audio(void) {
    mock_i2c_t m;
    memset(&m, 0, sizeof(m));
    m.wm_regs[SUF_WM8904_REG_SW_RESET] = SUF_WM8904_CHIP_ID;
    m.ts_reg_0b = 0x00u;

    suf_i2c_bus_t bus = { &m, mock_i2c_write, mock_i2c_read };
    suf_audio_manager_t mgr;
    CHECK_EQ_I(suf_audio_init(&mgr, &bus, true, true), 0, "audio init ok");
    CHECK(mgr.state.mic_muted && !suf_audio_is_mic_active(&mgr), "mic muted by default on boot");
    CHECK((m.wm_regs[SUF_WM8904_REG_INL_CTRL] & 0x0080u) != 0u, "WM8904 INL hardware muted");
    CHECK_EQ_U(m.wm_regs[SUF_WM8904_REG_AIF1], 0x0002u, "WM8904 16-bit I2S");
    CHECK_EQ_U(m.wm_regs[0x15], 0x0c05u, "WM8904 256fs 48kHz");
    CHECK(m.wm_regs[0x0c]==0 && m.wm_regs[0x0e]==3u && m.wm_regs[0x12]==0,"WM8904 input power off");
    CHECK(m.wm_regs[0x39]==0x12d && m.wm_regs[0x3a]==0x1ad,"WM8904 hardware output mute and VU");

    /* Plug 3-pole headphones: bounce at 10ms ignored, stable at 60ms */
    m.ts_reg_0b = 0x09u;
    CHECK(!suf_audio_poll(&mgr, 10u), "3-pole debounce start");
    CHECK(!suf_audio_poll(&mgr, 40u), "3-pole debounce wait");
    CHECK(suf_audio_poll(&mgr, 65u), "3-pole debounced");
    CHECK_EQ_U(mgr.state.jack, SUF_JACK_HEADPHONES_3POLE, "jack = 3-pole");
    CHECK(!suf_audio_is_mic_active(&mgr), "3-pole never has active mic");

    /* Plug 4-pole CTIA. Reserved bits cannot report a key. */
    m.ts_reg_0b = 0x4cu;
    suf_audio_poll(&mgr, 100u);
    CHECK(suf_audio_poll(&mgr, 160u), "4-pole debounced");
    CHECK_EQ_U(mgr.state.jack, SUF_JACK_HEADSET_4POLE, "jack = 4-pole");
    CHECK(mgr.state.inline_buttons == 0u, "reserved bits ignored");
    CHECK(mgr.state.mic_muted && !suf_audio_is_mic_active(&mgr), "4-pole stays muted until unmuted");

    suf_audio_toggle_mic_mute(&mgr);
    CHECK(suf_audio_is_mic_active(&mgr), "mic active when 4-pole + unmuted");
    CHECK(m.wm_regs[0x0c]==3 && m.wm_regs[0x12]==15,"ADC power after consent");
    CHECK((m.wm_regs[0x39]&0x100)==0 && (m.wm_regs[0x3a]&0x180)==0x80,"stereo outputs unmuted");
    CHECK((m.wm_regs[SUF_WM8904_REG_INL_CTRL] & 0x0080u) == 0u, "WM8904 INL unmuted");

    /* Unplug forces mic mute back on */
    m.ts_reg_0b = 0x00u;
    suf_audio_poll(&mgr, 200u);
    CHECK(suf_audio_poll(&mgr, 260u), "unplug debounced");
    CHECK(mgr.state.mic_muted && !suf_audio_is_mic_active(&mgr), "unplug re-mutes mic");
}

static void test_bluetooth(void) {
    uint8_t hcd[] = {
        0x4C, 0xFC, 5, 0, 0, 0x22, 0, 0xAA,
        0x4E, 0xFC, 4, 0xFF, 0xFF, 0xFF, 0xFF
    };
    suf_hcd_iter_t it;
    suf_hcd_cmd_t cmd;
    for (size_t i=0; i<sizeof(hcd); ++i) {
        suf_hcd_iter_init(&it,hcd,i);
        int rc;
        do { rc = suf_hcd_iter_next(&it,&cmd); } while (rc == 1);
        CHECK(rc == -1, "reject every HCD truncation");
    }
    suf_hcd_iter_init(&it, hcd, sizeof(hcd));
    CHECK(suf_hcd_iter_next(&it, &cmd) == 1 && cmd.opcode == 0xFC4Cu && cmd.param_len == 5u, "HCD 0xFC4C");
    CHECK(suf_hcd_iter_next(&it, &cmd) == 1 && cmd.opcode == 0xFC4Eu, "HCD 0xFC4E");
    CHECK(suf_hcd_iter_next(&it, &cmd) == 0, "HCD clean end");

    /* Invalid order rejected */
    uint8_t bad_hcd[] = { 0x4Cu, 0xFCu, 0x00u };
    suf_hcd_iter_init(&it, bad_hcd, sizeof(bad_hcd));
    CHECK(suf_hcd_iter_next(&it, &cmd) == -1, "HCD rejects empty write");

    /* Switch 2 Link Policy */
    uint8_t lp[8];
    CHECK_EQ_U(suf_bt_build_switch2_link_policy(lp, sizeof(lp)), 6u, "Switch 2 link policy len");
    CHECK(lp[0] == 0x01u && suf_read_le16(lp + 1) == 0x080Fu && suf_read_le16(lp + 4) == 0x0005u,
          "Switch 2 HCI 0x080F = 0x0005");

    mock_uart_t uart;
    CHECK_EQ_I(suf_bt_send_hci_cmd(mock_uart_tx, &uart, 0x0C1Au, (const uint8_t[]){ 0x03u }, 1u), 0, "UART TX");
    CHECK(uart.len == 5u && uart.buf[0] == 0x01u && uart.buf[4] == 0x03u, "UART HCI packet");

    /* Switch Pro SDP pagination */
    size_t rec_len = 0u;
    const uint8_t *rec = suf_bt_sdp_record_switch_pro(&rec_len);
    uint8_t chunk[32], cont[2];
    uint8_t cont_len = 0u;
    size_t n1 = suf_bt_sdp_paginate(rec, rec_len, 0u, 32u, chunk, sizeof(chunk), cont, &cont_len);
    CHECK(n1 == 32u && cont_len == 2u && suf_read_be16(cont) == 32u, "SDP page 1 continuation");
    size_t n2 = suf_bt_sdp_paginate(rec, rec_len, suf_read_be16(cont), 256u, chunk, 32u, cont, &cont_len);
    size_t n3 = suf_bt_sdp_paginate(rec, rec_len, (uint16_t)(32u + n2), 256u, chunk, 32u, cont, &cont_len);
    CHECK((n1 + n2 + n3) == rec_len && cont_len == 0u, "SDP pagination completes");

    /* Universal HID SDP record exists */
    size_t ulen = 0u;
    CHECK(suf_bt_sdp_record_universal_hid(&ulen) != NULL && ulen > 20u, "Universal HID SDP record");

    /* Samsung Tizen BLE Xbox Series ADV_IND & SCAN_RSP */
    uint8_t adv[31], scan[31];
    size_t adv_len = suf_bt_build_xbox_ble_adv(adv, sizeof(adv));
    size_t scan_len = suf_bt_build_xbox_ble_scan_rsp(scan, sizeof(scan));
    const uint8_t expected_msd[7] = { 0x06u, 0xFFu, 0x06u, 0x00u, 0x03u, 0x00u, 0x80u };
    CHECK(adv_len == 18u && adv_len <= 31u, "BLE ADV_IND <= 31 B");
    CHECK(memcmp(adv + 7, expected_msd, 7u) == 0, "Samsung Tizen MS MSD bytes exact");
    CHECK(scan_len == 26u && scan_len <= 31u && memcmp(scan + 2, "Xbox Wireless Controller", 24u) == 0,
          "BLE SCAN_RSP exact name");
    CHECK((suf_bt_xbox_gatt_char_props(0x2A4Cu) & SUF_GATT_PROP_WRITE_NO_RSP) != 0u, "0x2A4C WNR");
    CHECK((suf_bt_xbox_gatt_char_props(0x2A4Eu) & SUF_GATT_PROP_WRITE_NO_RSP) != 0u, "0x2A4E WNR");

    /* 4-slot BT switcher */
    suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT];
    suf_memset(slots, 0u, sizeof(slots));
    uint8_t addr[6] = { 1, 2, 3, 4, 5, 6 }, key[16] = { 9 }, active = 0u;
    suf_bt_host_slot_t out;
    CHECK(suf_bt_slot_save(slots, 1u, 1u, addr, key, SUF_PROFILE_XINPUT), "BT slot save");
    CHECK(!suf_bt_slot_switch(slots, &active, 2u, &out), "BT empty slot rejected");
    CHECK(suf_bt_slot_switch(slots, &active, 1u, &out) && active == 1u && out.bd_addr[5] == 6, "BT slot switch");
    suf_bt_slot_clear(slots, 1u);
    CHECK(!suf_bt_slot_switch(slots, &active, 1u, &out), "BT slot cleared");
}

static void test_power_recovery_wifi(void) {
    mock_i2c_t m;
    memset(&m, 0, sizeof(m));
    suf_i2c_bus_t bus = { &m, mock_i2c_write, mock_i2c_read };

    /* BQ2742X present & charging via BQ25601 */
    m.bq27_volt = 3850u;
    m.bq27_flags = SUF_BQ2742X_FLAG_BAT_DET;
    m.bq27_cur = 420;
    m.bq27_soc = 58u;
    m.bq25_stat08 = (2u << 3) | (1u << 2); /* Fast charge + PG */
    suf_battery_state_t bat;
    CHECK(suf_power_poll_i2c(&bus, true, &bat), "BQ2742X poll ok");
    CHECK(bat.battery_present && bat.soc_pct == 58u && bat.charging && bat.usb_power, "battery telemetry");

    /* Battery absent with SupportNoBat */
    m.bq27_nack = true;
    suf_power_decode_bq25601(0xec, &bat);
    CHECK(bat.charger_valid && !bat.usb_power && !bat.charging, "OTG not external USB power");
    suf_power_decode_bq2742x(4000u, SUF_BQ2742X_FLAG_BAT_DET, 10, 0xffffu, true, false, &bat);
    CHECK(!bat.gauge_valid && bat.soc_pct == 0u, "impossible SOC is invalid");
    CHECK(!suf_power_poll_i2c(&bus, true, &bat), "BQ2742X NACK handled");
    CHECK(!bat.battery_present && bat.soc_pct == 0u && !bat.charging, "absent battery unknown");

    /* Auto sleep timer */
    suf_power_ctx_t pctx;
    suf_power_init(&pctx, 0u);
    CHECK(!suf_power_check_auto_sleep(&pctx, 1u, true, 120000u), "no auto-sleep on USB");
    CHECK(suf_power_check_auto_sleep(&pctx, 1u, false, 60000u), "auto-sleep triggers after 1 min");
    suf_power_note_activity(&pctx, 61000u);
    CHECK(!suf_power_check_auto_sleep(&pctx, 1u, false, 70000u), "activity resets sleep timer");

    /* LP5562 non-RGB invariants */
    suf_settings_t cfg;
    suf_settings_defaults(&cfg);
    suf_led_out_t led;
    bat.gauge_valid = true; bat.battery_present = true; bat.charging = false; bat.soc_pct = 80u;
    suf_led_mix(&pctx, &cfg, &bat, 0u, 0u, 0u, false, 100u, &led);
    CHECK(led.white_0e > 0u && led.blue_02_unused == 0u, "SOLID white only, B=0");
    suf_led_mix(&pctx, &cfg, &bat, 0u, 0u, 0u, true, 100u, &led);
    CHECK(led.orange_03 > 0u && led.blue_02_unused == 0u, "mic live orange indicator");
    bat.soc_pct = 10u;
    suf_led_mix(&pctx, &cfg, &bat, 0u, 0u, 0u, false, 0u, &led);
    CHECK(led.red_04 > 0u && led.blue_02_unused == 0u, "low battery red pulse");
    bat.soc_pct = 80u; cfg.led_mode = SUF_LED_OFF;
    suf_led_mix(&pctx, &cfg, &bat, 0u, 0u, 0u, false, 100u, &led);
    CHECK(led.white_0e == 0u && led.orange_03 == 0u && led.red_04 == 0u && led.blue_02_unused == 0u, "stealth OFF");
    CHECK_EQ_I(suf_lp5562_apply(&bus, &led), 0, "LP5562 apply");
    CHECK_EQ_U(m.lp_regs[SUF_LP5562_REG_B_PWM], 0u, "LP5562 reg 0x02 strictly 0");

    /* Boot recovery combos */
    CHECK_EQ_U(suf_recovery_decode_boot_combo(SUF_BTN_ALL_MASK), SUF_BOOT_NORMAL, "boot normal");
    CHECK_EQ_U(suf_recovery_decode_boot_combo(~(SUF_BTN_OPTIONS | SUF_BTN_ASSISTANT | SUF_BTN_A | SUF_BTN_Y)),
               SUF_BOOT_SDP_RECOVERY, "boot SDP recovery");
    CHECK_EQ_U(suf_recovery_decode_boot_combo(~(SUF_BTN_STADIA | SUF_BTN_OPTIONS | SUF_BTN_MENU)),
               SUF_BOOT_FACTORY_RESET, "boot factory reset");
    CHECK_EQ_U(suf_recovery_decode_boot_combo(~(SUF_BTN_STADIA | SUF_BTN_CAPTURE | SUF_BTN_L1 | SUF_BTN_R1)),
               SUF_BOOT_SLOT_B_WIFI, "boot Slot B Wi-Fi");
    CHECK_EQ_U(suf_recovery_decode_boot_combo(~(SUF_BTN_STADIA | SUF_BTN_A)), SUF_BOOT_PROFILE_XINPUT, "boot XInput");
    CHECK_EQ_U(suf_recovery_decode_boot_combo(~(SUF_BTN_STADIA | SUF_BTN_L1)), SUF_BOOT_PROFILE_UNIVERSAL_HID, "boot UHID");
    CHECK_EQ_U(suf_recovery_decode_boot_combo(~(SUF_BTN_STADIA | SUF_BTN_Y)), SUF_BOOT_PROFILE_STADIA, "boot Stadia");
    CHECK_EQ_U(suf_recovery_decode_boot_combo(~(SUF_BTN_STADIA | SUF_BTN_B)), SUF_BOOT_PROFILE_SWITCH_PRO, "boot Switch Pro");
    CHECK_EQ_U(suf_recovery_decode_boot_combo(~(SUF_BTN_STADIA | SUF_BTN_X)), SUF_BOOT_PROFILE_DS4, "boot DS4");

    /* Wi-Fi Slot B SRC_GPR7 = 2 handoff */
    suf_wifi_status_t wst;
    suf_wifi_init(&wst);
    mock_wifi_hal_t whal = { 0u, 0xFFFFFFFFu, 0xFFFFFFFFu, false };
    suf_wifi_hal_t hal = { &whal, mock_write_reg32, mock_sys_reset, mock_read_reg32, mock_verified };
    CHECK(!suf_wifi_request_slot_b_handoff(&wst, &hal, true), "refuses handoff when Slot B erased");
    whal.slot_b_w0 = 0xD1002041u;
    whal.slot_b_w1 = 0x60841000u;
    hal.verify_slot_b=NULL;
    CHECK(!suf_wifi_request_slot_b_handoff(&wst,&hal,true) && !whal.reset_called,"reject unverified image");
    hal.verify_slot_b=mock_verified;
    CHECK(suf_wifi_request_slot_b_handoff(&wst, &hal, true), "Slot B handoff succeeds");
    CHECK(whal.gpr7 == 2u && whal.reset_called && wst.slot_b_requested, "SRC_GPR7=2 + reset");
}

int main(void) {
    test_settings();
    test_input_pipeline();
    test_haptics();
    test_profiles();
    test_vendor_protocol();
    test_audio();
    test_bluetooth();
    test_power_recovery_wifi();

    printf("SUF C unit tests: %d passed, %d failed\n", g_pass, g_fail);
    return (g_fail == 0) ? 0 : 1;
}
