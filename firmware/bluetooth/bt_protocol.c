/* SPDX-License-Identifier: MIT */
#include "bt_protocol.h"

void suf_hcd_iter_init(suf_hcd_iter_t *it, const uint8_t *blob, size_t size) {
    if (it == NULL) {
        return;
    }
    it->data = blob;
    it->size = size;
    it->offset = 0u;
    it->stage = SUF_HCD_STAGE_INIT;
    it->cmd_count = 0u;
}

int suf_hcd_iter_next(suf_hcd_iter_t *it, suf_hcd_cmd_t *out) {
    if (it == NULL || out == NULL || it->stage == SUF_HCD_STAGE_ERROR) {
        return -1;
    }
    if (it->offset == it->size) {
        return (it->stage == SUF_HCD_STAGE_LAUNCHED) ? 0 : -1;
    }
    if (it->offset > it->size || it->cmd_count == UINT16_MAX || it->data == NULL || (it->size - it->offset) < 3u) {
        it->stage = SUF_HCD_STAGE_ERROR;
        return -1;
    }

    uint16_t opcode = suf_read_le16(it->data + it->offset);
    uint8_t plen = it->data[it->offset + 2u];
    if ((it->size - it->offset) < (size_t)(3u + plen)) {
        it->stage = SUF_HCD_STAGE_ERROR;
        return -1;
    }

    /* The stock HCD starts at Write_RAM. FC2E is a separate HCI command. */
    if (opcode == SUF_HCI_OP_WRITE_RAM && plen >= 5u &&
        (it->stage == SUF_HCD_STAGE_INIT || it->stage == SUF_HCD_STAGE_WRITING)) {
        it->stage = SUF_HCD_STAGE_WRITING;
    } else if (opcode == SUF_HCI_OP_LAUNCH_RAM && plen == 4u &&
               it->stage == SUF_HCD_STAGE_WRITING && it->size - it->offset == 7u) {
        it->stage = SUF_HCD_STAGE_LAUNCHED;
    } else {
        it->stage = SUF_HCD_STAGE_ERROR;
        return -1;
    }

    out->opcode = opcode;
    out->param_len = plen;
    out->params = it->data + it->offset + 3u;
    it->offset += (size_t)(3u + plen);
    it->cmd_count++;
    return 1;
}

int suf_bt_send_hci_cmd(
    suf_bt_uart_tx_fn tx, void *tx_ctx,
    uint16_t opcode, const uint8_t *params, uint8_t param_len) {
    if (tx == NULL || (param_len > 0u && params == NULL)) {
        return -1;
    }
    uint8_t pkt[4u + 255u];
    pkt[0] = 0x01u; /* HCI Command indicator */
    suf_write_le16(pkt + 1, opcode);
    pkt[3] = param_len;
    if (param_len > 0u) {
        suf_memcpy(pkt + 4, params, param_len);
    }
    return tx(tx_ctx, pkt, (size_t)(4u + param_len));
}

size_t suf_bt_build_switch2_link_policy(uint8_t *out, size_t max_len) {
    if (out == NULL || max_len < 6u) {
        return 0u;
    }
    out[0] = 0x01u;
    suf_write_le16(out + 1, SUF_HCI_OP_WRITE_DEF_LINK_POL);
    out[3] = 0x02u;
    suf_write_le16(out + 4, SUF_SWITCH2_LINK_POLICY);
    return 6u;
}

/* Incomplete offline Classic BT HID SDP record header for Switch Pro (057E:2009). */
static const uint8_t k_sdp_switch_pro[] = {
    0x35u, 0x43u,
    0x09u, 0x00u, 0x00u, 0x0Au, 0x00u, 0x01u, 0x00u, 0x00u, /* Record handle */
    0x09u, 0x00u, 0x01u, 0x35u, 0x03u, 0x19u, 0x11u, 0x24u, /* ServiceClassID: HID */
    0x09u, 0x00u, 0x04u, 0x35u, 0x0Du,                      /* ProtocolDescriptor: L2CAP 0x0011 + HIDP */
        0x35u, 0x06u, 0x19u, 0x01u, 0x00u, 0x09u, 0x00u, 0x11u,
        0x35u, 0x03u, 0x19u, 0x00u, 0x11u,
    0x09u, 0x02u, 0x01u, 0x09u, 0x05u, 0x7Eu,               /* VID 0x057E */
    0x09u, 0x02u, 0x02u, 0x09u, 0x20u, 0x09u,               /* PID 0x2009 */
    0x09u, 0x02u, 0x05u, 0x09u, 0x00u, 0x01u,               /* HID Virtual Cable */
    0x09u, 0x02u, 0x06u, 0x35u, 0x04u, 0x35u, 0x02u, 0x08u, 0x22u,
    0x09u, 0x02u, 0x0Cu, 0x09u, 0x0Cu, 0x80u                /* Supervision timeout */
};

/* Incomplete offline Classic BT HID SDP record for Universal HID Gamepad. */
static const uint8_t k_sdp_universal_hid[] = {
    0x35u, 0x34u,
    0x09u, 0x00u, 0x00u, 0x0Au, 0x00u, 0x01u, 0x00u, 0x01u, /* Record handle */
    0x09u, 0x00u, 0x01u, 0x35u, 0x03u, 0x19u, 0x11u, 0x24u, /* ServiceClassID: HID */
    0x09u, 0x00u, 0x04u, 0x35u, 0x0Du,
        0x35u, 0x06u, 0x19u, 0x01u, 0x00u, 0x09u, 0x00u, 0x11u,
        0x35u, 0x03u, 0x19u, 0x00u, 0x11u,
    0x09u, 0x02u, 0x01u, 0x09u, 0x12u, 0x09u,               /* VID 0x1209 */
    0x09u, 0x02u, 0x02u, 0x09u, 0x53u, 0x46u,               /* PID 0x5346 */
    0x09u, 0x02u, 0x05u, 0x09u, 0x00u, 0x01u
};

const uint8_t *suf_bt_sdp_record_switch_pro(size_t *len_out) {
    if (len_out != NULL) {
        *len_out = sizeof(k_sdp_switch_pro);
    }
    return k_sdp_switch_pro;
}

const uint8_t *suf_bt_sdp_record_universal_hid(size_t *len_out) {
    if (len_out != NULL) {
        *len_out = sizeof(k_sdp_universal_hid);
    }
    return k_sdp_universal_hid;
}

size_t suf_bt_sdp_paginate(
    const uint8_t *record, size_t record_len,
    uint16_t offset, uint16_t max_chunk,
    uint8_t *out, size_t out_max,
    uint8_t *cont_state_out, uint8_t *cont_len_out) {
    if (record == NULL || out == NULL || cont_len_out == NULL || record_len > UINT16_MAX || out_max == 0u || offset >= record_len) {
        if (cont_len_out != NULL) {
            *cont_len_out = 0u;
        }
        return 0u;
    }
    /* Cap chunk to macOS 256-byte limit and caller buffer. */
    size_t cap = (max_chunk == 0u || max_chunk > 256u) ? 256u : (size_t)max_chunk;
    if (cap > out_max) {
        cap = out_max;
    }
    size_t rem = record_len - (size_t)offset;
    size_t chunk = (rem > cap) ? cap : rem;
    suf_memcpy(out, record + offset, chunk);

    if ((size_t)offset + chunk < record_len && cont_state_out != NULL) {
        suf_write_be16(cont_state_out, (uint16_t)(offset + chunk));
        *cont_len_out = 2u;
    } else {
        *cont_len_out = 0u;
    }
    return chunk;
}

size_t suf_bt_build_xbox_ble_adv(uint8_t *out, size_t max_len) {
    /* 18 bytes <= 31-byte legacy BLE ADV_IND limit. */
    static const uint8_t k_adv[] = {
        0x02u, 0x01u, 0x06u,                               /* Flags: LE General Disc + BR/EDR off */
        0x03u, 0x19u, 0xC4u, 0x03u,                        /* Appearance: Gamepad (0x03C4) */
        0x06u, 0xFFu, 0x06u, 0x00u, 0x03u, 0x00u, 0x80u,   /* Samsung Tizen Microsoft MSD */
        0x03u, 0x03u, 0x12u, 0x18u                         /* Complete 16-bit UUID: HID (0x1812) */
    };
    if (out == NULL || max_len < sizeof(k_adv)) {
        return 0u;
    }
    suf_memcpy(out, k_adv, sizeof(k_adv));
    return sizeof(k_adv);
}

size_t suf_bt_build_xbox_ble_scan_rsp(uint8_t *out, size_t max_len) {
    static const char k_name[] = SUF_XBOX_BLE_NAME;
    size_t name_len = sizeof(k_name) - 1u; /* 24 bytes */
    size_t total = 2u + name_len;          /* 26 bytes <= 31-byte limit */
    if (out == NULL || max_len < total) {
        return 0u;
    }
    out[0] = (uint8_t)(1u + name_len);
    out[1] = 0x09u; /* Complete Local Name */
    suf_memcpy(out + 2, k_name, name_len);
    return total;
}

uint8_t suf_bt_xbox_gatt_char_props(uint16_t uuid16) {
    if (uuid16 == SUF_GATT_UUID_HID_CTRL_PT || uuid16 == SUF_GATT_UUID_PROTOCOL_MODE) {
        /* Samsung Tizen requires Write Without Response (0x04) on 0x2A4C / 0x2A4E. */
        return (uint8_t)(SUF_GATT_PROP_WRITE_NO_RSP | 0x02u); /* Read | WriteNoRsp */
    }
    return 0x02u; /* Read */
}

bool suf_bt_slot_save(
    suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT],
    uint8_t slot_idx,
    uint8_t addr_type,
    const uint8_t bd_addr[6],
    const uint8_t link_key[16],
    suf_profile_id_t profile) {
    if (slots == NULL || addr_type > 1u || slot_idx >= SUF_BT_SLOT_COUNT || bd_addr == NULL || link_key == NULL ||
        (uint32_t)profile >= (uint32_t)SUF_PROFILE_COUNT) {
        return false;
    }
    slots[slot_idx].valid = 1u;
    slots[slot_idx].addr_type = addr_type;
    suf_memcpy(slots[slot_idx].bd_addr, bd_addr, 6u);
    suf_memcpy(slots[slot_idx].link_key, link_key, 16u);
    slots[slot_idx].profile = (uint8_t)profile;
    slots[slot_idx].reserved = 0u;
    return true;
}

bool suf_bt_slot_switch(
    const suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT],
    uint8_t *active_slot,
    uint8_t target_slot,
    suf_bt_host_slot_t *out) {
    if (slots == NULL || active_slot == NULL || target_slot >= SUF_BT_SLOT_COUNT ||
        !slots[target_slot].valid) {
        return false;
    }
    *active_slot = target_slot;
    if (out != NULL) {
        *out = slots[target_slot];
    }
    return true;
}

void suf_bt_slot_clear(suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT], uint8_t slot_idx) {
    if (slots != NULL && slot_idx < SUF_BT_SLOT_COUNT) {
        suf_memset(&slots[slot_idx], 0u, sizeof(slots[slot_idx]));
    }
}

int suf_bt_slot_find_by_addr(
    const suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT],
    uint8_t addr_type,
    const uint8_t bd_addr[6]) {
    if (slots == NULL || bd_addr == NULL || addr_type > 1u) {
        return -1;
    }
    for (uint8_t i = 0u; i < SUF_BT_SLOT_COUNT; i++) {
        if (slots[i].valid && slots[i].addr_type == addr_type &&
            suf_memcmp(slots[i].bd_addr, bd_addr, 6u) == 0) {
            return (int)i;
        }
    }
    return -1;
}

void suf_bt_slot_clear_all(suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT]) {
    if (slots != NULL) {
        suf_memset(slots, 0u, SUF_BT_SLOT_COUNT * sizeof(slots[0]));
    }
}
