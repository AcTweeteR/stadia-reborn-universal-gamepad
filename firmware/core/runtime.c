/* SPDX-License-Identifier: MIT */
#include "runtime.h"

#define SUF_BT_INPUT_INTERVAL_MS 8u /* ~125 Hz wireless gamepad cadence. */

#if !defined(SUF_BUILD_MINIMAL_USB)
static uint8_t clamp_u8(uint32_t v) {
    return (v > 255u) ? 255u : (uint8_t)v;
}
#endif

static uint8_t slots_valid_mask(const suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT]) {
    uint8_t mask = 0u;
    for (uint8_t i = 0u; i < SUF_BT_SLOT_COUNT; ++i) {
        if (slots[i].valid != 0u) {
            mask |= (uint8_t)(1u << i);
        }
    }
    return mask;
}

static void save_settings_if_nor(suf_runtime_t *rt) {
    suf_settings_refresh_crc(&rt->settings);
    if (!rt->nor_active) {
        return;
    }
    if (suf_store_save(&rt->nor_store.store, &rt->settings)) {
        rt->fault_mask &= (uint8_t)~SUF_FAULT_NOR;
    } else {
        rt->fault_mask |= SUF_FAULT_NOR;
    }
}

static void apply_boot_combo(suf_runtime_t *rt, uint32_t gpio_active_low) {
    suf_boot_action_t act = suf_recovery_decode_boot_combo(gpio_active_low);
    switch (act) {
    case SUF_BOOT_SDP_RECOVERY:
#if !defined(SUF_HOST_TEST)
        if (rt->board != NULL && rt->board->reboot_sdp != NULL) {
            rt->board->reboot_sdp(rt->board->ctx);
        }
#endif
        break;
    case SUF_BOOT_FACTORY_RESET:
        suf_settings_factory_reset(&rt->settings);
        break;
    case SUF_BOOT_SLOT_B_WIFI:
#if defined(SUF_BUILD_XIP) && !defined(SUF_HOST_TEST)
        /* Signal Google Bootloader A (SRC_GPR7 bit 1 = kSwitchToAppB) and reboot to stock Slot B. */
        *(volatile uint32_t *)0x400F8038u = 0x02u;
        __asm volatile("dsb" ::: "memory");
        if (rt->board != NULL && rt->board->reboot_normal != NULL) {
            rt->board->reboot_normal(rt->board->ctx);
        }
#endif
        break;
    case SUF_BOOT_PROFILE_XINPUT:
        rt->settings.active_profile = SUF_PROFILE_XINPUT;
        break;
    case SUF_BOOT_PROFILE_UNIVERSAL_HID:
        rt->settings.active_profile = SUF_PROFILE_UNIVERSAL_HID;
        break;
    case SUF_BOOT_PROFILE_STADIA:
        rt->settings.active_profile = SUF_PROFILE_STADIA;
        break;
    case SUF_BOOT_PROFILE_SWITCH_PRO:
        rt->settings.active_profile = SUF_PROFILE_SWITCH_PRO;
        break;
    case SUF_BOOT_PROFILE_DS4:
        rt->settings.active_profile = SUF_PROFILE_DS4;
        break;
    case SUF_BOOT_NORMAL:
    default:
        break;
    }
}

static void handle_special_action(suf_runtime_t *rt, suf_special_action_t action, uint32_t now_ms) {
    switch (action) {
    case SUF_SPECIAL_MIC_MUTE:
#if !defined(SUF_BUILD_MINIMAL_USB)
        (void)suf_audio_runtime_set_mic_muted(&rt->audio_rt, !rt->audio_rt.mgr.state.mic_muted);
#endif
        break;
    case SUF_SPECIAL_LED_CYCLE:
        rt->settings.led_mode = (uint8_t)((rt->settings.led_mode + 1u) % (SUF_LED_OFF + 1u));
        suf_settings_refresh_crc(&rt->settings);
        break;
    case SUF_SPECIAL_PROFILE_CYCLE:
        rt->settings.active_profile = (uint8_t)((rt->settings.active_profile + 1u) % SUF_PROFILE_COUNT);
        suf_settings_refresh_crc(&rt->settings);
        suf_power_trigger_profile_blink(&rt->power, (suf_profile_id_t)rt->settings.active_profile, now_ms);
        if (rt->board->usb_reenum != NULL) {
            rt->board->usb_reenum(rt->board->ctx, &rt->usb, now_ms);
        }
        break;
    case SUF_SPECIAL_VOL_UP:
#if !defined(SUF_BUILD_MINIMAL_USB)
        suf_audio_runtime_step_volume(&rt->audio_rt, 4);
#else
        suf_audio_step_volume(&rt->audio_stub, 4);
#endif
        break;
    case SUF_SPECIAL_VOL_DOWN:
#if !defined(SUF_BUILD_MINIMAL_USB)
        suf_audio_runtime_step_volume(&rt->audio_rt, -4);
#else
        suf_audio_step_volume(&rt->audio_stub, -4);
#endif
        break;
    case SUF_SPECIAL_NONE:
    case SUF_SPECIAL_PRECISION:
    default:
        break;
    }
}

void suf_runtime_sync_vendor(suf_runtime_t *rt) {
    if (rt == NULL) {
        return;
    }
    rt->profile_rt.battery_pct = rt->battery.soc_pct;
    rt->profile_rt.charging = rt->battery.charging;

    rt->vendor.battery = rt->battery;
    rt->vendor.persistence_mode = rt->nor_active ? 1u : 0u;
    rt->vendor.bt_slots_ro = rt->settings.bt_slots;
    rt->vendor.bt_active_slot = rt->settings.active_bt_slot;
    rt->vendor.bt_slot_valid_mask = slots_valid_mask(rt->settings.bt_slots);

#if !defined(SUF_BUILD_MINIMAL_USB)
    rt->bt_profile.battery_pct = rt->battery.soc_pct;
    rt->bt_profile.charging = rt->battery.charging;
    rt->vendor.audio = rt->audio_rt.mgr.state;
    rt->vendor.audio_rt_state = (uint8_t)rt->audio_rt.rt_state;
    rt->vendor.audio_fault_count = clamp_u8(rt->audio_rt.fault_count);
    rt->vendor.audio_playback_missing = rt->audio_rt.uac.pcm.stats.playback_missing;
    rt->vendor.audio_playback_dropped = rt->audio_rt.uac.pcm.stats.playback_dropped;
    rt->vendor.audio_capture_dropped = rt->audio_rt.uac.pcm.stats.capture_dropped;
    rt->vendor.audio_feedback_q16 = rt->audio_rt.last_feedback_q16;

    if (rt->audio_rt.rt_state == SUF_AUDIO_STATE_FAULT) {
        rt->fault_mask |= SUF_FAULT_AUDIO;
    }
    if (rt->bt_rt.state == SUF_BT_STATE_FAULT) {
        rt->fault_mask |= SUF_FAULT_BT;
    }

    rt->vendor.bt_state = (uint8_t)rt->bt_rt.state;
    rt->vendor.bt_mode = (uint8_t)rt->bt_rt.mode;
    rt->vendor.bt_connected = (rt->bt_rt.state == SUF_BT_STATE_CONNECTED);
    rt->vendor.bt_last_error = rt->bt_rt.last_error;
    rt->vendor.bt_boot_state = (uint8_t)rt->bt_rt.boot.state;
    rt->vendor.bt_boot_error = (uint8_t)rt->bt_rt.boot.error;
    rt->profile_rt.bt_connected = rt->vendor.bt_connected;
    rt->vendor.bt_fault_count = clamp_u8(rt->bt_rt.fault_count);
    rt->vendor.bt_active_slot = rt->bt_rt.active_slot;
#else
    rt->vendor.audio = rt->audio_stub.state;
    rt->vendor.audio_rt_state = (uint8_t)SUF_AUDIO_STATE_DISABLED_UNVERIFIED;
    rt->vendor.audio_fault_count = 0u;
    rt->vendor.audio_playback_missing = 0u;
    rt->vendor.audio_playback_dropped = 0u;
    rt->vendor.audio_capture_dropped = 0u;
    rt->vendor.audio_feedback_q16 = 0u;

    rt->vendor.bt_state = (uint8_t)SUF_BT_STATE_DISABLED;
    rt->vendor.bt_mode = (uint8_t)rt->board->bt_default_mode;
    rt->vendor.bt_connected = false;
    rt->vendor.bt_fault_count = 0u;
#endif
    rt->vendor.fault_mask = rt->fault_mask;
}

static void handle_vendor_requests(suf_runtime_t *rt, uint32_t now_ms) {
    if (rt->vendor.save_requested) {
        rt->vendor.save_requested = false;
        save_settings_if_nor(rt);
    }
    if (rt->vendor.factory_reset_requested) {
        rt->vendor.factory_reset_requested = false;
        save_settings_if_nor(rt);
        if (rt->board->usb_reenum != NULL) {
            rt->board->usb_reenum(rt->board->ctx, &rt->usb, now_ms);
        }
    }
    if (rt->vendor.test_haptics_requested) {
        rt->vendor.test_haptics_requested = false;
#if defined(SUF_HOST_TEST)
        if (rt->board->haptics_hw_verified) {
            suf_haptics_set_test_override(
                &rt->haptics, rt->vendor.test_left, rt->vendor.test_right,
                rt->vendor.test_duration_ms, now_ms);
        }
#endif
    }
#if !defined(SUF_BUILD_MINIMAL_USB)
    if (rt->vendor.bt_switch_slot_requested) {
        rt->vendor.bt_switch_slot_requested = false;
        (void)suf_bt_runtime_switch_slot(&rt->bt_rt, rt->vendor.bt_target_slot, now_ms);
    }
    if (rt->vendor.bt_clear_slot_requested) {
        rt->vendor.bt_clear_slot_requested = false;
        (void)suf_bt_runtime_clear_slot(&rt->bt_rt, rt->vendor.bt_clear_slot_idx);
    }
    if (rt->vendor.bt_clear_all_requested) {
        rt->vendor.bt_clear_all_requested = false;
        suf_bt_runtime_clear_all_slots(&rt->bt_rt);
    }
    if (rt->vendor.bt_disconnect_requested) {
        rt->vendor.bt_disconnect_requested = false;
        suf_bt_runtime_disconnect(&rt->bt_rt, now_ms);
    }
    if (rt->vendor.bt_reconnect_requested) {
        rt->vendor.bt_reconnect_requested = false;
        (void)suf_bt_runtime_reconnect(&rt->bt_rt, now_ms);
    }
#else
    rt->vendor.bt_switch_slot_requested = false;
    rt->vendor.bt_clear_slot_requested = false;
    rt->vendor.bt_clear_all_requested = false;
    rt->vendor.bt_disconnect_requested = false;
    rt->vendor.bt_reconnect_requested = false;
#endif
    if (rt->vendor.reboot_request != SUF_REBOOT_NONE) {
        suf_reboot_mode_t mode = rt->vendor.reboot_request;
        rt->vendor.reboot_request = SUF_REBOOT_NONE;
        if (mode == SUF_REBOOT_NORMAL && rt->board->reboot_normal != NULL) {
            rt->board->reboot_normal(rt->board->ctx);
        } else if (mode == SUF_REBOOT_SDP_RECOVERY && rt->board->reboot_sdp != NULL) {
            rt->board->reboot_sdp(rt->board->ctx);
        }
        /* SLOT_B_WIFI stays no-op on unverified boards. */
    }
}

bool suf_runtime_init(suf_runtime_t *rt, const suf_board_ops_t *board) {
    if (rt == NULL || board == NULL) {
        return false;
    }
    suf_memset(rt, 0u, sizeof(*rt));
    rt->board = board;

    if (board->init_clocks != NULL && !board->init_clocks(board->ctx)) {
        return false;
    }
    if (board->init_peripherals != NULL) {
        board->init_peripherals(board->ctx);
    }

    if (board->nor_ops != NULL && board->nor_policy != NULL) {
        if (suf_nor_store_open(&rt->nor_store, board->nor_ops, board->nor_policy)) {
            rt->nor_active = true;
            if (!suf_store_load(&rt->nor_store.store, &rt->settings)) {
                suf_settings_defaults(&rt->settings);
                rt->fault_mask |= SUF_FAULT_NOR;
            }
        } else {
            suf_settings_defaults(&rt->settings);
            rt->fault_mask |= SUF_FAULT_NOR;
        }
    } else {
        suf_settings_defaults(&rt->settings);
    }

    suf_wifi_init(&rt->wifi);
    uint32_t boot_gpio = (board->read_buttons != NULL)
                             ? board->read_buttons(board->ctx)
                             : SUF_BTN_ALL_MASK;
    apply_boot_combo(rt, boot_gpio);
    suf_settings_refresh_crc(&rt->settings);
    rt->vendor.nor_ctx = board->ctx;
    rt->vendor.nor_read = board->nor_read;
    rt->vendor.nor_erase_4k = board->nor_erase_4k;
    rt->vendor.nor_prog_page = board->nor_prog_page;

    uint32_t now_ms = (board->millis != NULL) ? board->millis(board->ctx) : 0u;
    suf_input_init(&rt->input_ctx);
    suf_haptics_init(&rt->haptics);
    suf_power_init(&rt->power, now_ms);
    if (board->i2c1 != NULL) {
        if (!suf_power_poll_i2c(board->i2c1, rt->settings.support_no_bat != 0u, &rt->battery)) {
            rt->fault_mask |= SUF_FAULT_POWER;
        }
    }

    rt->profile_rt.battery_pct = rt->battery.soc_pct;
    rt->profile_rt.charging = rt->battery.charging;
    rt->profile_rt.rumble_enabled = false;

#if !defined(SUF_BUILD_MINIMAL_USB)
    /* WM8904 (0x1A) and TS3A227E (0x3B) share LPI2C1 per docs/ARCHITECTURE.md. */
    bool clock_ready = board->audio_hw_verified && board->prepare_audio_clock &&
                       board->prepare_audio_clock(board->ctx);
    bool audio_ok = suf_audio_runtime_init(
        &rt->audio_rt,
        board->i2c1,
        board->sai_ops,
        clock_ready,
        rt->settings.usb_audio_enable != 0u,
        rt->settings.mic_default_muted != 0u);
    if ((board->audio_hw_verified && !clock_ready) || !audio_ok || rt->audio_rt.rt_state == SUF_AUDIO_STATE_FAULT) {
        rt->fault_mask |= SUF_FAULT_AUDIO;
    }

    if (board->bt_enabled) {
        suf_bt_mode_t bt_mode = board->bt_default_mode;
#if defined(SUF_BUILD_XIP) && !defined(SUF_HOST_TEST)
        if (board->bt_ops.get_entropy != NULL &&
            (rt->settings.active_profile == SUF_PROFILE_XINPUT ||
             rt->settings.active_profile == SUF_PROFILE_UNIVERSAL_HID)) {
            bt_mode = SUF_BT_MODE_BLE;
        } else {
            bt_mode = SUF_BT_MODE_CLASSIC;
        }
#endif
        suf_bt_runtime_init(
            &rt->bt_rt,
            &board->bt_ops,
            bt_mode,
            (suf_profile_id_t)rt->settings.active_profile,
            rt->settings.bt_slots,
            &rt->settings.active_bt_slot,
            &rt->bt_profile,
            &rt->bt_haptics);
        (void)suf_bt_runtime_start(&rt->bt_rt, now_ms);
        if (rt->bt_rt.state == SUF_BT_STATE_FAULT) {
            rt->fault_mask |= SUF_FAULT_BT;
        }
    }
#else
    rt->audio_stub.state.mic_muted = true;
    rt->audio_stub.mic_default_muted = true;
#endif

    rt->vendor.settings = &rt->settings;
    rt->vendor.uptime_ms = now_ms;
    suf_runtime_sync_vendor(rt);

    if (board->usb_init != NULL) {
#if !defined(SUF_BUILD_MINIMAL_USB)
        board->usb_init(
            board->ctx, &rt->usb, &rt->settings, &rt->profile_rt,
            &rt->vendor, &rt->haptics, &rt->audio_rt.mgr, &rt->audio_rt);
#else
        board->usb_init(
            board->ctx, &rt->usb, &rt->settings, &rt->profile_rt,
            &rt->vendor, &rt->haptics, &rt->audio_stub, NULL);
#endif
    }

    rt->last_1ms = now_ms;
    rt->last_10ms = now_ms;
    rt->last_250ms = now_ms;
    rt->last_bt_input_ms = now_ms - SUF_BT_INPUT_INTERVAL_MS;
    rt->initialized = true;
    return true;
}

void suf_runtime_attach_sai_dma_buffers(suf_runtime_t *rt, suf_sai_dma_buffers_t *bufs) {
#if !defined(SUF_BUILD_MINIMAL_USB)
    if (rt == NULL) {
        return;
    }
    suf_sai_edma_attach_buffers(&rt->audio_rt.dma, bufs);
#else
    (void)rt;
    (void)bufs;
#endif
}

void suf_runtime_tick(suf_runtime_t *rt) {
    if (rt == NULL || !rt->initialized || rt->board == NULL) {
        return;
    }
    const suf_board_ops_t *board = rt->board;
    uint32_t now_ms = (board->millis != NULL) ? board->millis(board->ctx) : rt->tick_count;
    rt->tick_count++;
    rt->vendor.uptime_ms = now_ms;

#if !defined(SUF_BUILD_MINIMAL_USB)
    if (rt->audio_rt.hw_verified && board->poll_audio &&
        rt->audio_rt.rt_state != SUF_AUDIO_STATE_FAULT &&
        !board->poll_audio(board->ctx, &rt->audio_rt, now_ms)) {
        suf_audio_runtime_transport_error(&rt->audio_rt);
        rt->fault_mask |= SUF_FAULT_AUDIO;
    }
#endif
    if (board->usb_task != NULL) {
        board->usb_task(board->ctx, &rt->usb, now_ms);
    }

    /* Poll USB and DMA continuously. ADC, filtering and HID are per ms.
     * Drain HCI between samples as UART FIFO capacity is much less than 1 ms. */
    if (now_ms == rt->last_1ms) {
#if !defined(SUF_BUILD_MINIMAL_USB)
        if (board->bt_enabled) suf_bt_runtime_tick(&rt->bt_rt, now_ms);
#endif
        return;
    }
    rt->last_1ms = now_ms;

    suf_raw_input_t raw;
    suf_memset(&raw, 0u, sizeof(raw));
    uint32_t gpio_raw = (board->read_buttons != NULL)
                            ? board->read_buttons(board->ctx)
                            : SUF_BTN_ALL_MASK;
    raw.gpio_active_low = gpio_raw;
    if (board->read_adc != NULL && board->read_adc(board->ctx, &raw)) {
        rt->vendor.raw_valid = true;
        rt->vendor.raw = raw;
        ++rt->vendor.raw_sequence;
        rt->fault_mask &= (uint8_t)~SUF_FAULT_ADC;
    } else {
        /* Release axes on ADC failure while keeping digital buttons active. */
        rt->vendor.raw_valid = false;
        rt->fault_mask |= SUF_FAULT_ADC;
        raw.gpio_active_low = gpio_raw;
        for (unsigned i = 0u; i < 4u; ++i) {
            raw.stick_adc[i] = rt->settings.stick_center[i];
        }
        for (unsigned i = 0u; i < 2u; ++i) {
            raw.trig_adc[i] = rt->settings.trig_idle_adc[i];
        }
    }

    suf_input_process(&rt->input_ctx, &raw, &rt->settings, now_ms, &rt->input_state);
    const suf_input_state_t *in = &rt->input_state;
    if (in->buttons != rt->prev_buttons || in->buttons ||
        in->lx > 4096 || in->lx < -4096 || in->ly > 4096 || in->ly < -4096 ||
        in->rx > 4096 || in->rx < -4096 || in->ry > 4096 || in->ry < -4096 ||
        in->lt > 4096 || in->rt > 4096) {
        rt->prev_buttons = rt->input_state.buttons;
        suf_power_note_activity(&rt->power, now_ms);
    }
    handle_special_action(rt, rt->input_state.assistant_event, now_ms);
    handle_special_action(rt, rt->input_state.capture_event, now_ms);

#if !defined(SUF_BUILD_MINIMAL_USB)
    if (board->bt_enabled) {
        if ((rt->input_state.buttons & SUF_BTN_STADIA) != 0u) {
            uint8_t cur_mask = (uint8_t)(rt->input_state.buttons & 0x0Fu);
            uint8_t rising = (uint8_t)(cur_mask & (uint8_t)~rt->prev_slot_combo_mask);
            if (rising != 0u) {
                for (uint8_t slot = 0u; slot < SUF_BT_SLOT_COUNT; ++slot) {
                    if ((rising & (1u << slot)) != 0u) {
                        (void)suf_bt_runtime_switch_slot(&rt->bt_rt, slot, now_ms);
                        break;
                    }
                }
            }
            rt->prev_slot_combo_mask = cur_mask;
        } else {
            rt->prev_slot_combo_mask = 0u;
        }
    }
#endif

    if (board->usb_send_input != NULL) {
        board->usb_send_input(board->ctx, &rt->usb, &rt->input_state, now_ms);
    }

#if !defined(SUF_BUILD_MINIMAL_USB)
    if (board->bt_enabled) {
        suf_bt_runtime_tick(&rt->bt_rt, now_ms);
        if (rt->bt_rt.state == SUF_BT_STATE_FAULT) {
            rt->fault_mask |= SUF_FAULT_BT;
        }
        if (rt->bt_rt.state == SUF_BT_STATE_CONNECTED) {
            if ((uint32_t)(now_ms - rt->last_bt_input_ms) >= SUF_BT_INPUT_INTERVAL_MS) {
                rt->last_bt_input_ms = now_ms;
                (void)suf_bt_runtime_send_input(&rt->bt_rt, &rt->input_state, now_ms);
            }
            if (!rt->last_bt_battery_valid || rt->battery.soc_pct != rt->last_bt_battery_pct) {
                if (suf_bt_runtime_send_battery(&rt->bt_rt, rt->battery.soc_pct)) {
                    rt->last_bt_battery_pct = rt->battery.soc_pct;
                    rt->last_bt_battery_valid = true;
                }
            }
        } else {
            rt->last_bt_battery_valid = false;
        }
        if (rt->bt_rt.slots_dirty) {
            rt->bt_rt.slots_dirty = false;
            save_settings_if_nor(rt);
        }
    }
#endif

    if ((uint32_t)(now_ms - rt->last_10ms) >= 10u) {
        rt->last_10ms = now_ms;
#if !defined(SUF_BUILD_MINIMAL_USB)
        bool jack_changed = suf_audio_runtime_poll(&rt->audio_rt, now_ms);
        if (rt->audio_rt.rt_state == SUF_AUDIO_STATE_FAULT) {
            rt->fault_mask |= SUF_FAULT_AUDIO;
        }
        rt->profile_rt.inline_buttons =
            board->audio_hw_verified && rt->audio_rt.rt_state != SUF_AUDIO_STATE_FAULT
            ? rt->audio_rt.mgr.state.inline_buttons : 0u;
        if (jack_changed && board->audio_hw_verified &&
            rt->settings.usb_audio_enable != 0u && board->usb_reenum != NULL) {
            rt->audio_rt.jack_changed_pending = false;
            board->usb_reenum(board->ctx, &rt->usb, now_ms);
        }
#endif

        suf_haptics_update(
            &rt->haptics,
            rt->settings.haptics_intensity_pct,
            (suf_haptics_profile_t)rt->settings.haptics_profile,
            now_ms);
        uint16_t left = rt->haptics.pwm_left, right = rt->haptics.pwm_right;
#if !defined(SUF_BUILD_MINIMAL_USB)
        /* Never let USB loss reset the radio's profile state or vice versa. */
        suf_haptics_update(&rt->bt_haptics, rt->settings.haptics_intensity_pct,
                           (suf_haptics_profile_t)rt->settings.haptics_profile, now_ms);
        if (!rt->haptics.test_override && board->bt_enabled &&
            rt->bt_rt.state == SUF_BT_STATE_CONNECTED) {
            if (rt->bt_haptics.pwm_left > left) left = rt->bt_haptics.pwm_left;
            if (rt->bt_haptics.pwm_right > right) right = rt->bt_haptics.pwm_right;
        }
#endif
        if (board->haptics_hw_verified) {
            if (rt->fault_mask & (SUF_FAULT_MOTOR | SUF_FAULT_POWER)) left = right = 0;
            if (!board->set_haptics_pwm || !board->set_haptics_pwm(board->ctx, left, right))
                rt->fault_mask |= SUF_FAULT_MOTOR;
        }
    }

    if ((uint32_t)(now_ms - rt->last_250ms) >= 250u) {
        rt->last_250ms = now_ms;
        if (board->i2c1 != NULL) {
            if (suf_power_poll_i2c(board->i2c1, rt->settings.support_no_bat != 0u, &rt->battery)) {
                rt->fault_mask &= (uint8_t)~SUF_FAULT_POWER;
            } else {
                rt->fault_mask |= SUF_FAULT_POWER;
            }
        }

        suf_led_out_t led;
        uint16_t rumble_max = (rt->haptics.raw_left > rt->haptics.raw_right)
                                  ? rt->haptics.raw_left
                                  : rt->haptics.raw_right;
#if !defined(SUF_BUILD_MINIMAL_USB)
        bool mic_active = rt->audio_rt.mgr.state.mic_active;
#else
        bool mic_active = rt->audio_stub.state.mic_active;
#endif
        suf_led_mix(
            &rt->power, &rt->settings, &rt->battery,
            rt->input_state.lt, rt->input_state.rt,
            rumble_max, mic_active, now_ms, &led);
        if (board->i2c2 != NULL) {
            (void)suf_lp5562_apply(board->i2c2, &led);
        }

        suf_runtime_sync_vendor(rt);

        if (suf_power_check_auto_sleep(
                &rt->power, rt->settings.auto_sleep_min, rt->battery.usb_power, now_ms)) {
#if !defined(SUF_BUILD_MINIMAL_USB)
            if (rt->audio_rt.hw_verified) suf_audio_runtime_usb_disconnect(&rt->audio_rt);
            suf_haptics_init(&rt->bt_haptics);
            if (board->bt_enabled) {
                suf_bt_runtime_prepare_sleep(&rt->bt_rt, now_ms);
            }
#endif
            suf_haptics_init(&rt->haptics);
            if (board->haptics_hw_verified && board->set_haptics_pwm &&
                !board->set_haptics_pwm(board->ctx, 0, 0)) {
                rt->fault_mask |= SUF_FAULT_MOTOR;
                rt->power.sleeping = false;
                return;
            }
            if (board->enter_stop_sleep != NULL) {
                board->enter_stop_sleep(board->ctx);
            }
            rt->sleep_count++;
            uint32_t wake_ms = (board->millis != NULL) ? board->millis(board->ctx) : now_ms;
            rt->power.sleeping = false;
            suf_power_note_activity(&rt->power, wake_ms);
#if !defined(SUF_BUILD_MINIMAL_USB)
            if (board->bt_enabled) {
                suf_bt_runtime_resume(&rt->bt_rt, wake_ms);
            }
#endif
        }
    }

    handle_vendor_requests(rt, now_ms);
    suf_runtime_sync_vendor(rt);
}
