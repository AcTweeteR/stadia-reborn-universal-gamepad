/* SPDX-License-Identifier: MIT */
#include "bt_runtime.h"
#include "ble_crypto.h"

#define SUF_BT_UART_INIT_BAUD       115200u
#define SUF_BT_RX_BUDGET_BYTES      256u
#define SUF_BT_TX_FRAGS_PER_TICK    4u
#define SUF_BT_CLASSIC_MTU_FALLBACK 251u
#define SUF_BT_LE_MTU_FALLBACK      27u
#define SUF_BT_CREDITS_FALLBACK     4u
#define SUF_BT_NO_SLOT              0xFFu
#define SUF_BT_HCI_ERR_REMOTE_TERM  0x13u
#define SUF_BT_CID_SDP_LOCAL        0x0040u
#define SUF_BT_CID_HID_CTRL_LOCAL   0x0041u
#define SUF_BT_CID_HID_INTR_LOCAL   0x0042u

_Static_assert(sizeof(suf_bt_runtime_t) <= 8192u, "suf_bt_runtime_t exceeds 8 KiB");

static suf_profile_id_t resolve_effective_profile(suf_bt_mode_t mode, suf_profile_id_t profile) {
    if (mode == SUF_BT_MODE_BLE) {
        return (profile == SUF_PROFILE_XINPUT) ? SUF_PROFILE_XINPUT : SUF_PROFILE_UNIVERSAL_HID;
    }
    if ((uint32_t)profile >= (uint32_t)SUF_PROFILE_COUNT || profile == SUF_PROFILE_XINPUT) {
        return SUF_PROFILE_UNIVERSAL_HID;
    }
    return profile;
}

static uint8_t sync_active_slot(suf_bt_runtime_t *rt) {
    if (rt->active_slot_ptr != NULL && *rt->active_slot_ptr < SUF_BT_SLOT_COUNT) {
        rt->active_slot = *rt->active_slot_ptr;
    } else if (rt->active_slot >= SUF_BT_SLOT_COUNT) {
        rt->active_slot = 0u;
    }
    return rt->active_slot;
}

static void set_active_slot(suf_bt_runtime_t *rt, uint8_t slot) {
    rt->active_slot = slot;
    if (rt->active_slot_ptr != NULL) {
        *rt->active_slot_ptr = slot;
    }
    rt->ble.bond_slot = slot;
}

static void stop_haptics(suf_bt_runtime_t *rt, uint32_t now_ms) {
    if (rt->haptics == NULL) {
        return;
    }
    suf_haptics_cmd_t stop = { 0u, 0u, now_ms };
    suf_haptics_set_cmd(rt->haptics, &stop, now_ms);
    suf_haptics_update(rt->haptics, 0u, SUF_HAPTICS_PROF_LINEAR, now_ms);
}

static void teardown_link(suf_bt_runtime_t *rt, uint32_t now_ms) {
    suf_hci_acl_link(&rt->acl_rx, false, 0u);
    suf_acl_tx_disconnect(&rt->acl_tx);
    suf_classic_link_init(&rt->l2cap, suf_acl_tx_enqueue, &rt->acl_tx);
    suf_hid_classic_reset_link(&rt->hid_classic);
    suf_ble_hogp_on_disconnect(&rt->ble);
    suf_ble_secure_zero(rt->pending_stk, sizeof(rt->pending_stk));
    rt->stk_valid = false;
    stop_haptics(rt, now_ms);
    if (rt->profile_rt != NULL) {
        rt->profile_rt->bt_connected = false;
    }
}

static void enter_fault(suf_bt_runtime_t *rt, uint8_t err, uint32_t now_ms) {
    if (rt->state == SUF_BT_STATE_FAULT) {
        return;
    }
    teardown_link(rt, now_ms);
    rt->state = SUF_BT_STATE_FAULT;
    rt->last_error = err;
    rt->fault_count++;
    rt->sleep_pending = false;
    rt->pending_switch_slot = SUF_BT_NO_SLOT;
}

static void pump_acl_tx(suf_bt_runtime_t *rt, uint8_t max_frags, uint32_t now_ms) {
    if (!rt->acl_tx.connected) {
        return;
    }
    for (uint8_t i = 0u; i < max_frags; i++) {
        int res = suf_acl_tx_pump(&rt->acl_tx);
        if (res < 0) {
            enter_fault(rt, SUF_BT_ERR_ACL_TX, now_ms);
            return;
        }
        if (res == 0) {
            return;
        }
    }
}

static void configure_hci_identity(suf_bt_runtime_t *rt) {
    if (rt->mode == SUF_BT_MODE_BLE) {
        uint8_t adv[SUF_HCI_ADV_MAX_LEN];
        uint8_t scan[SUF_HCI_ADV_MAX_LEN];
        size_t adv_len = suf_ble_hogp_build_adv(&rt->ble, adv, sizeof(adv));
        size_t scan_len = suf_ble_hogp_build_scan_rsp(&rt->ble, scan, sizeof(scan));
        const char *name = (rt->effective_profile == SUF_PROFILE_XINPUT)
                               ? SUF_XBOX_BLE_NAME
                               : "SUF Universal Gamepad";
        suf_hci_dispatch_configure_identity(
            &rt->hci, true, name, adv, (uint8_t)adv_len, scan, (uint8_t)scan_len);
    } else {
        const char *name = "SUF Universal Gamepad";
        if (rt->effective_profile == SUF_PROFILE_SWITCH_PRO) {
            name = "Pro Controller";
        } else if (rt->effective_profile == SUF_PROFILE_DS4) {
            name = "Wireless Controller";
        } else if (rt->effective_profile == SUF_PROFILE_STADIA) {
            name = "Stadia Controller";
        }
        suf_hci_dispatch_configure_identity(&rt->hci, false, name, NULL, 0u, NULL, 0u);
    }
}

static void update_connected_state(suf_bt_runtime_t *rt) {
    if (rt->state != SUF_BT_STATE_CONNECTING && rt->state != SUF_BT_STATE_CONNECTED) {
        return;
    }
    bool ready = false;
    if (rt->hci.link_type == SUF_HCI_LINK_CLASSIC) {
        ready = suf_classic_channel(&rt->l2cap, SUF_CLASSIC_HID_CONTROL_PSM, NULL, NULL, NULL) &&
                suf_classic_channel(&rt->l2cap, SUF_CLASSIC_HID_INTERRUPT_PSM, NULL, NULL, NULL);
    } else if (rt->hci.link_type == SUF_HCI_LINK_BLE) {
        ready = rt->ble.connected && (rt->ble.input_cccd & 0x0001u) != 0u &&
                (!rt->ble.require_encryption || rt->ble.encrypted);
    }
    rt->state = ready ? SUF_BT_STATE_CONNECTED : SUF_BT_STATE_CONNECTING;
    if (rt->profile_rt != NULL) {
        rt->profile_rt->bt_connected = ready;
    }
}

static void initiate_slot_action(suf_bt_runtime_t *rt, uint8_t slot_idx) {
    if (rt->slots == NULL || slot_idx >= SUF_BT_SLOT_COUNT || !rt->slots[slot_idx].valid) {
        return;
    }
    if (rt->mode == SUF_BT_MODE_CLASSIC && rt->slots[slot_idx].addr_type == 0u) {
        (void)suf_hci_dispatch_page_peer(&rt->hci, rt->slots[slot_idx].bd_addr);
    } else if (rt->mode == SUF_BT_MODE_BLE) {
        (void)suf_hci_dispatch_set_adv_enable(&rt->hci, true);
    } else {
        (void)suf_hci_dispatch_set_scan_enable(&rt->hci, 0x03u);
    }
}

static void on_classic_connected(void *ctx, uint16_t handle, const uint8_t bd_addr[6]) {
    suf_bt_runtime_t *rt = (suf_bt_runtime_t *)ctx;
    (void)bd_addr;
    teardown_link(rt, rt->now_ms);
    suf_hci_acl_link(&rt->acl_rx, true, handle);
    uint16_t mtu = (rt->hci.classic_acl_mtu >= 4u)
                       ? rt->hci.classic_acl_mtu
                       : SUF_BT_CLASSIC_MTU_FALLBACK;
    uint16_t credits = (rt->hci.classic_acl_credits > 0u)
                           ? rt->hci.classic_acl_credits
                           : SUF_BT_CREDITS_FALLBACK;
    if (!suf_acl_tx_init(&rt->acl_tx, handle, mtu, credits, rt->ops->uart_tx, rt->ops->ctx)) {
        enter_fault(rt, SUF_BT_ERR_ACL_TX, rt->now_ms);
        return;
    }
    suf_classic_link_init(&rt->l2cap, suf_acl_tx_enqueue, &rt->acl_tx);
    suf_hid_classic_init(&rt->hid_classic, rt->effective_profile, rt->profile_rt, rt->haptics);
    if (rt->hci.encrypted) {
        suf_classic_set_hid_authorized(&rt->l2cap, true);
    }
    rt->state = SUF_BT_STATE_CONNECTING;
}

static void on_le_connected(
    void *ctx, uint16_t handle, uint8_t addr_type, const uint8_t bd_addr[6]) {
    suf_bt_runtime_t *rt = (suf_bt_runtime_t *)ctx;
    teardown_link(rt, rt->now_ms);
    suf_hci_acl_link(&rt->acl_rx, true, handle);
    uint16_t mtu = (rt->hci.le_acl_mtu >= 4u)
                       ? rt->hci.le_acl_mtu
                       : SUF_BT_LE_MTU_FALLBACK;
    uint16_t credits = (rt->hci.le_acl_credits > 0u)
                           ? rt->hci.le_acl_credits
                           : SUF_BT_CREDITS_FALLBACK;
    if (!suf_acl_tx_init(&rt->acl_tx, handle, mtu, credits, rt->ops->uart_tx, rt->ops->ctx)) {
        enter_fault(rt, SUF_BT_ERR_ACL_TX, rt->now_ms);
        return;
    }
    rt->ble.bond_slot = sync_active_slot(rt);
    suf_ble_hogp_on_connect(&rt->ble, addr_type, bd_addr);
    rt->state = SUF_BT_STATE_CONNECTING;
}

static void on_disconnected(void *ctx, uint16_t handle, uint8_t reason) {
    suf_bt_runtime_t *rt = (suf_bt_runtime_t *)ctx;
    (void)handle;
    rt->last_disconnect_reason = reason;
    teardown_link(rt, rt->now_ms);
    if (rt->state == SUF_BT_STATE_SUSPENDED || rt->state == SUF_BT_STATE_FAULT) {
        return;
    }
    if (rt->sleep_pending) {
        rt->sleep_pending = false;
        rt->state = SUF_BT_STATE_SUSPENDED;
        if (rt->mode == SUF_BT_MODE_BLE) {
            (void)suf_hci_dispatch_set_adv_enable(&rt->hci, false);
        } else {
            (void)suf_hci_dispatch_set_scan_enable(&rt->hci, 0x00u);
        }
        return;
    }
    if (rt->hci.cfg_state != SUF_HCI_CFG_READY || rt->hci.fault) {
        return;
    }
    rt->state = SUF_BT_STATE_READY;
    if (rt->pending_switch_slot < SUF_BT_SLOT_COUNT) {
        uint8_t slot = rt->pending_switch_slot;
        rt->pending_switch_slot = SUF_BT_NO_SLOT;
        initiate_slot_action(rt, slot);
    } else if (rt->mode == SUF_BT_MODE_BLE) {
        (void)suf_hci_dispatch_set_adv_enable(&rt->hci, true);
    } else {
        (void)suf_hci_dispatch_set_scan_enable(&rt->hci, 0x03u);
    }
}

static void on_security_change(
    void *ctx, uint16_t handle, bool authenticated, bool encrypted) {
    suf_bt_runtime_t *rt = (suf_bt_runtime_t *)ctx;
    (void)handle;
    if (rt->hci.link_type == SUF_HCI_LINK_CLASSIC) {
        suf_classic_set_hid_authorized(&rt->l2cap, authenticated || encrypted);
        if (rt->l2cap.fault) {
            enter_fault(rt, SUF_BT_ERR_L2CAP, rt->now_ms);
        }
    } else if (rt->hci.link_type == SUF_HCI_LINK_BLE) {
        uint8_t prev = rt->ble.smp_state;
        suf_ble_hogp_on_encryption_change(&rt->ble, encrypted);
        if (prev != (uint8_t)SUF_SMP_BONDED && rt->ble.smp_state == (uint8_t)SUF_SMP_BONDED) {
            rt->slots_dirty = true;
        }
        update_connected_state(rt);
    }
}

static void on_hw_error(void *ctx, uint8_t code) {
    suf_bt_runtime_t *rt = (suf_bt_runtime_t *)ctx;
    rt->hw_error_code = code;
    enter_fault(rt, SUF_BT_ERR_HW_ERROR, rt->now_ms);
}

static void on_slot_updated(void *ctx, uint8_t slot_idx) {
    suf_bt_runtime_t *rt = (suf_bt_runtime_t *)ctx;
    (void)slot_idx;
    rt->slots_dirty = true;
}

static bool on_num_completed(void *ctx, const uint8_t *event, size_t len) {
    suf_bt_runtime_t *rt = (suf_bt_runtime_t *)ctx;
    if (!rt->acl_tx.connected) {
        return true;
    }
    return suf_acl_tx_event(&rt->acl_tx, event, len);
}

static void on_ble_stk_ready(void *ctx, const uint8_t stk_le[16]) {
    suf_bt_runtime_t *rt = (suf_bt_runtime_t *)ctx;
    suf_memcpy(rt->pending_stk, stk_le, 16u);
    rt->stk_valid = true;
}

static const suf_hci_dispatch_cb_t k_hci_cb = {
    .on_classic_connected = on_classic_connected,
    .on_le_connected = on_le_connected,
    .on_disconnected = on_disconnected,
    .on_security_change = on_security_change,
    .on_hw_error = on_hw_error,
    .on_slot_updated = on_slot_updated,
    .on_num_completed = on_num_completed
};

static void on_l2cap_sdu(void *ctx, uint16_t cid, const uint8_t *sdu, size_t len) {
    suf_bt_runtime_t *rt = (suf_bt_runtime_t *)ctx;
    if (rt->state == SUF_BT_STATE_FAULT) {
        return;
    }
    if (rt->hci.link_type == SUF_HCI_LINK_CLASSIC) {
        uint16_t local = 0u;
        uint16_t peer = 0u;
        uint16_t mtu = 0u;
        if (cid == SUF_CLASSIC_SIGNAL_CID) {
            (void)suf_classic_signal(&rt->l2cap, sdu, len, rt->now_ms);
            if (rt->l2cap.fault) {
                enter_fault(rt, SUF_BT_ERR_L2CAP, rt->now_ms);
                return;
            }
        } else if (cid == SUF_BT_CID_SDP_LOCAL) {
            if (suf_classic_channel(&rt->l2cap, SUF_CLASSIC_SDP_PSM, &local, &peer, &mtu) &&
                local == cid) {
                (void)suf_sdp_classic_handle(
                    rt->effective_profile, sdu, len, mtu, suf_acl_tx_enqueue, &rt->acl_tx, peer);
            }
        } else if (cid == SUF_BT_CID_HID_CTRL_LOCAL) {
            if (suf_classic_channel(&rt->l2cap, SUF_CLASSIC_HID_CONTROL_PSM, &local, &peer, &mtu) &&
                local == cid) {
                (void)suf_hid_classic_on_control(
                    &rt->hid_classic, sdu, len, peer, mtu, suf_acl_tx_enqueue, &rt->acl_tx,
                    &rt->last_input, rt->now_ms);
                if (rt->hid_classic.unplug_requested) {
                    rt->hid_classic.unplug_requested = false;
                    int idx = suf_bt_slot_find_by_addr(rt->slots, 0u, rt->hci.peer_addr);
                    if (idx >= 0) {
                        suf_bt_slot_clear(rt->slots, (uint8_t)idx);
                        rt->slots_dirty = true;
                    }
                    (void)suf_hci_dispatch_disconnect(&rt->hci, SUF_BT_HCI_ERR_REMOTE_TERM);
                }
            }
        } else if (cid == SUF_BT_CID_HID_INTR_LOCAL) {
            if (suf_classic_channel(&rt->l2cap, SUF_CLASSIC_HID_INTERRUPT_PSM, &local, &peer, &mtu) &&
                local == cid) {
                (void)suf_hid_classic_on_interrupt(
                    &rt->hid_classic, sdu, len, &rt->last_input, rt->now_ms);
            }
        }
        update_connected_state(rt);
    } else if (rt->hci.link_type == SUF_HCI_LINK_BLE) {
        if (cid == SUF_BLE_CID_ATT || cid == SUF_BLE_CID_SIGNAL || cid == SUF_BLE_CID_SMP) {
            (void)suf_ble_hogp_rx_l2cap(&rt->ble, cid, sdu, len, rt->now_ms);
            update_connected_state(rt);
        }
    }
}

static void on_h4_packet(void *ctx, uint8_t type, const uint8_t *pkt, size_t len) {
    suf_bt_runtime_t *rt = (suf_bt_runtime_t *)ctx;
    if (rt->state == SUF_BT_STATE_FAULT) {
        return;
    }
    if (type == SUF_H4_EVENT) {
        /* Intercept LE LTK Request for pending SMP STK and addr_type=1 BLE bonds. */
        if (len == 15u && pkt[0] == 0x3Eu && pkt[1] == 13u && pkt[2] == 0x05u) {
            uint16_t handle = suf_read_le16(pkt + 3);
            if (handle <= 0x0EFFu && rt->hci.link_type == SUF_HCI_LINK_BLE &&
                rt->hci.link_handle == handle) {
                static const uint8_t k_zero_rand[8] = { 0 };
                const uint8_t *rand_num = pkt + 5u;
                uint16_t ediv = suf_read_le16(pkt + 13u);
                bool zero_id = (ediv == 0u && suf_memcmp(rand_num, k_zero_rand, 8u) == 0);
                if (rt->stk_valid && zero_id) {
                    bool ok = suf_hci_dispatch_reply_ltk(&rt->hci, true, rt->pending_stk);
                    suf_ble_secure_zero(rt->pending_stk, sizeof(rt->pending_stk));
                    rt->stk_valid = false;
                    if (!ok) {
                        enter_fault(rt, SUF_BT_ERR_HCI_FAULT, rt->now_ms);
                    }
                    return;
                }
                uint8_t ltk[16];
                bool found = suf_ble_hogp_lookup_ltk(
                    rt->slots, rt->hci.peer_addr, ediv, rand_num, ltk);
                bool ok = suf_hci_dispatch_reply_ltk(&rt->hci, found, found ? ltk : NULL);
                suf_ble_secure_zero(ltk, sizeof(ltk));
                if (!ok) {
                    enter_fault(rt, SUF_BT_ERR_HCI_FAULT, rt->now_ms);
                }
                return;
            }
        }
        (void)suf_hci_dispatch_event(&rt->hci, pkt, len, rt->now_ms);
        if (rt->hci.fault) {
            enter_fault(rt, SUF_BT_ERR_HCI_FAULT, rt->now_ms);
        }
    } else if (type == SUF_H4_ACL) {
        suf_hci_acl_result_t res = suf_hci_acl_receive(&rt->acl_rx, pkt, len, on_l2cap_sdu, rt);
        if (res == SUF_HCI_ACL_MALFORMED) {
            rt->acl_rx_drop_count++;
        }
    }
}

void suf_bt_runtime_init(
    suf_bt_runtime_t *rt,
    const suf_bt_transport_ops_t *ops,
    suf_bt_mode_t mode,
    suf_profile_id_t active_profile,
    suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT],
    uint8_t *active_slot_ptr,
    suf_profile_runtime_t *profile_rt,
    suf_haptics_ctx_t *haptics) {
    if (rt == NULL) {
        return;
    }
    suf_memset(rt, 0u, sizeof(*rt));
    rt->ops = ops;
    rt->slots = slots;
    rt->active_slot_ptr = active_slot_ptr;
    rt->profile_rt = profile_rt;
    rt->haptics = haptics;
    rt->state = SUF_BT_STATE_DISABLED;
    rt->mode = (mode == SUF_BT_MODE_BLE) ? SUF_BT_MODE_BLE : SUF_BT_MODE_CLASSIC;
    rt->active_profile = active_profile;
    rt->effective_profile = resolve_effective_profile(rt->mode, active_profile);
    rt->pending_switch_slot = SUF_BT_NO_SLOT;
    (void)sync_active_slot(rt);

    suf_h4_reset(&rt->h4);
    suf_hci_acl_link(&rt->acl_rx, false, 0u);
    suf_acl_tx_disconnect(&rt->acl_tx);
    suf_hci_dispatch_init(
        &rt->hci,
        (ops != NULL) ? ops->uart_tx : NULL,
        (ops != NULL) ? ops->ctx : NULL,
        slots,
        (active_slot_ptr != NULL) ? active_slot_ptr : &rt->active_slot,
        &k_hci_cb,
        rt);
    suf_classic_link_init(&rt->l2cap, suf_acl_tx_enqueue, &rt->acl_tx);
    suf_hid_classic_init(&rt->hid_classic, rt->effective_profile, profile_rt, haptics);
    suf_ble_hogp_init(
        &rt->ble, rt->effective_profile, suf_acl_tx_enqueue, &rt->acl_tx,
        haptics, slots, rt->active_slot);
    if (ops != NULL) {
        suf_ble_hogp_set_entropy(&rt->ble, ops->get_entropy, ops->ctx);
    }
    suf_ble_hogp_set_stk_callback(&rt->ble, on_ble_stk_ready, rt);
}

bool suf_bt_runtime_start(suf_bt_runtime_t *rt, uint32_t now_ms) {
    if (rt == NULL) {
        return false;
    }
    rt->now_ms = now_ms;
    const uint8_t *blob = NULL;
    size_t blob_size = 0u;
    if (rt->ops == NULL || rt->ops->get_hcd == NULL ||
        !rt->ops->get_hcd(rt->ops->ctx, &blob, &blob_size) ||
        blob == NULL || blob_size == 0u) {
        rt->state = SUF_BT_STATE_NO_HCD;
        rt->last_error = SUF_BT_ERR_NONE;
        return false;
    }
    if (rt->ops->uart_init == NULL || rt->ops->uart_rx == NULL || rt->ops->uart_tx == NULL) {
        enter_fault(rt, SUF_BT_ERR_UART_INIT, now_ms);
        return false;
    }
    /* Validate HCD before resetting or powering the radio. */
    if (!suf_hci_boot_begin(&rt->boot, rt->ops->uart_tx, rt->ops->ctx, blob, blob_size, now_ms)) {
        enter_fault(rt, SUF_BT_ERR_HCD, now_ms);
        return false;
    }
    if (rt->ops->reset_radio != NULL && !rt->ops->reset_radio(rt->ops->ctx)) {
        enter_fault(rt, SUF_BT_ERR_RESET, now_ms);
        return false;
    }
    if (!rt->ops->uart_init(rt->ops->ctx, SUF_BT_UART_INIT_BAUD)) {
        enter_fault(rt, SUF_BT_ERR_UART_INIT, now_ms);
        return false;
    }
    rt->state = SUF_BT_STATE_BOOTING;
    return true;
}

void suf_bt_runtime_stop(suf_bt_runtime_t *rt, uint32_t now_ms) {
    if (rt == NULL) {
        return;
    }
    rt->now_ms = now_ms;
    bool was_active = (rt->state != SUF_BT_STATE_DISABLED && rt->state != SUF_BT_STATE_NO_HCD);
    teardown_link(rt, now_ms);
    suf_hci_dispatch_reset_session(&rt->hci);
    suf_h4_reset(&rt->h4);
    rt->sleep_pending = false;
    rt->pending_switch_slot = SUF_BT_NO_SLOT;
    rt->state = SUF_BT_STATE_DISABLED;
    if (was_active && rt->ops != NULL && rt->ops->power_off_radio != NULL) {
        rt->ops->power_off_radio(rt->ops->ctx);
    }
}

void suf_bt_runtime_tick(suf_bt_runtime_t *rt, uint32_t now_ms) {
    if (rt == NULL) {
        return;
    }
    rt->now_ms = now_ms;
    if (rt->state == SUF_BT_STATE_DISABLED || rt->state == SUF_BT_STATE_NO_HCD ||
        rt->state == SUF_BT_STATE_FAULT || rt->state == SUF_BT_STATE_SUSPENDED) {
        return;
    }

    uint8_t rx_buf[SUF_BT_RX_BUDGET_BYTES];
    size_t got = 0u;
    if (rt->ops->uart_rx(rt->ops->ctx, rx_buf, sizeof(rx_buf), &got) != 0 ||
        got > sizeof(rx_buf)) {
        enter_fault(rt, SUF_BT_ERR_UART_RX, now_ms);
        return;
    }

    if (rt->state == SUF_BT_STATE_BOOTING) {
        if (got > 0u) {
            suf_hci_boot_receive(&rt->boot, rx_buf, got, now_ms);
        }
        suf_hci_boot_tick(&rt->boot, now_ms);
        if (rt->boot.state == SUF_HCI_BOOT_FAILED) {
            enter_fault(rt, (uint8_t)SUF_BT_ERR_BOOT, now_ms);
            return;
        }
        if (rt->boot.state == SUF_HCI_BOOT_READY) {
            /* Preserve any trailing partial H4 frame from the final boot batch. */
            rt->h4 = rt->boot.rx;
            configure_hci_identity(rt);
            rt->state = SUF_BT_STATE_CONFIGURING;
            if (!suf_hci_dispatch_start_config(&rt->hci, now_ms)) {
                enter_fault(rt, SUF_BT_ERR_CONFIG, now_ms);
            }
        }
        return;
    }

    if (got > 0u && !suf_h4_feed(&rt->h4, rx_buf, got, on_h4_packet, rt)) {
        enter_fault(rt, SUF_BT_ERR_H4_FRAME, now_ms);
        return;
    }
    if (rt->state == SUF_BT_STATE_FAULT) {
        return;
    }

    if (!suf_hci_dispatch_tick(&rt->hci, now_ms) || rt->hci.fault) {
        enter_fault(rt, SUF_BT_ERR_HCI_FAULT, now_ms);
        return;
    }

    if (rt->state == SUF_BT_STATE_CONFIGURING && rt->hci.cfg_state == SUF_HCI_CFG_READY) {
        suf_ble_hogp_set_local_addr(&rt->ble, 0u, rt->hci.bd_addr);
        if (rt->profile_rt != NULL) {
            suf_memcpy(rt->profile_rt->mac, rt->hci.bd_addr, 6u);
        }
        rt->state = SUF_BT_STATE_READY;
    }

    if (rt->hci.link_type == SUF_HCI_LINK_CLASSIC) {
        if (!suf_classic_tick(&rt->l2cap, now_ms)) {
            enter_fault(rt, SUF_BT_ERR_L2CAP, now_ms);
            return;
        }
        update_connected_state(rt);
        uint16_t intr_cid = 0u;
        uint16_t intr_mtu = 0u;
        if (suf_classic_channel(&rt->l2cap, SUF_CLASSIC_HID_INTERRUPT_PSM,
                                NULL, &intr_cid, &intr_mtu)) {
            (void)suf_hid_classic_pump(
                &rt->hid_classic, intr_cid, intr_mtu, suf_acl_tx_enqueue, &rt->acl_tx);
        }
    } else if (rt->hci.link_type == SUF_HCI_LINK_BLE) {
        update_connected_state(rt);
    }

    pump_acl_tx(rt, SUF_BT_TX_FRAGS_PER_TICK, now_ms);
}

bool suf_bt_runtime_send_input(
    suf_bt_runtime_t *rt,
    const suf_input_state_t *input,
    uint32_t now_ms) {
    if (rt == NULL || input == NULL) {
        return false;
    }
    rt->now_ms = now_ms;
    rt->last_input = *input;
    if (rt->state != SUF_BT_STATE_CONNECTED) {
        return false;
    }
    bool ok = false;
    if (rt->hci.link_type == SUF_HCI_LINK_CLASSIC) {
        uint16_t intr_cid = 0u;
        uint16_t intr_mtu = 0u;
        if (!suf_classic_channel(&rt->l2cap, SUF_CLASSIC_HID_INTERRUPT_PSM,
                                 NULL, &intr_cid, &intr_mtu)) {
            return false;
        }
        ok = suf_hid_classic_send_input(
            &rt->hid_classic, input, intr_cid, intr_mtu, suf_acl_tx_enqueue, &rt->acl_tx);
    } else if (rt->hci.link_type == SUF_HCI_LINK_BLE) {
        ok = suf_ble_hogp_send_input(&rt->ble, input, now_ms);
    }
    pump_acl_tx(rt, SUF_BT_TX_FRAGS_PER_TICK, now_ms);
    return ok && rt->state != SUF_BT_STATE_FAULT;
}

bool suf_bt_runtime_send_battery(suf_bt_runtime_t *rt, uint8_t pct) {
    if (rt == NULL) {
        return false;
    }
    if (pct > 100u) {
        pct = 100u;
    }
    if (rt->profile_rt != NULL) {
        rt->profile_rt->battery_pct = pct;
    }
    if (rt->mode == SUF_BT_MODE_BLE) {
        bool ok = suf_ble_hogp_send_battery(&rt->ble, pct);
        if (ok) {
            pump_acl_tx(rt, SUF_BT_TX_FRAGS_PER_TICK, rt->now_ms);
        }
        return ok && rt->state != SUF_BT_STATE_FAULT;
    }
    return true;
}

bool suf_bt_runtime_switch_slot(
    suf_bt_runtime_t *rt,
    uint8_t target_slot,
    uint32_t now_ms) {
    if (rt == NULL || rt->slots == NULL) {
        return false;
    }
    rt->now_ms = now_ms;
    uint8_t cur = sync_active_slot(rt);
    suf_bt_host_slot_t selected;
    if (!suf_bt_slot_switch(rt->slots, &cur, target_slot, &selected)) {
        return false;
    }
    set_active_slot(rt, cur);

    if (rt->state == SUF_BT_STATE_FAULT || rt->state == SUF_BT_STATE_NO_HCD ||
        rt->state == SUF_BT_STATE_DISABLED || rt->state == SUF_BT_STATE_SUSPENDED) {
        return true;
    }
    if (rt->hci.link_type != SUF_HCI_LINK_NONE) {
        if (rt->hci.peer_addr_type != selected.addr_type ||
            suf_memcmp(rt->hci.peer_addr, selected.bd_addr, 6u) != 0) {
            rt->pending_switch_slot = target_slot;
            (void)suf_hci_dispatch_disconnect(&rt->hci, SUF_BT_HCI_ERR_REMOTE_TERM);
            (void)suf_hci_dispatch_tick(&rt->hci, now_ms);
        }
    } else if (rt->state == SUF_BT_STATE_READY) {
        initiate_slot_action(rt, target_slot);
        (void)suf_hci_dispatch_tick(&rt->hci, now_ms);
    }
    return true;
}

bool suf_bt_runtime_clear_slot(suf_bt_runtime_t *rt, uint8_t slot_idx) {
    if (rt == NULL || rt->slots == NULL || slot_idx >= SUF_BT_SLOT_COUNT) {
        return false;
    }
    suf_bt_slot_clear(rt->slots, slot_idx);
    rt->slots_dirty = true;
    return true;
}

void suf_bt_runtime_clear_all_slots(suf_bt_runtime_t *rt) {
    if (rt == NULL || rt->slots == NULL) {
        return;
    }
    suf_bt_slot_clear_all(rt->slots);
    rt->slots_dirty = true;
}

uint8_t suf_bt_runtime_slot_valid_mask(const suf_bt_runtime_t *rt) {
    if (rt == NULL || rt->slots == NULL) {
        return 0u;
    }
    uint8_t mask = 0u;
    for (uint8_t i = 0u; i < SUF_BT_SLOT_COUNT; i++) {
        if (rt->slots[i].valid) {
            mask |= (uint8_t)(1u << i);
        }
    }
    return mask;
}

bool suf_bt_runtime_reconnect(suf_bt_runtime_t *rt, uint32_t now_ms) {
    if (rt == NULL || rt->slots == NULL || rt->state != SUF_BT_STATE_READY) {
        return false;
    }
    rt->now_ms = now_ms;
    uint8_t slot = sync_active_slot(rt);
    if (!rt->slots[slot].valid) {
        return false;
    }
    initiate_slot_action(rt, slot);
    return suf_hci_dispatch_tick(&rt->hci, now_ms);
}

void suf_bt_runtime_disconnect(suf_bt_runtime_t *rt, uint32_t now_ms) {
    if (rt == NULL) {
        return;
    }
    rt->now_ms = now_ms;
    if (rt->hci.link_type != SUF_HCI_LINK_NONE) {
        (void)suf_hci_dispatch_disconnect(&rt->hci, SUF_BT_HCI_ERR_REMOTE_TERM);
        (void)suf_hci_dispatch_tick(&rt->hci, now_ms);
    }
}

void suf_bt_runtime_prepare_sleep(suf_bt_runtime_t *rt, uint32_t now_ms) {
    if (rt == NULL || rt->state == SUF_BT_STATE_DISABLED ||
        rt->state == SUF_BT_STATE_NO_HCD || rt->state == SUF_BT_STATE_FAULT ||
        rt->state == SUF_BT_STATE_SUSPENDED) {
        return;
    }
    rt->now_ms = now_ms;
    if (rt->hci.link_type != SUF_HCI_LINK_NONE) {
        (void)suf_hci_dispatch_disconnect(&rt->hci, SUF_BT_HCI_ERR_REMOTE_TERM);
    }
    if (rt->hci.cfg_state == SUF_HCI_CFG_READY) {
        if (rt->mode == SUF_BT_MODE_BLE) {
            (void)suf_hci_dispatch_set_adv_enable(&rt->hci, false);
        } else {
            (void)suf_hci_dispatch_set_scan_enable(&rt->hci, 0x00u);
        }
    }
    if (rt->hci.cfg_state == SUF_HCI_CFG_READY || rt->hci.link_type != SUF_HCI_LINK_NONE) {
        (void)suf_hci_dispatch_tick(&rt->hci, now_ms);
    }
    teardown_link(rt, now_ms);
    rt->pending_switch_slot = SUF_BT_NO_SLOT;
    rt->sleep_pending = false;
    rt->state = SUF_BT_STATE_SUSPENDED;
}

void suf_bt_runtime_resume(suf_bt_runtime_t *rt, uint32_t now_ms) {
    if (rt == NULL || rt->state != SUF_BT_STATE_SUSPENDED) {
        return;
    }
    rt->now_ms = now_ms;
    if (rt->hci.fault) {
        enter_fault(rt, SUF_BT_ERR_HCI_FAULT, now_ms);
        return;
    }
    if (rt->hci.cfg_state == SUF_HCI_CFG_READY) {
        rt->state = SUF_BT_STATE_READY;
        if (rt->mode == SUF_BT_MODE_BLE) {
            (void)suf_hci_dispatch_set_adv_enable(&rt->hci, true);
        } else {
            (void)suf_hci_dispatch_set_scan_enable(&rt->hci, 0x03u);
        }
        (void)suf_hci_dispatch_tick(&rt->hci, now_ms);
    } else if (rt->boot.state == SUF_HCI_BOOT_READY) {
        rt->state = SUF_BT_STATE_CONFIGURING;
        (void)suf_hci_dispatch_start_config(&rt->hci, now_ms);
    } else {
        enter_fault(rt, SUF_BT_ERR_CONFIG, now_ms);
    }
}
