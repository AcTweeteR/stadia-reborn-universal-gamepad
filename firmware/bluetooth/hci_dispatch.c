/* SPDX-License-Identifier: MIT */
#include "hci_dispatch.h"

_Static_assert(sizeof(suf_hci_dispatch_t) <= 1024u, "suf_hci_dispatch_t exceeds 1 KiB");

static void clear_link(suf_hci_dispatch_t *d) {
    d->link_type = SUF_HCI_LINK_NONE;
    d->link_handle = 0u;
    d->peer_addr_type = 0u;
    suf_memset(d->peer_addr, 0u, sizeof(d->peer_addr));
    d->authenticated = false;
    d->encrypted = false;
}

static void latch_fault(suf_hci_dispatch_t *d, uint8_t reason) {
    d->fault = true;
    d->fault_reason = reason;
    if (d->cfg_state == SUF_HCI_CFG_RUNNING) {
        d->cfg_state = SUF_HCI_CFG_FAILED;
    }
}

static uint8_t cfg_step_count(bool ble_mode) {
    return ble_mode ? 15u : 12u;
}

static uint16_t cfg_step_opcode(bool ble_mode, uint8_t step) {
    switch (step) {
    case 0u:  return SUF_HCI_OP_READ_BD_ADDR;
    case 1u:  return SUF_HCI_OP_READ_BUFFER_SIZE;
    case 2u:  return SUF_HCI_OP_READ_LOCAL_FEATURES;
    case 3u:  return SUF_HCI_OP_SET_EVENT_MASK;
    case 4u:  return SUF_HCI_OP_WRITE_SSP_MODE;
    case 5u:  return SUF_HCI_OP_WRITE_DEF_LINK_POL;
    case 6u:  return SUF_HCI_OP_WRITE_CLASS_OF_DEV;
    case 7u:  return SUF_HCI_OP_WRITE_LOCAL_NAME;
    case 8u:  return SUF_HCI_OP_WRITE_LE_HOST_SUPP;
    case 9u:  return SUF_HCI_OP_LE_SET_EVENT_MASK;
    case 10u: return SUF_HCI_OP_LE_READ_BUFFER_SIZE;
    case 11u: return ble_mode ? SUF_HCI_OP_LE_SET_ADV_PARAMS : SUF_HCI_OP_WRITE_SCAN_ENABLE;
    case 12u: return ble_mode ? SUF_HCI_OP_LE_SET_ADV_DATA : 0u;
    case 13u: return ble_mode ? SUF_HCI_OP_LE_SET_SCAN_RSP : 0u;
    case 14u: return ble_mode ? SUF_HCI_OP_LE_SET_ADV_ENABLE : 0u;
    default:  return 0u;
    }
}

static bool send_cmd_now(
    suf_hci_dispatch_t *d,
    uint16_t opcode,
    const uint8_t *params,
    uint8_t param_len,
    uint32_t now_ms) {
    if (d->tx == NULL || suf_bt_send_hci_cmd(d->tx, d->tx_ctx, opcode, params, param_len) != 0) {
        latch_fault(d, SUF_HCI_FAULT_TX);
        return false;
    }
    d->awaiting = true;
    d->pending_opcode = opcode;
    d->cmd_sent_ms = now_ms;
    d->cmd_credits--;
    return true;
}

static bool send_cfg_step(suf_hci_dispatch_t *d, uint32_t now_ms) {
    static const uint8_t k_event_mask[8] = {
        0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0x3Fu
    };
    static const uint8_t k_le_event_mask[8] = {
        0xFFu, 0x03u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u
    };
    static const uint8_t k_cod_gamepad[3] = { 0x08u, 0x25u, 0x00u };
    static const uint8_t k_le_host[2] = { 0x01u, 0x00u };
    static const uint8_t k_one = 0x01u;
    static const uint8_t k_scan_both = 0x03u;

    uint16_t op = cfg_step_opcode(d->ble_mode, d->cfg_step);
    switch (d->cfg_step) {
    case 0u:
    case 1u:
    case 2u:
    case 10u:
        return send_cmd_now(d, op, NULL, 0u, now_ms);
    case 3u:
        return send_cmd_now(d, op, k_event_mask, sizeof(k_event_mask), now_ms);
    case 4u:
        return send_cmd_now(d, op, &k_one, 1u, now_ms);
    case 5u: {
        uint8_t pol[2];
        suf_write_le16(pol, SUF_SWITCH2_LINK_POLICY);
        return send_cmd_now(d, op, pol, sizeof(pol), now_ms);
    }
    case 6u:
        return send_cmd_now(d, op, k_cod_gamepad, sizeof(k_cod_gamepad), now_ms);
    case 7u: {
        /* 248 B padded local name sent directly to keep cmd_queue compact. */
        uint8_t name_buf[248];
        suf_memset(name_buf, 0u, sizeof(name_buf));
        size_t n = 0u;
        while (n < (SUF_HCI_LOCAL_NAME_MAX - 1u) && d->local_name[n] != '\0') {
            name_buf[n] = (uint8_t)d->local_name[n];
            n++;
        }
        return send_cmd_now(d, op, name_buf, (uint8_t)sizeof(name_buf), now_ms);
    }
    case 8u:
        return send_cmd_now(d, op, k_le_host, sizeof(k_le_host), now_ms);
    case 9u:
        return send_cmd_now(d, op, k_le_event_mask, sizeof(k_le_event_mask), now_ms);
    case 11u:
        if (!d->ble_mode) {
            return send_cmd_now(d, op, &k_scan_both, 1u, now_ms);
        }
        {
            uint8_t p[15];
            suf_memset(p, 0u, sizeof(p));
            suf_write_le16(p, 0x0020u);      /* 20 ms min interval */
            suf_write_le16(p + 2, 0x0040u);  /* 40 ms max interval */
            p[4] = 0x00u;                    /* ADV_IND connectable undirected */
            p[13] = 0x07u;                   /* All advertising channels */
            return send_cmd_now(d, op, p, sizeof(p), now_ms);
        }
    case 12u: {
        uint8_t p[32];
        suf_memset(p, 0u, sizeof(p));
        p[0] = d->adv_len;
        if (d->adv_len > 0u) {
            suf_memcpy(p + 1, d->adv_data, d->adv_len);
        }
        return send_cmd_now(d, op, p, sizeof(p), now_ms);
    }
    case 13u: {
        uint8_t p[32];
        suf_memset(p, 0u, sizeof(p));
        p[0] = d->scan_rsp_len;
        if (d->scan_rsp_len > 0u) {
            suf_memcpy(p + 1, d->scan_rsp, d->scan_rsp_len);
        }
        return send_cmd_now(d, op, p, sizeof(p), now_ms);
    }
    case 14u:
        return send_cmd_now(d, op, &k_one, 1u, now_ms);
    default:
        latch_fault(d, SUF_HCI_FAULT_CONFIG);
        return false;
    }
}

void suf_hci_dispatch_reset_session(suf_hci_dispatch_t *d) {
    if (d == NULL) {
        return;
    }
    d->cfg_state = SUF_HCI_CFG_IDLE;
    d->cfg_step = 0u;
    suf_memset(d->bd_addr, 0u, sizeof(d->bd_addr));
    suf_memset(d->local_features, 0u, sizeof(d->local_features));
    d->classic_acl_mtu = 0u;
    d->classic_acl_credits = 0u;
    d->le_acl_mtu = 0u;
    d->le_acl_credits = 0u;
    clear_link(d);
    d->cmd_credits = 1u;
    d->awaiting = false;
    d->pending_opcode = 0u;
    d->cmd_sent_ms = 0u;
    if (d->cmd_timeout_ms == 0u) {
        d->cmd_timeout_ms = SUF_HCI_DEFAULT_TIMEOUT;
    }
    d->controller_error_code = 0u;
    d->last_hci_status = 0u;
    d->q_head = 0u;
    d->q_count = 0u;
    d->fault = false;
    d->fault_reason = SUF_HCI_FAULT_NONE;
    d->unknown_event_count = 0u;
    suf_memset(d->cmd_queue, 0u, sizeof(d->cmd_queue));
}

void suf_hci_dispatch_init(
    suf_hci_dispatch_t *d,
    suf_bt_uart_tx_fn tx,
    void *tx_ctx,
    suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT],
    uint8_t *active_slot,
    const suf_hci_dispatch_cb_t *cb,
    void *cb_ctx) {
    if (d == NULL) {
        return;
    }
    suf_memset(d, 0u, sizeof(*d));
    d->tx = tx;
    d->tx_ctx = tx_ctx;
    d->slots = slots;
    d->active_slot = active_slot;
    d->cb = cb;
    d->cb_ctx = cb_ctx;
    d->cmd_timeout_ms = SUF_HCI_DEFAULT_TIMEOUT;
    suf_hci_dispatch_reset_session(d);
}

void suf_hci_dispatch_configure_identity(
    suf_hci_dispatch_t *d,
    bool ble_mode,
    const char *local_name,
    const uint8_t *adv_data,
    uint8_t adv_len,
    const uint8_t *scan_rsp,
    uint8_t scan_rsp_len) {
    if (d == NULL) {
        return;
    }
    d->ble_mode = ble_mode;
    suf_memset(d->local_name, 0u, sizeof(d->local_name));
    if (local_name != NULL) {
        for (size_t i = 0u; i < (SUF_HCI_LOCAL_NAME_MAX - 1u) && local_name[i] != '\0'; i++) {
            d->local_name[i] = local_name[i];
        }
    }
    suf_memset(d->adv_data, 0u, sizeof(d->adv_data));
    if (adv_data != NULL && adv_len > 0u) {
        uint8_t n = (adv_len > SUF_HCI_ADV_MAX_LEN) ? SUF_HCI_ADV_MAX_LEN : adv_len;
        suf_memcpy(d->adv_data, adv_data, n);
        d->adv_len = n;
    } else {
        d->adv_len = 0u;
    }
    suf_memset(d->scan_rsp, 0u, sizeof(d->scan_rsp));
    if (scan_rsp != NULL && scan_rsp_len > 0u) {
        uint8_t n = (scan_rsp_len > SUF_HCI_ADV_MAX_LEN) ? SUF_HCI_ADV_MAX_LEN : scan_rsp_len;
        suf_memcpy(d->scan_rsp, scan_rsp, n);
        d->scan_rsp_len = n;
    } else {
        d->scan_rsp_len = 0u;
    }
}

bool suf_hci_dispatch_start_config(suf_hci_dispatch_t *d, uint32_t now_ms) {
    if (d == NULL || d->tx == NULL || d->fault ||
        d->cfg_state == SUF_HCI_CFG_RUNNING || d->awaiting) {
        return false;
    }
    d->cfg_step = 0u;
    d->cfg_state = SUF_HCI_CFG_RUNNING;
    return suf_hci_dispatch_tick(d, now_ms);
}

bool suf_hci_dispatch_enqueue(
    suf_hci_dispatch_t *d,
    uint16_t opcode,
    const uint8_t *params,
    uint8_t len) {
    if (d == NULL || d->fault || opcode == 0u || len > SUF_HCI_CMD_MAX_PARAM ||
        (len > 0u && params == NULL) || d->q_count >= SUF_HCI_CMD_QUEUE_DEPTH) {
        return false;
    }
    uint8_t tail = (uint8_t)((d->q_head + d->q_count) % SUF_HCI_CMD_QUEUE_DEPTH);
    suf_hci_cmd_entry_t *e = &d->cmd_queue[tail];
    e->opcode = opcode;
    e->param_len = len;
    if (len > 0u) {
        suf_memcpy(e->params, params, len);
    }
    d->q_count++;
    return true;
}

bool suf_hci_dispatch_tick(suf_hci_dispatch_t *d, uint32_t now_ms) {
    if (d == NULL || d->fault) {
        return false;
    }
    if (d->awaiting) {
        if ((now_ms - d->cmd_sent_ms) >= d->cmd_timeout_ms) {
            latch_fault(d, SUF_HCI_FAULT_TIMEOUT);
            return false;
        }
        return true;
    }
    if (d->cmd_credits == 0u) {
        return true;
    }
    if (d->q_count > 0u) {
        suf_hci_cmd_entry_t *e = &d->cmd_queue[d->q_head];
        uint16_t op = e->opcode;
        uint8_t plen = e->param_len;
        bool ok = send_cmd_now(d, op, plen > 0u ? e->params : NULL, plen, now_ms);
        if (!ok) {
            return false;
        }
        d->q_head = (uint8_t)((d->q_head + 1u) % SUF_HCI_CMD_QUEUE_DEPTH);
        d->q_count--;
        return true;
    }
    if (d->cfg_state == SUF_HCI_CFG_RUNNING) {
        return send_cfg_step(d, now_ms);
    }
    return true;
}

static bool enqueue_or_fault(
    suf_hci_dispatch_t *d,
    uint16_t opcode,
    const uint8_t *params,
    uint8_t len) {
    if (!suf_hci_dispatch_enqueue(d, opcode, params, len)) {
        latch_fault(d, SUF_HCI_FAULT_QUEUE_FULL);
        return false;
    }
    return true;
}

static bool handle_cmd_complete(suf_hci_dispatch_t *d, const uint8_t *p, uint8_t plen) {
    if (plen < 3u) {
        return false;
    }
    uint8_t credits = p[0];
    uint16_t opcode = suf_read_le16(p + 1);
    if (opcode == 0u) {
        d->cmd_credits = credits;
        return true;
    }
    if (!d->awaiting || opcode != d->pending_opcode || plen < 4u) {
        return false;
    }
    uint8_t status = p[3];
    if (status == 0u) {
        if (opcode == SUF_HCI_OP_READ_BD_ADDR) {
            if (plen != 10u) return false;
            suf_memcpy(d->bd_addr, p + 4, 6u);
        } else if (opcode == SUF_HCI_OP_READ_BUFFER_SIZE) {
            if (plen != 11u) return false;
            d->classic_acl_mtu = suf_read_le16(p + 4);
            d->classic_acl_credits = suf_read_le16(p + 7);
        } else if (opcode == SUF_HCI_OP_READ_LOCAL_FEATURES) {
            if (plen != 12u) return false;
            suf_memcpy(d->local_features, p + 4, 8u);
        } else if (opcode == SUF_HCI_OP_LE_READ_BUFFER_SIZE) {
            if (plen != 7u) return false;
            d->le_acl_mtu = suf_read_le16(p + 4);
            d->le_acl_credits = p[6];
        }
    }
    d->cmd_credits = credits;
    d->last_hci_status = status;
    d->awaiting = false;
    d->pending_opcode = 0u;

    if (d->cfg_state == SUF_HCI_CFG_RUNNING && opcode == cfg_step_opcode(d->ble_mode, d->cfg_step)) {
        if (status != 0u) {
            latch_fault(d, SUF_HCI_FAULT_CONFIG);
        } else {
            d->cfg_step++;
            if (d->cfg_step >= cfg_step_count(d->ble_mode)) {
                d->cfg_state = SUF_HCI_CFG_READY;
            }
        }
    }
    return true;
}

static bool handle_le_meta(suf_hci_dispatch_t *d, const uint8_t *p, uint8_t plen) {
    if (plen < 1u) {
        return false;
    }
    uint8_t sub = p[0];
    if (sub == 0x01u) {
        if (plen != 19u) return false;
        d->last_hci_status = p[1];
        if (p[1] != 0u) return true;
        uint16_t handle = suf_read_le16(p + 2);
        if (handle > 0x0EFFu || p[5] > 1u) return false;
        clear_link(d);
        d->link_type = SUF_HCI_LINK_BLE;
        d->link_handle = handle;
        d->peer_addr_type = p[5];
        suf_memcpy(d->peer_addr, p + 6, 6u);
        if (d->cb != NULL && d->cb->on_le_connected != NULL) {
            d->cb->on_le_connected(d->cb_ctx, handle, d->peer_addr_type, d->peer_addr);
        }
        return true;
    }
    if (sub == 0x0Au) {
        if (plen != 31u) return false;
        d->last_hci_status = p[1];
        if (p[1] != 0u) return true;
        uint16_t handle = suf_read_le16(p + 2);
        if (handle > 0x0EFFu || p[5] > 3u) return false;
        clear_link(d);
        d->link_type = SUF_HCI_LINK_BLE;
        d->link_handle = handle;
        d->peer_addr_type = (uint8_t)(p[5] & 1u);
        suf_memcpy(d->peer_addr, p + 6, 6u);
        if (d->cb != NULL && d->cb->on_le_connected != NULL) {
            d->cb->on_le_connected(d->cb_ctx, handle, d->peer_addr_type, d->peer_addr);
        }
        return true;
    }
    if (sub == 0x03u) {
        if (plen != 10u) return false;
        d->last_hci_status = p[1];
        return true;
    }
    if (sub == 0x05u) {
        if (plen != 13u) return false;
        uint16_t handle = suf_read_le16(p + 1);
        if (handle > 0x0EFFu) return false;
        if (d->link_type == SUF_HCI_LINK_BLE && d->link_handle == handle) {
            /* Standalone hci_dispatch lacks ble_crypto; reject non-zero EDIV/Rand (bt_runtime verifies). */
            static const uint8_t k_zero_rand[8] = { 0 };
            bool zero_id = (suf_read_le16(p + 11) == 0u &&
                            suf_memcmp(p + 3, k_zero_rand, 8u) == 0);
            int idx = zero_id
                ? suf_bt_slot_find_by_addr(d->slots, d->peer_addr_type, d->peer_addr)
                : -1;
            bool ok = (idx >= 0)
                ? suf_hci_dispatch_reply_ltk(d, true, d->slots[idx].link_key)
                : suf_hci_dispatch_reply_ltk(d, false, NULL);
            if (!ok) {
                latch_fault(d, SUF_HCI_FAULT_QUEUE_FULL);
                return false;
            }
        }
        return true;
    }
    d->unknown_event_count++;
    return true;
}

bool suf_hci_dispatch_event(
    suf_hci_dispatch_t *d,
    const uint8_t *event,
    size_t len,
    uint32_t now_ms) {
    (void)now_ms;
    if (d == NULL || d->fault || event == NULL || len < 2u || len != (size_t)(2u + event[1])) {
        return false;
    }
    uint8_t code = event[0];
    uint8_t plen = event[1];
    const uint8_t *p = event + 2;

    switch (code) {
    case 0x03u: { /* Connection Complete */
        if (plen != 11u) return false;
        d->last_hci_status = p[0];
        if (p[0] != 0u || p[9] != 0x01u) return true;
        uint16_t handle = suf_read_le16(p + 1);
        if (handle > 0x0EFFu) return false;
        clear_link(d);
        d->link_type = SUF_HCI_LINK_CLASSIC;
        d->link_handle = handle;
        d->peer_addr_type = 0u;
        suf_memcpy(d->peer_addr, p + 3, 6u);
        d->encrypted = (p[10] != 0u);
        if (d->cb != NULL && d->cb->on_classic_connected != NULL) {
            d->cb->on_classic_connected(d->cb_ctx, handle, d->peer_addr);
        }
        return true;
    }
    case 0x04u: { /* Connection Request */
        if (plen != 10u) return false;
        if (p[9] == 0x01u) {
            uint8_t params[7];
            suf_memcpy(params, p, 6u);
            params[6] = 0x01u; /* Role: Peripheral / Slave */
            return enqueue_or_fault(d, SUF_HCI_OP_ACCEPT_CONN_REQ, params, sizeof(params));
        }
        return true;
    }
    case 0x05u: { /* Disconnection Complete */
        if (plen != 4u) return false;
        d->last_hci_status = p[0];
        uint16_t handle = suf_read_le16(p + 1);
        if (handle > 0x0EFFu) return false;
        if (p[0] == 0u && d->link_type != SUF_HCI_LINK_NONE && d->link_handle == handle) {
            clear_link(d);
            if (d->cb != NULL && d->cb->on_disconnected != NULL) {
                d->cb->on_disconnected(d->cb_ctx, handle, p[3]);
            }
        }
        return true;
    }
    case 0x06u: { /* Authentication Complete */
        if (plen != 3u) return false;
        d->last_hci_status = p[0];
        uint16_t handle = suf_read_le16(p + 1);
        if (handle > 0x0EFFu) return false;
        if (d->link_type != SUF_HCI_LINK_NONE && d->link_handle == handle) {
            d->authenticated = (p[0] == 0u);
            if (d->cb != NULL && d->cb->on_security_change != NULL) {
                d->cb->on_security_change(d->cb_ctx, handle, d->authenticated, d->encrypted);
            }
        }
        return true;
    }
    case 0x08u: { /* Encryption Change */
        if (plen != 4u) return false;
        d->last_hci_status = p[0];
        uint16_t handle = suf_read_le16(p + 1);
        if (handle > 0x0EFFu) return false;
        if (d->link_type != SUF_HCI_LINK_NONE && d->link_handle == handle) {
            d->encrypted = (p[0] == 0u && p[3] != 0u);
            if (d->cb != NULL && d->cb->on_security_change != NULL) {
                d->cb->on_security_change(d->cb_ctx, handle, d->authenticated, d->encrypted);
            }
        }
        return true;
    }
    case 0x0Eu: /* Command Complete */
        return handle_cmd_complete(d, p, plen);
    case 0x0Fu: { /* Command Status */
        if (plen != 4u) return false;
        uint8_t status = p[0];
        uint16_t opcode = suf_read_le16(p + 2);
        d->cmd_credits = p[1];
        if (opcode == 0u) return true;
        d->last_hci_status = status;
        if (d->awaiting && opcode == d->pending_opcode) {
            d->awaiting = false;
            d->pending_opcode = 0u;
            if (status != 0u) {
                latch_fault(d, SUF_HCI_FAULT_CMD_STATUS);
            }
        }
        return true;
    }
    case 0x10u: { /* Hardware Error */
        if (plen != 1u) return false;
        d->controller_error_code = p[0];
        latch_fault(d, SUF_HCI_FAULT_HW_ERROR);
        if (d->link_type != SUF_HCI_LINK_NONE) {
            uint16_t handle = d->link_handle;
            clear_link(d);
            if (d->cb != NULL && d->cb->on_disconnected != NULL) {
                d->cb->on_disconnected(d->cb_ctx, handle, 0x1Fu);
            }
        }
        if (d->cb != NULL && d->cb->on_hw_error != NULL) {
            d->cb->on_hw_error(d->cb_ctx, p[0]);
        }
        return true;
    }
    case 0x13u: { /* Number Of Completed Packets */
        if (plen < 1u || (size_t)plen != 1u + 4u * (size_t)p[0]) {
            return false;
        }
        if (d->cb != NULL && d->cb->on_num_completed != NULL &&
            !d->cb->on_num_completed(d->cb_ctx, event, len)) {
            latch_fault(d, SUF_HCI_FAULT_NOCP);
            return false;
        }
        return true;
    }
    case 0x17u: { /* Link Key Request */
        if (plen != 6u) return false;
        int idx = suf_bt_slot_find_by_addr(d->slots, 0u, p);
        if (idx >= 0) {
            uint8_t params[22];
            suf_memcpy(params, p, 6u);
            suf_memcpy(params + 6, d->slots[idx].link_key, 16u);
            return enqueue_or_fault(d, SUF_HCI_OP_LINK_KEY_RPLY, params, sizeof(params));
        }
        return enqueue_or_fault(d, SUF_HCI_OP_LINK_KEY_NEG_RPLY, p, 6u);
    }
    case 0x18u: { /* Link Key Notification */
        if (plen != 23u) return false;
        if (d->slots != NULL) {
            uint8_t idx = (d->active_slot != NULL && *d->active_slot < SUF_BT_SLOT_COUNT)
                ? *d->active_slot : 0u;
            suf_profile_id_t prof = (d->slots[idx].valid && d->slots[idx].profile < SUF_PROFILE_COUNT)
                ? (suf_profile_id_t)d->slots[idx].profile
                : (d->ble_mode ? SUF_PROFILE_XINPUT : SUF_PROFILE_UNIVERSAL_HID);
            if (suf_bt_slot_save(d->slots, idx, 0u, p, p + 6, prof) &&
                d->cb != NULL && d->cb->on_slot_updated != NULL) {
                d->cb->on_slot_updated(d->cb_ctx, idx);
            }
        }
        return true;
    }
    case 0x31u: { /* IO Capability Request */
        if (plen != 6u) return false;
        uint8_t params[9];
        suf_memcpy(params, p, 6u);
        params[6] = 0x03u; /* NoInputNoOutput */
        params[7] = 0x00u; /* OOB data not present */
        params[8] = SUF_SWITCH2_AUTH_GEN_BOND;
        return enqueue_or_fault(d, SUF_HCI_OP_IO_CAP_RPLY, params, sizeof(params));
    }
    case 0x32u: /* IO Capability Response */
        return plen == 9u;
    case 0x33u: { /* User Confirmation Request */
        if (plen != 10u) return false;
        return enqueue_or_fault(d, SUF_HCI_OP_USER_CONFIRM_RPLY, p, 6u);
    }
    case 0x36u: { /* Simple Pairing Complete */
        if (plen != 7u) return false;
        d->last_hci_status = p[0];
        return true;
    }
    case 0x3Eu: /* LE Meta Event */
        return handle_le_meta(d, p, plen);
    default:
        d->unknown_event_count++;
        return true;
    }
}

bool suf_hci_dispatch_page_peer(suf_hci_dispatch_t *d, const uint8_t bd_addr[6]) {
    if (d == NULL || bd_addr == NULL) {
        return false;
    }
    uint8_t params[13];
    suf_memcpy(params, bd_addr, 6u);
    suf_write_le16(params + 6, 0xCC18u); /* DM1/DH1/DM3/DH3/DM5/DH5 */
    params[8] = 0x01u;                   /* Page scan repetition mode R1 */
    params[9] = 0x00u;                   /* Reserved */
    suf_write_le16(params + 10, 0x0000u);/* Clock offset */
    params[12] = 0x01u;                  /* Allow role switch */
    return suf_hci_dispatch_enqueue(d, SUF_HCI_OP_CREATE_CONN, params, sizeof(params));
}

bool suf_hci_dispatch_disconnect(suf_hci_dispatch_t *d, uint8_t reason) {
    if (d == NULL || d->link_type == SUF_HCI_LINK_NONE) {
        return false;
    }
    uint8_t params[3];
    suf_write_le16(params, d->link_handle);
    params[2] = reason;
    return suf_hci_dispatch_enqueue(d, SUF_HCI_OP_DISCONNECT, params, sizeof(params));
}

bool suf_hci_dispatch_set_adv_enable(suf_hci_dispatch_t *d, bool enable) {
    uint8_t param = enable ? 0x01u : 0x00u;
    return suf_hci_dispatch_enqueue(d, SUF_HCI_OP_LE_SET_ADV_ENABLE, &param, 1u);
}

bool suf_hci_dispatch_set_scan_enable(suf_hci_dispatch_t *d, uint8_t enable_mask) {
    return suf_hci_dispatch_enqueue(d, SUF_HCI_OP_WRITE_SCAN_ENABLE, &enable_mask, 1u);
}

bool suf_hci_dispatch_reply_ltk(suf_hci_dispatch_t *d, bool found, const uint8_t ltk[16]) {
    if (d == NULL || d->link_type != SUF_HCI_LINK_BLE || (found && ltk == NULL)) {
        return false;
    }
    if (found) {
        uint8_t params[18];
        suf_write_le16(params, d->link_handle);
        suf_memcpy(params + 2, ltk, 16u);
        return suf_hci_dispatch_enqueue(d, SUF_HCI_OP_LE_LTK_RPLY, params, sizeof(params));
    }
    uint8_t params[2];
    suf_write_le16(params, d->link_handle);
    return suf_hci_dispatch_enqueue(d, SUF_HCI_OP_LE_LTK_NEG_RPLY, params, sizeof(params));
}
