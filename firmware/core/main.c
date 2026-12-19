/* SPDX-License-Identifier: MIT */
#include "suf_types.h"
#include "../hardware/hal_rt1061.h"
#include "../settings/settings.h"
#include "../recovery/recovery.h"
#include "../input/input_pipeline.h"
#include "../haptics/haptics.h"
#include "../profiles/profile.h"
#include "../audio/audio_manager.h"
#include "../bluetooth/bt_protocol.h"
#include "../power/power.h"
#include "../wifi/wifi_manager.h"
#include "../usb/usb_device.h"

/* Optional locally extracted BCM43458F patchram (never committed to repo). */
extern const uint8_t suf_bcm43458f_hcd[] __attribute__((weak));
extern const size_t suf_bcm43458f_hcd_len __attribute__((weak));

static suf_settings_t g_settings;
static suf_input_ctx_t g_input_ctx;
static suf_input_state_t g_input_state;
static suf_haptics_ctx_t g_haptics;
static suf_audio_manager_t g_audio;
static suf_power_ctx_t g_power;
static suf_battery_state_t g_battery;
static suf_wifi_status_t g_wifi;
static suf_profile_runtime_t g_profile_rt;
static suf_vendor_ctx_t g_vendor;
static suf_usb_ctx_t g_usb;

static void bt_init_optional(void) {
    hal_bt_reset_with_cts_strap();
    if (&suf_bcm43458f_hcd == NULL || &suf_bcm43458f_hcd_len == NULL || suf_bcm43458f_hcd_len == 0u) {
        return;
    }
    suf_hcd_iter_t it;
    suf_hcd_cmd_t cmd;
    suf_hcd_iter_init(&it, suf_bcm43458f_hcd, suf_bcm43458f_hcd_len);
    while (suf_hcd_iter_next(&it, &cmd) == 1) {
        if (suf_bt_send_hci_cmd(hal_uart3_tx, NULL, cmd.opcode, cmd.params, cmd.param_len) != 0) {
            return;
        }
    }
    if (it.stage == SUF_HCD_STAGE_LAUNCHED) {
        uint8_t lp[2] = { (uint8_t)(SUF_SWITCH2_LINK_POLICY & 0xFFu),
                          (uint8_t)((SUF_SWITCH2_LINK_POLICY >> 8) & 0xFFu) };
        (void)suf_bt_send_hci_cmd(hal_uart3_tx, NULL, SUF_HCI_OP_WRITE_DEF_LINK_POL, lp, sizeof(lp));
    }
}

static void apply_boot_combo(uint32_t gpio_active_low) {
    suf_boot_action_t act = suf_recovery_decode_boot_combo(gpio_active_low);
    switch (act) {
    case SUF_BOOT_SDP_RECOVERY:
        hal_reboot_sdp();
        break;
    case SUF_BOOT_FACTORY_RESET:
        suf_settings_factory_reset(&g_settings);
        break;
    case SUF_BOOT_SLOT_B_WIFI:
        (void)suf_wifi_request_slot_b_handoff(&g_wifi, hal_wifi_hal(), true);
        break;
    case SUF_BOOT_PROFILE_XINPUT:
        g_settings.active_profile = SUF_PROFILE_XINPUT;
        break;
    case SUF_BOOT_PROFILE_UNIVERSAL_HID:
        g_settings.active_profile = SUF_PROFILE_UNIVERSAL_HID;
        break;
    case SUF_BOOT_PROFILE_STADIA:
        g_settings.active_profile = SUF_PROFILE_STADIA;
        break;
    case SUF_BOOT_PROFILE_SWITCH_PRO:
        g_settings.active_profile = SUF_PROFILE_SWITCH_PRO;
        break;
    case SUF_BOOT_PROFILE_DS4:
        g_settings.active_profile = SUF_PROFILE_DS4;
        break;
    case SUF_BOOT_NORMAL:
    default:
        break;
    }
}

static void handle_special_action(suf_special_action_t action, uint32_t now_ms) {
    switch (action) {
    case SUF_SPECIAL_MIC_MUTE:
        suf_audio_toggle_mic_mute(&g_audio);
        break;
    case SUF_SPECIAL_LED_CYCLE:
        g_settings.led_mode = (uint8_t)((g_settings.led_mode + 1u) % (SUF_LED_OFF + 1u));
        break;
    case SUF_SPECIAL_PROFILE_CYCLE:
        g_settings.active_profile = (uint8_t)((g_settings.active_profile + 1u) % SUF_PROFILE_COUNT);
        suf_power_trigger_profile_blink(&g_power, (suf_profile_id_t)g_settings.active_profile, now_ms);
        suf_usb_request_reenum(&g_usb, now_ms);
        break;
    case SUF_SPECIAL_VOL_UP:
        suf_audio_step_volume(&g_audio, 4);
        break;
    case SUF_SPECIAL_VOL_DOWN:
        suf_audio_step_volume(&g_audio, -4);
        break;
    case SUF_SPECIAL_NONE:
    case SUF_SPECIAL_PRECISION:
    default:
        break;
    }
}

int main(void) {
    hal_init_clocks_and_usb_phy();
    hal_systick_init(1000u);
    hal_gpio_init_buttons();
    hal_adc_init();
    hal_haptics_init();
    hal_uart3_init(115200u);
    hal_sai1_init_48k_16bit();
    hal_bq2742x_wake_pulse();

    suf_settings_defaults(&g_settings);
    suf_wifi_init(&g_wifi);
    apply_boot_combo(hal_gpio_read_buttons_active_low());

    uint32_t now_ms = hal_millis();
    suf_input_init(&g_input_ctx);
    suf_haptics_init(&g_haptics);
    suf_power_init(&g_power, now_ms);
    (void)suf_audio_init(&g_audio, hal_i2c1_bus(),
                         g_settings.usb_audio_enable != 0u,
                         g_settings.mic_default_muted != 0u);
    (void)suf_power_poll_i2c(hal_i2c1_bus(), g_settings.support_no_bat != 0u, &g_battery);
    bt_init_optional();

    suf_memset(&g_profile_rt, 0u, sizeof(g_profile_rt));
    g_profile_rt.battery_pct = g_battery.soc_pct;
    g_profile_rt.charging = g_battery.charging;
    g_profile_rt.rumble_enabled = true;

    suf_memset(&g_vendor, 0u, sizeof(g_vendor));
    g_vendor.settings = &g_settings;
    g_vendor.battery = g_battery;
    g_vendor.audio = g_audio.state;

    suf_usb_init(&g_usb, &g_settings, &g_profile_rt, &g_vendor, &g_haptics, &g_audio);

    uint32_t last_10ms = now_ms;
    uint32_t last_250ms = now_ms;
    uint32_t prev_buttons = 0u;
    suf_raw_input_t raw;

    for (;;) {
        now_ms = hal_millis();
        g_vendor.uptime_ms = now_ms;
        suf_usb_task(&g_usb, now_ms);

        hal_adc_read_raw(&raw);
        suf_input_process(&g_input_ctx, &raw, &g_settings, now_ms, &g_input_state);
        if (g_input_state.buttons != prev_buttons) {
            prev_buttons = g_input_state.buttons;
            suf_power_note_activity(&g_power, now_ms);
        }
        handle_special_action(g_input_state.assistant_event, now_ms);
        handle_special_action(g_input_state.capture_event, now_ms);
        suf_usb_send_input(&g_usb, &g_input_state, now_ms);

        if ((uint32_t)(now_ms - last_10ms) >= 10u) {
            last_10ms = now_ms;
            if (suf_audio_poll(&g_audio, now_ms) && g_settings.usb_audio_enable != 0u) {
                suf_usb_request_reenum(&g_usb, now_ms);
            }
            suf_haptics_update(&g_haptics,
                               g_settings.haptics_intensity_pct,
                               (suf_haptics_profile_t)g_settings.haptics_profile,
                               now_ms);
            hal_haptics_apply(g_haptics.pwm_left, g_haptics.pwm_right);
        }

        if ((uint32_t)(now_ms - last_250ms) >= 250u) {
            last_250ms = now_ms;
            (void)suf_power_poll_i2c(hal_i2c1_bus(), g_settings.support_no_bat != 0u, &g_battery);
            g_profile_rt.battery_pct = g_battery.soc_pct;
            g_profile_rt.charging = g_battery.charging;
            g_vendor.battery = g_battery;
            g_vendor.audio = g_audio.state;

            suf_led_out_t led;
            uint16_t rumble_max = (g_haptics.raw_left > g_haptics.raw_right)
                ? g_haptics.raw_left : g_haptics.raw_right;
            suf_led_mix(&g_power, &g_settings, &g_battery,
                        g_input_state.lt, g_input_state.rt,
                        rumble_max, g_audio.state.mic_active, now_ms, &led);
            (void)suf_lp5562_apply(hal_i2c2_bus(), &led);

            if (suf_power_check_auto_sleep(&g_power, g_settings.auto_sleep_min,
                                           g_battery.usb_power, now_ms)) {
                hal_haptics_apply(0u, 0u);
                hal_enter_stop_sleep();
                suf_power_note_activity(&g_power, hal_millis());
            }
        }

        if (g_vendor.test_haptics_requested) {
            g_vendor.test_haptics_requested = false;
            suf_haptics_set_test_override(&g_haptics, g_vendor.test_left, g_vendor.test_right,
                                          g_vendor.test_duration_ms, now_ms);
        }
        if (g_vendor.save_requested) {
            /* shortcut: settings remain in RAM until a dedicated post-bootloader NOR sector is assigned. */
            g_vendor.save_requested = false;
        }
        if (g_vendor.factory_reset_requested) {
            g_vendor.factory_reset_requested = false;
            suf_usb_request_reenum(&g_usb, now_ms);
        }
        if (g_vendor.reboot_request != SUF_REBOOT_NONE) {
            suf_reboot_mode_t mode = g_vendor.reboot_request;
            g_vendor.reboot_request = SUF_REBOOT_NONE;
            if (mode == SUF_REBOOT_SLOT_B_WIFI) {
                (void)suf_wifi_request_slot_b_handoff(&g_wifi, hal_wifi_hal(), true);
            } else if (mode == SUF_REBOOT_SDP_RECOVERY) {
                hal_reboot_sdp();
            } else {
                hal_reboot_normal();
            }
        }
    }
}
