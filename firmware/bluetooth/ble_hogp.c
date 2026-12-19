/* SPDX-License-Identifier: MIT */
#include "ble_hogp.h"
#include "bt_protocol.h"
#include "../profiles/profile.h"

#define SUF_ATT_OP_ERROR_RSP            0x01u
#define SUF_ATT_OP_EXCHANGE_MTU_REQ     0x02u
#define SUF_ATT_OP_EXCHANGE_MTU_RSP     0x03u
#define SUF_ATT_OP_FIND_INFO_REQ        0x04u
#define SUF_ATT_OP_FIND_INFO_RSP        0x05u
#define SUF_ATT_OP_FIND_BY_TYPE_REQ     0x06u
#define SUF_ATT_OP_FIND_BY_TYPE_RSP     0x07u
#define SUF_ATT_OP_READ_BY_TYPE_REQ     0x08u
#define SUF_ATT_OP_READ_BY_TYPE_RSP     0x09u
#define SUF_ATT_OP_READ_REQ             0x0Au
#define SUF_ATT_OP_READ_RSP             0x0Bu
#define SUF_ATT_OP_READ_BLOB_REQ        0x0Cu
#define SUF_ATT_OP_READ_BLOB_RSP        0x0Du
#define SUF_ATT_OP_READ_BY_GROUP_REQ    0x10u
#define SUF_ATT_OP_READ_BY_GROUP_RSP    0x11u
#define SUF_ATT_OP_WRITE_REQ            0x12u
#define SUF_ATT_OP_WRITE_RSP            0x13u
#define SUF_ATT_OP_HANDLE_VALUE_NTF     0x1Bu
#define SUF_ATT_OP_WRITE_CMD            0x52u

#define SUF_L2CAP_SIG_CONN_PARAM_REQ    0x12u
#define SUF_L2CAP_SIG_CONN_PARAM_RSP    0x13u

#define SUF_GATT_UUID_PRIMARY_SVC       0x2800u
#define SUF_GATT_UUID_CHAR_DECL         0x2803u
#define SUF_GATT_UUID_CCCD              0x2902u
#define SUF_GATT_UUID_REPORT_REF        0x2908u

#define SUF_GATT_SVC_GAP                0x1800u
#define SUF_GATT_SVC_GATT               0x1801u
#define SUF_GATT_SVC_DIS                0x180Au
#define SUF_GATT_SVC_BAS                0x180Fu
#define SUF_GATT_SVC_HID                0x1812u

#define SUF_GATT_CHAR_DEV_NAME          0x2A00u
#define SUF_GATT_CHAR_APPEARANCE        0x2A01u
#define SUF_GATT_CHAR_PPCP              0x2A04u
#define SUF_GATT_CHAR_SVC_CHANGED       0x2A05u
#define SUF_GATT_CHAR_BATTERY_LEVEL     0x2A19u
#define SUF_GATT_CHAR_MODEL_NUM         0x2A24u
#define SUF_GATT_CHAR_MFG_NAME          0x2A29u
#define SUF_GATT_CHAR_HID_INFO          0x2A4Au
#define SUF_GATT_CHAR_REPORT_MAP        0x2A4Bu
#define SUF_GATT_CHAR_REPORT            0x2A4Du
#define SUF_GATT_CHAR_PNP_ID            0x2A50u

#define SUF_UHID_BLE_NAME               "SUF Universal Gamepad"
#define SUF_UHID_DIS_MFG                "SUF Project"
#define SUF_UHID_DIS_MODEL              "SUF-001"

#define SUF_GATT_PROP_READ              0x02u
#define SUF_GATT_PROP_WRITE_NO_RSP      0x04u
#define SUF_GATT_PROP_WRITE             0x08u
#define SUF_GATT_PROP_NOTIFY            0x10u
#define SUF_GATT_PROP_INDICATE          0x20u

#define SUF_XBOX_INPUT_LEN              16u
#define SUF_XBOX_OUTPUT_LEN             8u
#define SUF_UHID_INPUT_LEN              15u
#define SUF_UHID_OUTPUT_LEN             4u

/* Xbox Series BLE (045E:0B13) Report Map: Report ID 0x01 (16 B input) + 0x03 (8 B rumble output). */
static const uint8_t k_xbox_report_map[] = {
    0x05u, 0x01u, 0x09u, 0x05u, 0xA1u, 0x01u,             /* Usage Page (Generic Desktop), Game Pad */
    0x85u, 0x01u,                                         /* Report ID 1: Input (16 B excl ID) */
    0x09u, 0x01u, 0xA1u, 0x00u,                           /* Physical: LX, LY */
    0x09u, 0x30u, 0x09u, 0x31u,
    0x15u, 0x00u, 0x27u, 0xFFu, 0xFFu, 0x00u, 0x00u,
    0x75u, 0x10u, 0x95u, 0x02u, 0x81u, 0x02u,
    0xC0u,
    0x09u, 0x01u, 0xA1u, 0x00u,                           /* Physical: RX, RY */
    0x09u, 0x32u, 0x09u, 0x35u,
    0x15u, 0x00u, 0x27u, 0xFFu, 0xFFu, 0x00u, 0x00u,
    0x75u, 0x10u, 0x95u, 0x02u, 0x81u, 0x02u,
    0xC0u,
    0x05u, 0x02u, 0x09u, 0xC5u,                           /* LT: 10-bit + 6 pad */
    0x15u, 0x00u, 0x26u, 0xFFu, 0x03u,
    0x75u, 0x0Au, 0x95u, 0x01u, 0x81u, 0x02u,
    0x75u, 0x06u, 0x95u, 0x01u, 0x81u, 0x03u,
    0x09u, 0xC4u,                                         /* RT: 10-bit + 6 pad */
    0x15u, 0x00u, 0x26u, 0xFFu, 0x03u,
    0x75u, 0x0Au, 0x95u, 0x01u, 0x81u, 0x02u,
    0x75u, 0x06u, 0x95u, 0x01u, 0x81u, 0x03u,
    0x05u, 0x01u, 0x09u, 0x39u,                           /* Hat: 1..8, 0=null, 4-bit + 4 pad */
    0x15u, 0x01u, 0x25u, 0x08u, 0x35u, 0x00u, 0x46u, 0x3Bu, 0x01u,
    0x65u, 0x14u, 0x75u, 0x04u, 0x95u, 0x01u, 0x81u, 0x42u,
    0x65u, 0x00u, 0x75u, 0x04u, 0x95u, 0x01u, 0x81u, 0x03u,
    0x05u, 0x09u, 0x19u, 0x01u, 0x29u, 0x0Fu,             /* 15 buttons + 1 pad */
    0x15u, 0x00u, 0x25u, 0x01u,
    0x75u, 0x01u, 0x95u, 0x0Fu, 0x81u, 0x02u,
    0x75u, 0x01u, 0x95u, 0x01u, 0x81u, 0x03u,
    0x05u, 0x0Cu, 0x0Au, 0xB2u, 0x00u,                    /* Share (Consumer Record) + 7 pad */
    0x15u, 0x00u, 0x25u, 0x01u,
    0x75u, 0x01u, 0x95u, 0x01u, 0x81u, 0x02u,
    0x75u, 0x07u, 0x95u, 0x01u, 0x81u, 0x03u,
    0x85u, 0x03u,                                         /* Report ID 3: Output (8 B excl ID) */
    0x05u, 0x0Fu, 0x09u, 0x21u, 0xA1u, 0x02u,
    0x09u, 0x97u, 0x15u, 0x00u, 0x25u, 0x01u,             /* Enable mask (4-bit + 4 pad) */
    0x75u, 0x04u, 0x95u, 0x01u, 0x91u, 0x02u,
    0x75u, 0x04u, 0x95u, 0x01u, 0x91u, 0x03u,
    0x09u, 0x70u, 0x15u, 0x00u, 0x25u, 0x64u,             /* LT, RT, Heavy, Light (0..100) */
    0x75u, 0x08u, 0x95u, 0x04u, 0x91u, 0x02u,
    0x09u, 0x50u, 0x66u, 0x01u, 0x10u, 0x55u, 0xFEu,      /* Duration (10 ms) */
    0x15u, 0x00u, 0x26u, 0xFFu, 0x00u,
    0x75u, 0x08u, 0x95u, 0x01u, 0x91u, 0x02u,
    0x09u, 0xA7u, 0x75u, 0x08u, 0x95u, 0x01u, 0x91u, 0x02u, /* Start delay (10 ms) */
    0x65u, 0x00u, 0x55u, 0x00u,
    0x09u, 0x7Cu, 0x75u, 0x08u, 0x95u, 0x01u, 0x91u, 0x02u, /* Loop count */
    0xC0u, 0xC0u
};

/* Universal HID (1209:945F) Report Map: matches usb_descriptors.c (15 B in / 4 B out excl ID). */
static const uint8_t k_universal_report_map[] = {
    0x05u, 0x01u, 0x09u, 0x05u, 0xA1u, 0x01u,
    0x85u, 0x01u,
    0x05u, 0x09u, 0x19u, 0x01u, 0x29u, 0x11u, 0x15u, 0x00u, 0x25u, 0x01u,
    0x75u, 0x01u, 0x95u, 0x11u, 0x81u, 0x02u,
    0x75u, 0x07u, 0x95u, 0x01u, 0x81u, 0x03u,
    0x05u, 0x01u, 0x09u, 0x39u, 0x15u, 0x00u, 0x25u, 0x07u, 0x46u, 0x3Bu, 0x01u,
    0x75u, 0x08u, 0x95u, 0x01u, 0x81u, 0x42u,
    0x09u, 0x30u, 0x09u, 0x31u, 0x09u, 0x32u, 0x09u, 0x35u,
    0x15u, 0x00u, 0x26u, 0xFFu, 0x00u, 0x75u, 0x08u, 0x95u, 0x04u, 0x81u, 0x02u,
    0x05u, 0x02u, 0x09u, 0xC5u, 0x09u, 0xC4u,
    0x15u, 0x00u, 0x27u, 0xFFu, 0xFFu, 0x00u, 0x00u, 0x75u, 0x10u, 0x95u, 0x02u, 0x81u, 0x02u,
    0x06u, 0x00u, 0xFFu, 0x09u, 0x20u, 0x09u, 0x21u, 0x09u, 0x22u,
    0x26u, 0xFFu, 0x00u, 0x75u, 0x08u, 0x95u, 0x03u, 0x81u, 0x02u,
    0x85u, 0x02u,
    0x09u, 0x23u, 0x15u, 0x00u, 0x27u, 0xFFu, 0xFFu, 0x00u, 0x00u,
    0x75u, 0x10u, 0x95u, 0x02u, 0x91u, 0x02u,
    0xC0u
};

static const uint8_t k_xbox_pnp_id[7] = {
    0x02u, 0x5Eu, 0x04u, 0x13u, 0x0Bu, 0x09u, 0x05u /* USB-IF 045E:0B13 v0509 */
};
static const uint8_t k_uhid_pnp_id[7] = {
    0x02u, 0x09u, 0x12u, 0x5Fu, 0x94u, 0x00u, 0x03u /* USB-IF 1209:945F v0300 */
};

static const uint8_t k_appearance_gamepad[2] = { 0xC4u, 0x03u };
static const uint8_t k_ppcp_low_latency[8] = {
    0x06u, 0x00u, /* interval_min = 6 (7.5 ms) */
    0x09u, 0x00u, /* interval_max = 9 (11.25 ms) */
    0x00u, 0x00u, /* latency = 0 */
    0x90u, 0x01u  /* timeout = 400 (4.0 s) */
};
static const uint8_t k_svc_changed_val[4] = { 0x01u, 0x00u, 0xFFu, 0xFFu };
static const uint8_t k_hid_info_val[4] = { 0x11u, 0x01u, 0x00u, 0x02u }; /* v1.11, NormallyConnectable */
static const uint8_t k_report_ref_in[2] = { 0x01u, 0x01u };
static const uint8_t k_report_ref_out_xbox[2] = { 0x03u, 0x02u };
static const uint8_t k_report_ref_out_uhid[2] = { 0x02u, 0x02u };

typedef struct {
    uint16_t start;
    uint16_t end;
    uint16_t uuid;
} gatt_svc_group_t;

static const gatt_svc_group_t k_services[] = {
    { SUF_BLE_HDL_GAP_SVC,  0x0007u, SUF_GATT_SVC_GAP },
    { SUF_BLE_HDL_GATT_SVC, 0x000Bu, SUF_GATT_SVC_GATT },
    { SUF_BLE_HDL_DIS_SVC,  0x0012u, SUF_GATT_SVC_DIS },
    { SUF_BLE_HDL_BAS_SVC,  0x0016u, SUF_GATT_SVC_BAS },
    { SUF_BLE_HDL_HID_SVC,  0x0026u, SUF_GATT_SVC_HID }
};

/* Handle UUID table indexed by (handle - 1) for handles 0x0001..0x0026. */
static const uint16_t k_handle_uuid[SUF_BLE_HDL_LAST] = {
    /* 0x0001..0x0007 GAP */
    SUF_GATT_UUID_PRIMARY_SVC,
    SUF_GATT_UUID_CHAR_DECL, SUF_GATT_CHAR_DEV_NAME,
    SUF_GATT_UUID_CHAR_DECL, SUF_GATT_CHAR_APPEARANCE,
    SUF_GATT_UUID_CHAR_DECL, SUF_GATT_CHAR_PPCP,
    /* 0x0008..0x000B GATT */
    SUF_GATT_UUID_PRIMARY_SVC,
    SUF_GATT_UUID_CHAR_DECL, SUF_GATT_CHAR_SVC_CHANGED, SUF_GATT_UUID_CCCD,
    /* 0x000C..0x0012 DIS */
    SUF_GATT_UUID_PRIMARY_SVC,
    SUF_GATT_UUID_CHAR_DECL, SUF_GATT_CHAR_MFG_NAME,
    SUF_GATT_UUID_CHAR_DECL, SUF_GATT_CHAR_MODEL_NUM,
    SUF_GATT_UUID_CHAR_DECL, SUF_GATT_CHAR_PNP_ID,
    /* 0x0013..0x0016 BAS */
    SUF_GATT_UUID_PRIMARY_SVC,
    SUF_GATT_UUID_CHAR_DECL, SUF_GATT_CHAR_BATTERY_LEVEL, SUF_GATT_UUID_CCCD,
    /* 0x0017..0x0026 HID */
    SUF_GATT_UUID_PRIMARY_SVC,
    SUF_GATT_UUID_CHAR_DECL, SUF_GATT_UUID_PROTOCOL_MODE,
    SUF_GATT_UUID_CHAR_DECL, SUF_GATT_CHAR_HID_INFO,
    SUF_GATT_UUID_CHAR_DECL, SUF_GATT_UUID_HID_CTRL_PT,
    SUF_GATT_UUID_CHAR_DECL, SUF_GATT_CHAR_REPORT_MAP,
    SUF_GATT_UUID_CHAR_DECL, SUF_GATT_CHAR_REPORT, SUF_GATT_UUID_CCCD, SUF_GATT_UUID_REPORT_REF,
    SUF_GATT_UUID_CHAR_DECL, SUF_GATT_CHAR_REPORT, SUF_GATT_UUID_REPORT_REF
};

static bool is_xbox(const suf_ble_hogp_t *ble) {
    return ble->profile == (uint8_t)SUF_PROFILE_XINPUT;
}

static size_t input_report_len(const suf_ble_hogp_t *ble) {
    return is_xbox(ble) ? SUF_XBOX_INPUT_LEN : SUF_UHID_INPUT_LEN;
}

static size_t output_report_len(const suf_ble_hogp_t *ble) {
    return is_xbox(ble) ? SUF_XBOX_OUTPUT_LEN : SUF_UHID_OUTPUT_LEN;
}

static bool handle_requires_enc(uint16_t handle) {
    return handle == SUF_BLE_HDL_HID_MAP_VAL ||
           handle == SUF_BLE_HDL_HID_IN_VAL ||
           handle == SUF_BLE_HDL_HID_IN_CCCD ||
           handle == SUF_BLE_HDL_HID_OUT_VAL;
}

static bool att_send(suf_ble_hogp_t *ble, const uint8_t *pdu, size_t len) {
    if (ble->tx == NULL) {
        return false;
    }
    return ble->tx(ble->tx_ctx, SUF_BLE_CID_ATT, pdu, len);
}

static bool att_send_error(suf_ble_hogp_t *ble, uint8_t req_op, uint16_t handle, uint8_t err) {
    uint8_t rsp[5];
    rsp[0] = SUF_ATT_OP_ERROR_RSP;
    rsp[1] = req_op;
    suf_write_le16(rsp + 2u, handle);
    rsp[4] = err;
    return att_send(ble, rsp, sizeof(rsp));
}

static uint16_t axis_to_u16(int16_t v, bool invert) {
    int32_t s = invert ? -(int32_t)v : (int32_t)v;
    int32_t u = s + 32768;
    if (u < 0) {
        return 0u;
    }
    if (u > 65535) {
        return 65535u;
    }
    return (uint16_t)u;
}

const uint8_t *suf_ble_hogp_report_map(suf_profile_id_t profile, size_t *len_out) {
    if (profile == SUF_PROFILE_XINPUT) {
        if (len_out != NULL) {
            *len_out = sizeof(k_xbox_report_map);
        }
        return k_xbox_report_map;
    }
    if (len_out != NULL) {
        *len_out = sizeof(k_universal_report_map);
    }
    return k_universal_report_map;
}

static uint8_t att_read_value(
    const suf_ble_hogp_t *ble,
    uint16_t handle,
    uint8_t scratch[16],
    const uint8_t **data_out,
    size_t *len_out) {
    const uint8_t *p = NULL;
    size_t n = 0u;
    bool xbox = is_xbox(ble);

    if (handle == 0u || handle > SUF_BLE_HDL_LAST) {
        return SUF_ATT_ERR_INVALID_HANDLE;
    }
    if (handle == SUF_BLE_HDL_HID_CTRL_VAL) {
        return SUF_ATT_ERR_READ_NOT_PERM;
    }
    if (ble->require_encryption && !ble->encrypted && handle_requires_enc(handle)) {
        return SUF_ATT_ERR_INSUFF_ENCRYPTION;
    }

    /* Primary service declarations. */
    for (size_t i = 0u; i < sizeof(k_services) / sizeof(k_services[0]); i++) {
        if (handle == k_services[i].start) {
            suf_write_le16(scratch, k_services[i].uuid);
            *data_out = scratch;
            *len_out = 2u;
            return 0u;
        }
    }

    /* Characteristic declarations (next handle is value handle with target UUID). */
    if (k_handle_uuid[handle - 1u] == SUF_GATT_UUID_CHAR_DECL && handle < SUF_BLE_HDL_LAST) {
        uint16_t val_hdl = (uint16_t)(handle + 1u);
        uint16_t val_uuid = k_handle_uuid[val_hdl - 1u];
        uint8_t props = SUF_GATT_PROP_READ;
        if (val_uuid == SUF_GATT_CHAR_SVC_CHANGED) {
            props = SUF_GATT_PROP_INDICATE;
        } else if (val_uuid == SUF_GATT_CHAR_BATTERY_LEVEL || val_hdl == SUF_BLE_HDL_HID_IN_VAL) {
            props = (uint8_t)(SUF_GATT_PROP_READ | SUF_GATT_PROP_NOTIFY);
        } else if (val_uuid == SUF_GATT_UUID_PROTOCOL_MODE || val_uuid == SUF_GATT_UUID_HID_CTRL_PT) {
            props = suf_bt_xbox_gatt_char_props(val_uuid);
        } else if (val_hdl == SUF_BLE_HDL_HID_OUT_VAL) {
            props = (uint8_t)(SUF_GATT_PROP_READ | SUF_GATT_PROP_WRITE_NO_RSP | SUF_GATT_PROP_WRITE);
        }
        scratch[0] = props;
        suf_write_le16(scratch + 1u, val_hdl);
        suf_write_le16(scratch + 3u, val_uuid);
        *data_out = scratch;
        *len_out = 5u;
        return 0u;
    }

    switch (handle) {
    case SUF_BLE_HDL_GAP_NAME_VAL:
        p = (const uint8_t *)(xbox ? SUF_XBOX_BLE_NAME : SUF_UHID_BLE_NAME);
        n = xbox ? (sizeof(SUF_XBOX_BLE_NAME) - 1u) : (sizeof(SUF_UHID_BLE_NAME) - 1u);
        break;
    case SUF_BLE_HDL_GAP_APPEAR_VAL:
        p = k_appearance_gamepad;
        n = sizeof(k_appearance_gamepad);
        break;
    case SUF_BLE_HDL_GAP_PPCP_VAL:
        p = k_ppcp_low_latency;
        n = sizeof(k_ppcp_low_latency);
        break;
    case SUF_BLE_HDL_GATT_SC_VAL:
        p = k_svc_changed_val;
        n = sizeof(k_svc_changed_val);
        break;
    case SUF_BLE_HDL_GATT_SC_CCCD:
        suf_write_le16(scratch, ble->svc_changed_cccd);
        p = scratch;
        n = 2u;
        break;
    case SUF_BLE_HDL_DIS_MFG_VAL:
        p = (const uint8_t *)(xbox ? SUF_XBOX_DIS_MANUFACTURER : SUF_UHID_DIS_MFG);
        n = xbox ? (sizeof(SUF_XBOX_DIS_MANUFACTURER) - 1u) : (sizeof(SUF_UHID_DIS_MFG) - 1u);
        break;
    case SUF_BLE_HDL_DIS_MODEL_VAL:
        p = (const uint8_t *)(xbox ? SUF_XBOX_DIS_MODEL : SUF_UHID_DIS_MODEL);
        n = xbox ? (sizeof(SUF_XBOX_DIS_MODEL) - 1u) : (sizeof(SUF_UHID_DIS_MODEL) - 1u);
        break;
    case SUF_BLE_HDL_DIS_PNP_VAL:
        p = xbox ? k_xbox_pnp_id : k_uhid_pnp_id;
        n = 7u;
        break;
    case SUF_BLE_HDL_BAS_LEVEL_VAL:
        scratch[0] = ble->battery_pct;
        p = scratch;
        n = 1u;
        break;
    case SUF_BLE_HDL_BAS_LEVEL_CCCD:
        suf_write_le16(scratch, ble->battery_cccd);
        p = scratch;
        n = 2u;
        break;
    case SUF_BLE_HDL_HID_PROTO_VAL:
        scratch[0] = ble->protocol_mode;
        p = scratch;
        n = 1u;
        break;
    case SUF_BLE_HDL_HID_INFO_VAL:
        p = k_hid_info_val;
        n = sizeof(k_hid_info_val);
        break;
    case SUF_BLE_HDL_HID_MAP_VAL:
        p = suf_ble_hogp_report_map((suf_profile_id_t)ble->profile, &n);
        break;
    case SUF_BLE_HDL_HID_IN_VAL:
        p = ble->last_input;
        n = input_report_len(ble);
        break;
    case SUF_BLE_HDL_HID_IN_CCCD:
        suf_write_le16(scratch, ble->input_cccd);
        p = scratch;
        n = 2u;
        break;
    case SUF_BLE_HDL_HID_IN_REF:
        p = k_report_ref_in;
        n = sizeof(k_report_ref_in);
        break;
    case SUF_BLE_HDL_HID_OUT_VAL:
        p = ble->last_output;
        n = output_report_len(ble);
        break;
    case SUF_BLE_HDL_HID_OUT_REF:
        p = xbox ? k_report_ref_out_xbox : k_report_ref_out_uhid;
        n = 2u;
        break;
    default:
        return SUF_ATT_ERR_INVALID_HANDLE;
    }

    *data_out = p;
    *len_out = n;
    return 0u;
}

static uint8_t att_write_value(
    suf_ble_hogp_t *ble,
    uint16_t handle,
    const uint8_t *val,
    size_t val_len,
    uint32_t now_ms) {
    if (handle == 0u || handle > SUF_BLE_HDL_LAST) {
        return SUF_ATT_ERR_INVALID_HANDLE;
    }
    if (ble->require_encryption && !ble->encrypted && handle_requires_enc(handle)) {
        return SUF_ATT_ERR_INSUFF_ENCRYPTION;
    }

    switch (handle) {
    case SUF_BLE_HDL_GATT_SC_CCCD:
        if (val_len != 2u) {
            return SUF_ATT_ERR_INVALID_ATTR_LEN;
        }
        ble->svc_changed_cccd = (uint16_t)(suf_read_le16(val) & 0x0002u);
        return 0u;
    case SUF_BLE_HDL_BAS_LEVEL_CCCD:
        if (val_len != 2u) {
            return SUF_ATT_ERR_INVALID_ATTR_LEN;
        }
        ble->battery_cccd = (uint16_t)(suf_read_le16(val) & 0x0001u);
        if (ble->battery_cccd != 0u) {
            ble->battery_sent = false;
        }
        return 0u;
    case SUF_BLE_HDL_HID_IN_CCCD:
        if (val_len != 2u) {
            return SUF_ATT_ERR_INVALID_ATTR_LEN;
        }
        ble->input_cccd = (uint16_t)(suf_read_le16(val) & 0x0001u);
        return 0u;
    case SUF_BLE_HDL_HID_PROTO_VAL:
        if (val_len != 1u || val[0] > 1u) {
            return SUF_ATT_ERR_INVALID_ATTR_LEN;
        }
        ble->protocol_mode = val[0];
        return 0u;
    case SUF_BLE_HDL_HID_CTRL_VAL:
        if (val_len != 1u || val[0] > 1u) {
            return SUF_ATT_ERR_INVALID_ATTR_LEN;
        }
        ble->suspended = (val[0] == 0u);
        return 0u;
    case SUF_BLE_HDL_HID_OUT_VAL: {
        size_t expected = output_report_len(ble);
        if (val_len < expected) {
            return SUF_ATT_ERR_INVALID_ATTR_LEN;
        }
        suf_memcpy(ble->last_output, val, expected);
        if (ble->haptics != NULL) {
            suf_haptics_cmd_t cmd;
            cmd.timestamp_ms = now_ms;
            if (is_xbox(ble)) {
                /* Xbox BLE 0x03 payload: [mask, lt, rt, heavy, light, dur, delay, loop]. */
                uint8_t mask = val[0];
                uint8_t lt = (mask & 0x02u) ? val[1] : 0u;
                uint8_t rt = (mask & 0x01u) ? val[2] : 0u;
                uint8_t heavy = (mask & 0x08u) ? val[3] : 0u;
                uint8_t light = (mask & 0x04u) ? val[4] : 0u;
                uint8_t lmax = (lt > heavy) ? lt : heavy;
                uint8_t rmax = (rt > light) ? rt : light;
                if (lmax > 100u) lmax = 100u;
                if (rmax > 100u) rmax = 100u;
                cmd.left_heavy = (uint16_t)(((uint32_t)lmax * 65535u) / 100u);
                cmd.right_light = (uint16_t)(((uint32_t)rmax * 65535u) / 100u);
            } else {
                cmd.left_heavy = suf_read_le16(val);
                cmd.right_light = suf_read_le16(val + 2u);
            }
            suf_haptics_set_cmd(ble->haptics, &cmd, now_ms);
        }
        return 0u;
    }
    default:
        return SUF_ATT_ERR_WRITE_NOT_PERM;
    }
}

static bool handle_att_pdu(suf_ble_hogp_t *ble, const uint8_t *pdu, size_t len, uint32_t now_ms) {
    if (len == 0u) {
        return false;
    }
    uint8_t op = pdu[0];
    uint8_t rsp[SUF_BLE_ATT_MAX_MTU];
    uint16_t eff_mtu = (ble->mtu < SUF_BLE_ATT_DEFAULT_MTU) ? SUF_BLE_ATT_DEFAULT_MTU : ble->mtu;
    if (eff_mtu > SUF_BLE_ATT_MAX_MTU) {
        eff_mtu = SUF_BLE_ATT_MAX_MTU;
    }

    switch (op) {
    case SUF_ATT_OP_ERROR_RSP:
        return true;

    case SUF_ATT_OP_EXCHANGE_MTU_REQ: {
        if (len != 3u) {
            return att_send_error(ble, op, 0u, SUF_ATT_ERR_INVALID_ATTR_LEN);
        }
        uint16_t peer_mtu = suf_read_le16(pdu + 1u);
        if (peer_mtu < SUF_BLE_ATT_DEFAULT_MTU) {
            peer_mtu = SUF_BLE_ATT_DEFAULT_MTU;
        }
        if (peer_mtu > SUF_BLE_ATT_MAX_MTU) {
            peer_mtu = SUF_BLE_ATT_MAX_MTU;
        }
        ble->mtu = peer_mtu;
        rsp[0] = SUF_ATT_OP_EXCHANGE_MTU_RSP;
        suf_write_le16(rsp + 1u, SUF_BLE_ATT_MAX_MTU);
        return att_send(ble, rsp, 3u);
    }

    case SUF_ATT_OP_FIND_INFO_REQ: {
        if (len != 5u) {
            return att_send_error(ble, op, 0u, SUF_ATT_ERR_INVALID_ATTR_LEN);
        }
        uint16_t start = suf_read_le16(pdu + 1u);
        uint16_t end = suf_read_le16(pdu + 3u);
        if (start == 0u || start > end) {
            return att_send_error(ble, op, start, SUF_ATT_ERR_INVALID_HANDLE);
        }
        if (end > SUF_BLE_HDL_LAST) {
            end = SUF_BLE_HDL_LAST;
        }
        rsp[0] = SUF_ATT_OP_FIND_INFO_RSP;
        rsp[1] = 0x01u; /* 16-bit UUIDs */
        size_t pos = 2u;
        for (uint16_t h = start; h <= end && pos + 4u <= eff_mtu; h++) {
            suf_write_le16(rsp + pos, h);
            suf_write_le16(rsp + pos + 2u, k_handle_uuid[h - 1u]);
            pos += 4u;
        }
        if (pos == 2u) {
            return att_send_error(ble, op, start, SUF_ATT_ERR_ATTR_NOT_FOUND);
        }
        return att_send(ble, rsp, pos);
    }

    case SUF_ATT_OP_FIND_BY_TYPE_REQ: {
        if (len < 7u) {
            return att_send_error(ble, op, 0u, SUF_ATT_ERR_INVALID_ATTR_LEN);
        }
        uint16_t start = suf_read_le16(pdu + 1u);
        uint16_t end = suf_read_le16(pdu + 3u);
        uint16_t uuid = suf_read_le16(pdu + 5u);
        if (start == 0u || start > end) {
            return att_send_error(ble, op, start, SUF_ATT_ERR_INVALID_HANDLE);
        }
        if (uuid != SUF_GATT_UUID_PRIMARY_SVC || len != 9u) {
            return att_send_error(ble, op, start, SUF_ATT_ERR_ATTR_NOT_FOUND);
        }
        uint16_t target = suf_read_le16(pdu + 7u);
        rsp[0] = SUF_ATT_OP_FIND_BY_TYPE_RSP;
        size_t pos = 1u;
        for (size_t i = 0u; i < sizeof(k_services) / sizeof(k_services[0]); i++) {
            if (k_services[i].start >= start && k_services[i].start <= end &&
                k_services[i].uuid == target && pos + 4u <= eff_mtu) {
                suf_write_le16(rsp + pos, k_services[i].start);
                suf_write_le16(rsp + pos + 2u, k_services[i].end);
                pos += 4u;
            }
        }
        if (pos == 1u) {
            return att_send_error(ble, op, start, SUF_ATT_ERR_ATTR_NOT_FOUND);
        }
        return att_send(ble, rsp, pos);
    }

    case SUF_ATT_OP_READ_BY_TYPE_REQ: {
        if (len != 7u) {
            return att_send_error(ble, op, 0u, SUF_ATT_ERR_REQ_NOT_SUPPORTED);
        }
        uint16_t start = suf_read_le16(pdu + 1u);
        uint16_t end = suf_read_le16(pdu + 3u);
        uint16_t uuid = suf_read_le16(pdu + 5u);
        if (start == 0u || start > end) {
            return att_send_error(ble, op, start, SUF_ATT_ERR_INVALID_HANDLE);
        }
        if (end > SUF_BLE_HDL_LAST) {
            end = SUF_BLE_HDL_LAST;
        }
        rsp[0] = SUF_ATT_OP_READ_BY_TYPE_RSP;
        size_t pos = 2u;
        size_t item_len = 0u;
        uint8_t scratch[16];
        for (uint16_t h = start; h <= end; h++) {
            if (k_handle_uuid[h - 1u] != uuid) {
                continue;
            }
            const uint8_t *val = NULL;
            size_t vlen = 0u;
            uint8_t err = att_read_value(ble, h, scratch, &val, &vlen);
            if (err != 0u) {
                if (pos == 2u) {
                    return att_send_error(ble, op, h, err);
                }
                break;
            }
            size_t max_val = (size_t)eff_mtu - 4u;
            if (vlen > max_val) {
                vlen = max_val;
            }
            if (pos == 2u) {
                item_len = 2u + vlen;
                if (item_len > 255u) {
                    item_len = 255u;
                    vlen = item_len - 2u;
                }
                rsp[1] = (uint8_t)item_len;
            } else if (2u + vlen != item_len || pos + item_len > eff_mtu) {
                break;
            }
            suf_write_le16(rsp + pos, h);
            suf_memcpy(rsp + pos + 2u, val, vlen);
            pos += item_len;
        }
        if (pos == 2u) {
            return att_send_error(ble, op, start, SUF_ATT_ERR_ATTR_NOT_FOUND);
        }
        return att_send(ble, rsp, pos);
    }

    case SUF_ATT_OP_READ_REQ: {
        if (len != 3u) {
            return att_send_error(ble, op, 0u, SUF_ATT_ERR_INVALID_ATTR_LEN);
        }
        uint16_t handle = suf_read_le16(pdu + 1u);
        uint8_t scratch[16];
        const uint8_t *val = NULL;
        size_t vlen = 0u;
        uint8_t err = att_read_value(ble, handle, scratch, &val, &vlen);
        if (err != 0u) {
            return att_send_error(ble, op, handle, err);
        }
        size_t chunk = (vlen > (size_t)eff_mtu - 1u) ? ((size_t)eff_mtu - 1u) : vlen;
        rsp[0] = SUF_ATT_OP_READ_RSP;
        suf_memcpy(rsp + 1u, val, chunk);
        return att_send(ble, rsp, 1u + chunk);
    }

    case SUF_ATT_OP_READ_BLOB_REQ: {
        if (len != 5u) {
            return att_send_error(ble, op, 0u, SUF_ATT_ERR_INVALID_ATTR_LEN);
        }
        uint16_t handle = suf_read_le16(pdu + 1u);
        uint16_t offset = suf_read_le16(pdu + 3u);
        uint8_t scratch[16];
        const uint8_t *val = NULL;
        size_t vlen = 0u;
        uint8_t err = att_read_value(ble, handle, scratch, &val, &vlen);
        if (err != 0u) {
            return att_send_error(ble, op, handle, err);
        }
        if (offset > vlen) {
            return att_send_error(ble, op, handle, SUF_ATT_ERR_INVALID_OFFSET);
        }
        size_t rem = vlen - offset;
        size_t chunk = (rem > (size_t)eff_mtu - 1u) ? ((size_t)eff_mtu - 1u) : rem;
        rsp[0] = SUF_ATT_OP_READ_BLOB_RSP;
        if (chunk > 0u) {
            suf_memcpy(rsp + 1u, val + offset, chunk);
        }
        return att_send(ble, rsp, 1u + chunk);
    }

    case SUF_ATT_OP_READ_BY_GROUP_REQ: {
        if (len != 7u) {
            return att_send_error(ble, op, 0u, SUF_ATT_ERR_REQ_NOT_SUPPORTED);
        }
        uint16_t start = suf_read_le16(pdu + 1u);
        uint16_t end = suf_read_le16(pdu + 3u);
        uint16_t uuid = suf_read_le16(pdu + 5u);
        if (start == 0u || start > end) {
            return att_send_error(ble, op, start, SUF_ATT_ERR_INVALID_HANDLE);
        }
        if (uuid != SUF_GATT_UUID_PRIMARY_SVC) {
            return att_send_error(ble, op, start, SUF_ATT_ERR_UNSUPPORTED_GROUP);
        }
        rsp[0] = SUF_ATT_OP_READ_BY_GROUP_RSP;
        rsp[1] = 6u; /* start(2) + end(2) + uuid16(2) */
        size_t pos = 2u;
        for (size_t i = 0u; i < sizeof(k_services) / sizeof(k_services[0]); i++) {
            if (k_services[i].start >= start && k_services[i].start <= end &&
                pos + 6u <= eff_mtu) {
                suf_write_le16(rsp + pos, k_services[i].start);
                suf_write_le16(rsp + pos + 2u, k_services[i].end);
                suf_write_le16(rsp + pos + 4u, k_services[i].uuid);
                pos += 6u;
            }
        }
        if (pos == 2u) {
            return att_send_error(ble, op, start, SUF_ATT_ERR_ATTR_NOT_FOUND);
        }
        return att_send(ble, rsp, pos);
    }

    case SUF_ATT_OP_WRITE_REQ: {
        if (len < 3u) {
            return att_send_error(ble, op, 0u, SUF_ATT_ERR_INVALID_ATTR_LEN);
        }
        uint16_t handle = suf_read_le16(pdu + 1u);
        uint8_t err = att_write_value(ble, handle, pdu + 3u, len - 3u, now_ms);
        if (err != 0u) {
            return att_send_error(ble, op, handle, err);
        }
        rsp[0] = SUF_ATT_OP_WRITE_RSP;
        return att_send(ble, rsp, 1u);
    }

    case SUF_ATT_OP_WRITE_CMD: {
        if (len < 3u) {
            return false;
        }
        uint16_t handle = suf_read_le16(pdu + 1u);
        return att_write_value(ble, handle, pdu + 3u, len - 3u, now_ms) == 0u;
    }

    default:
        return att_send_error(ble, op, 0u, SUF_ATT_ERR_REQ_NOT_SUPPORTED);
    }
}

static bool smp_send(suf_ble_hogp_t *ble, const uint8_t *pdu, size_t len) {
    if (ble->tx == NULL) {
        return false;
    }
    return ble->tx(ble->tx_ctx, SUF_BLE_CID_SMP, pdu, len);
}

static bool smp_send_failed(suf_ble_hogp_t *ble, uint8_t reason) {
    uint8_t pdu[2] = { SUF_SMP_PAIRING_FAILED, reason };
    ble->smp_state = (uint8_t)SUF_SMP_IDLE;
    suf_ble_secure_zero(ble->smp_rand, sizeof(ble->smp_rand));
    suf_ble_secure_zero(ble->peer_confirm, sizeof(ble->peer_confirm));
    (void)smp_send(ble, pdu, sizeof(pdu));
    return false;
}

static void smp_compute_c1_le(
    const suf_ble_hogp_t *ble,
    const uint8_t rand_le[16],
    uint8_t confirm_le_out[16]) {
    uint8_t tk[16];
    uint8_t r_be[16];
    uint8_t preq_be[7];
    uint8_t pres_be[7];
    uint8_t ia_be[6];
    uint8_t ra_be[6];
    uint8_t confirm_be[16];

    suf_memset(tk, 0u, sizeof(tk)); /* Legacy Just-Works TK = 0 */
    suf_ble_reverse_bytes(r_be, rand_le, 16u);
    suf_ble_reverse_bytes(preq_be, ble->preq, 7u);
    suf_ble_reverse_bytes(pres_be, ble->pres, 7u);
    suf_ble_reverse_bytes(ia_be, ble->peer_addr, 6u);
    suf_ble_reverse_bytes(ra_be, ble->local_addr, 6u);

    suf_smp_c1(tk, r_be, preq_be, pres_be,
               ble->peer_addr_type, ia_be,
               ble->local_addr_type, ra_be,
               confirm_be);
    suf_ble_reverse_bytes(confirm_le_out, confirm_be, 16u);

    suf_ble_secure_zero(r_be, sizeof(r_be));
    suf_ble_secure_zero(confirm_be, sizeof(confirm_be));
}

static bool handle_smp_pdu(suf_ble_hogp_t *ble, const uint8_t *pdu, size_t len) {
    if (len == 0u) {
        return false;
    }
    switch (pdu[0]) {
    case SUF_SMP_PAIRING_REQ: {
        if (len != 7u) {
            return smp_send_failed(ble, SUF_SMP_ERR_INVALID_PARAMS);
        }
        uint8_t max_key = pdu[4];
        if (max_key < 7u || max_key > 16u) {
            return smp_send_failed(ble, SUF_SMP_ERR_ENC_KEY_SIZE);
        }
        suf_memcpy(ble->preq, pdu, 7u);
        ble->pres[0] = SUF_SMP_PAIRING_RSP;
        ble->pres[1] = 0x03u; /* NoInputNoOutput (Just Works) */
        ble->pres[2] = 0x00u; /* No OOB */
        ble->pres[3] = 0x01u; /* Bonding, Legacy, No MITM */
        ble->pres[4] = 0x10u; /* Max key size = 16 bytes */
        ble->pres[5] = 0x00u; /* Initiator key dist: none */
        ble->pres[6] = 0x01u; /* Responder key dist: EncKey (LTK + EDIV/Rand) */
        ble->smp_state = (uint8_t)SUF_SMP_WAIT_CONFIRM;
        return smp_send(ble, ble->pres, 7u);
    }

    case SUF_SMP_PAIRING_CONFIRM: {
        if (len != 17u || ble->smp_state != (uint8_t)SUF_SMP_WAIT_CONFIRM) {
            return smp_send_failed(ble, SUF_SMP_ERR_UNSPECIFIED);
        }
        suf_memcpy(ble->peer_confirm, pdu + 1u, 16u);
        if (ble->entropy_cb == NULL || !ble->entropy_cb(ble->entropy_ctx, ble->smp_rand, 16u)) {
            return smp_send_failed(ble, SUF_SMP_ERR_NOT_SUPPORTED);
        }
        uint8_t rsp[17];
        rsp[0] = SUF_SMP_PAIRING_CONFIRM;
        smp_compute_c1_le(ble, ble->smp_rand, rsp + 1u);
        ble->smp_state = (uint8_t)SUF_SMP_WAIT_RANDOM;
        return smp_send(ble, rsp, sizeof(rsp));
    }

    case SUF_SMP_PAIRING_RANDOM: {
        if (len != 17u || ble->smp_state != (uint8_t)SUF_SMP_WAIT_RANDOM) {
            return smp_send_failed(ble, SUF_SMP_ERR_UNSPECIFIED);
        }
        uint8_t expected[16];
        smp_compute_c1_le(ble, pdu + 1u, expected);
        bool match = suf_ble_ct_equal(expected, ble->peer_confirm, 16u);
        suf_ble_secure_zero(expected, sizeof(expected));
        if (!match) {
            return smp_send_failed(ble, SUF_SMP_ERR_CONFIRM_FAILED);
        }

        uint8_t rsp[17];
        rsp[0] = SUF_SMP_PAIRING_RANDOM;
        suf_memcpy(rsp + 1u, ble->smp_rand, 16u);
        bool sent = smp_send(ble, rsp, sizeof(rsp));

        uint8_t tk[16];
        uint8_t srand_be[16];
        uint8_t mrand_be[16];
        uint8_t stk_be[16];
        uint8_t stk_le[16];
        suf_memset(tk, 0u, sizeof(tk));
        suf_ble_reverse_bytes(srand_be, ble->smp_rand, 16u);
        suf_ble_reverse_bytes(mrand_be, pdu + 1u, 16u);
        suf_smp_s1(tk, srand_be, mrand_be, stk_be);
        suf_ble_reverse_bytes(stk_le, stk_be, 16u);

        ble->smp_state = (uint8_t)SUF_SMP_WAIT_ENCRYPT;
        suf_ble_secure_zero(ble->smp_rand, sizeof(ble->smp_rand));
        suf_ble_secure_zero(ble->peer_confirm, sizeof(ble->peer_confirm));
        if (ble->on_stk_ready != NULL) {
            ble->on_stk_ready(ble->on_stk_ctx, stk_le);
        }
        suf_ble_secure_zero(srand_be, sizeof(srand_be));
        suf_ble_secure_zero(mrand_be, sizeof(mrand_be));
        suf_ble_secure_zero(stk_be, sizeof(stk_be));
        suf_ble_secure_zero(stk_le, sizeof(stk_le));
        return sent;
    }

    case SUF_SMP_PAIRING_FAILED:
        ble->smp_state = (uint8_t)SUF_SMP_IDLE;
        suf_ble_secure_zero(ble->smp_rand, sizeof(ble->smp_rand));
        suf_ble_secure_zero(ble->peer_confirm, sizeof(ble->peer_confirm));
        return true;

    default:
        return smp_send_failed(ble, SUF_SMP_ERR_NOT_SUPPORTED);
    }
}

void suf_ble_hogp_init(
    suf_ble_hogp_t *ble,
    suf_profile_id_t profile,
    suf_ble_tx_fn tx,
    void *tx_ctx,
    suf_haptics_ctx_t *haptics,
    suf_bt_host_slot_t *slots,
    uint8_t bond_slot) {
    if (ble == NULL) {
        return;
    }
    suf_memset(ble, 0u, sizeof(*ble));
    ble->tx = tx;
    ble->tx_ctx = tx_ctx;
    ble->haptics = haptics;
    ble->slots = slots;
    ble->profile = (profile == SUF_PROFILE_XINPUT)
                       ? (uint8_t)SUF_PROFILE_XINPUT
                       : (uint8_t)SUF_PROFILE_UNIVERSAL_HID;
    ble->bond_slot = (bond_slot < SUF_BT_SLOT_COUNT) ? bond_slot : 0u;
    ble->protocol_mode = 0x01u; /* Report Protocol */
    ble->battery_pct = 100u;
    ble->sig_id = 1u;
    ble->mtu = SUF_BLE_ATT_DEFAULT_MTU;
    ble->require_encryption = true;
}

void suf_ble_hogp_set_entropy(suf_ble_hogp_t *ble, suf_ble_entropy_fn cb, void *ctx) {
    if (ble != NULL) {
        ble->entropy_cb = cb;
        ble->entropy_ctx = ctx;
    }
}

void suf_ble_hogp_set_stk_callback(suf_ble_hogp_t *ble, suf_ble_stk_fn cb, void *ctx) {
    if (ble != NULL) {
        ble->on_stk_ready = cb;
        ble->on_stk_ctx = ctx;
    }
}

void suf_ble_hogp_set_local_addr(suf_ble_hogp_t *ble, uint8_t addr_type, const uint8_t addr[6]) {
    if (ble != NULL && addr != NULL) {
        ble->local_addr_type = (uint8_t)(addr_type & 0x01u);
        suf_memcpy(ble->local_addr, addr, 6u);
    }
}

void suf_ble_hogp_set_require_encryption(suf_ble_hogp_t *ble, bool required) {
    if (ble != NULL) {
        ble->require_encryption = required;
    }
}

void suf_ble_hogp_on_connect(
    suf_ble_hogp_t *ble,
    uint8_t peer_addr_type,
    const uint8_t peer_addr[6]) {
    if (ble == NULL) {
        return;
    }
    ble->connected = true;
    ble->encrypted = false;
    ble->suspended = false;
    ble->battery_sent = false;
    ble->smp_state = (uint8_t)SUF_SMP_IDLE;
    ble->mtu = SUF_BLE_ATT_DEFAULT_MTU;
    ble->input_cccd = 0u;
    ble->battery_cccd = 0u;
    ble->svc_changed_cccd = 0u;
    ble->peer_addr_type = (uint8_t)(peer_addr_type & 0x01u);
    if (peer_addr != NULL) {
        suf_memcpy(ble->peer_addr, peer_addr, 6u);
    } else {
        suf_memset(ble->peer_addr, 0u, 6u);
    }
}

void suf_ble_hogp_on_disconnect(suf_ble_hogp_t *ble) {
    if (ble == NULL) {
        return;
    }
    ble->connected = false;
    ble->encrypted = false;
    ble->suspended = false;
    ble->battery_sent = false;
    ble->smp_state = (uint8_t)SUF_SMP_IDLE;
    ble->mtu = SUF_BLE_ATT_DEFAULT_MTU;
    ble->input_cccd = 0u;
    ble->battery_cccd = 0u;
    ble->svc_changed_cccd = 0u;
    suf_memset(ble->preq, 0u, sizeof(ble->preq));
    suf_memset(ble->pres, 0u, sizeof(ble->pres));
    suf_ble_secure_zero(ble->peer_confirm, sizeof(ble->peer_confirm));
    suf_ble_secure_zero(ble->smp_rand, sizeof(ble->smp_rand));
}

void suf_ble_hogp_on_encryption_change(suf_ble_hogp_t *ble, bool encrypted) {
    if (ble == NULL) {
        return;
    }
    ble->encrypted = encrypted;
    if (!encrypted || ble->smp_state != (uint8_t)SUF_SMP_WAIT_ENCRYPT) {
        return;
    }

    if ((ble->preq[3] & 0x01u) != 0u && (ble->pres[3] & 0x01u) != 0u &&
        (ble->pres[6] & 0x01u) != 0u) {
        uint8_t enc_info[17];
        uint8_t master_id[11];
        if (ble->entropy_cb == NULL ||
            !ble->entropy_cb(ble->entropy_ctx, enc_info + 1u, 16u)) {
            (void)smp_send_failed(ble, SUF_SMP_ERR_NOT_SUPPORTED);
            return;
        }
        uint16_t ediv = 0u;
        suf_ble_hogp_derive_ediv_rand(enc_info + 1u, ble->peer_addr, &ediv, master_id + 3u);
        enc_info[0] = SUF_SMP_ENCRYPTION_INFO;
        master_id[0] = SUF_SMP_MASTER_IDENT;
        suf_write_le16(master_id + 1u, ediv);
        (void)smp_send(ble, enc_info, sizeof(enc_info));
        (void)smp_send(ble, master_id, sizeof(master_id));

        if (ble->slots != NULL) {
            /* Store BLE LTK with addr_type=1 so BLE bonds never collide with Classic keys. */
            (void)suf_bt_slot_save(
                ble->slots,
                ble->bond_slot,
                1u,
                ble->peer_addr,
                enc_info + 1u,
                (suf_profile_id_t)ble->profile);
        }
        suf_ble_secure_zero(&ediv, sizeof(ediv));
        suf_ble_secure_zero(enc_info, sizeof(enc_info));
        suf_ble_secure_zero(master_id, sizeof(master_id));
        ble->smp_state = (uint8_t)SUF_SMP_BONDED;
    } else {
        ble->smp_state = (uint8_t)SUF_SMP_IDLE;
    }
}

bool suf_ble_hogp_rx_l2cap(
    suf_ble_hogp_t *ble,
    uint16_t cid,
    const uint8_t *pdu,
    size_t len,
    uint32_t now_ms) {
    if (ble == NULL || pdu == NULL || len == 0u) {
        return false;
    }
    switch (cid) {
    case SUF_BLE_CID_ATT:
        return handle_att_pdu(ble, pdu, len, now_ms);
    case SUF_BLE_CID_SIGNAL:
        return (pdu[0] == SUF_L2CAP_SIG_CONN_PARAM_RSP && len == 6u);
    case SUF_BLE_CID_SMP:
        return handle_smp_pdu(ble, pdu, len);
    default:
        return false;
    }
}

bool suf_ble_hogp_request_conn_params(suf_ble_hogp_t *ble) {
    if (ble == NULL || !ble->connected || ble->tx == NULL) {
        return false;
    }
    uint8_t id = ble->sig_id++;
    if (ble->sig_id == 0u) {
        ble->sig_id = 1u;
    }
    uint8_t pdu[12];
    pdu[0] = SUF_L2CAP_SIG_CONN_PARAM_REQ;
    pdu[1] = id;
    suf_write_le16(pdu + 2u, 8u);
    suf_memcpy(pdu + 4u, k_ppcp_low_latency, 8u);
    return ble->tx(ble->tx_ctx, SUF_BLE_CID_SIGNAL, pdu, sizeof(pdu));
}

bool suf_ble_hogp_encode_xbox_input(const suf_input_state_t *in, uint8_t out[16]) {
    if (in == NULL || out == NULL) {
        return false;
    }
    suf_memset(out, 0u, 16u);
    suf_write_le16(out + 0u, axis_to_u16(in->lx, false));
    suf_write_le16(out + 2u, axis_to_u16(in->ly, true));
    suf_write_le16(out + 4u, axis_to_u16(in->rx, false));
    suf_write_le16(out + 6u, axis_to_u16(in->ry, true));
    suf_write_le16(out + 8u, (uint16_t)(in->lt >> 6));
    suf_write_le16(out + 10u, (uint16_t)(in->rt >> 6));

    uint8_t hat = suf_dpad_to_hat(in->buttons);
    out[12] = (hat <= 7u) ? (uint8_t)(hat + 1u) : 0u;

    uint8_t b13 = 0u;
    if (in->buttons & SUF_BTN_A)  b13 |= (1u << 0);
    if (in->buttons & SUF_BTN_B)  b13 |= (1u << 1);
    if (in->buttons & SUF_BTN_X)  b13 |= (1u << 3);
    if (in->buttons & SUF_BTN_Y)  b13 |= (1u << 4);
    if (in->buttons & SUF_BTN_L1) b13 |= (1u << 6);
    if (in->buttons & SUF_BTN_R1) b13 |= (1u << 7);

    uint8_t b14 = 0u;
    if (in->buttons & SUF_BTN_OPTIONS) b14 |= (1u << 2); /* View */
    if (in->buttons & SUF_BTN_MENU)    b14 |= (1u << 3); /* Menu */
    if (in->buttons & SUF_BTN_STADIA)  b14 |= (1u << 4); /* Guide */
    if (in->buttons & SUF_BTN_L3)      b14 |= (1u << 5);
    if (in->buttons & SUF_BTN_R3)      b14 |= (1u << 6);

    out[13] = b13;
    out[14] = b14;
    out[15] = (in->buttons & SUF_BTN_CAPTURE) ? 0x01u : 0x00u; /* Share */
    return true;
}

bool suf_ble_hogp_send_input(
    suf_ble_hogp_t *ble,
    const suf_input_state_t *input,
    uint32_t now_ms) {
    (void)now_ms;
    if (ble == NULL || input == NULL || !ble->connected ||
        (ble->input_cccd & 0x0001u) == 0u ||
        (ble->require_encryption && !ble->encrypted) ||
        ble->suspended) {
        return false;
    }

    uint8_t ntf[3u + SUF_XBOX_INPUT_LEN];
    size_t plen = 0u;
    ntf[0] = SUF_ATT_OP_HANDLE_VALUE_NTF;
    suf_write_le16(ntf + 1u, SUF_BLE_HDL_HID_IN_VAL);

    if (is_xbox(ble)) {
        if (!suf_ble_hogp_encode_xbox_input(input, ntf + 3u)) {
            return false;
        }
        plen = SUF_XBOX_INPUT_LEN;
    } else {
        uint8_t tmp[16];
        suf_profile_runtime_t rt;
        suf_memset(&rt, 0u, sizeof(rt));
        rt.battery_pct = ble->battery_pct;
        rt.bt_connected = ble->connected;
        if (suf_profile_universal_hid_ops.encode_input(input, &rt, tmp, sizeof(tmp)) != 16u) {
            return false;
        }
        suf_memcpy(ntf + 3u, tmp + 1u, SUF_UHID_INPUT_LEN);
        plen = SUF_UHID_INPUT_LEN;
    }
    suf_memcpy(ble->last_input, ntf + 3u, plen);
    return att_send(ble, ntf, 3u + plen);
}

bool suf_ble_hogp_send_battery(suf_ble_hogp_t *ble, uint8_t pct) {
    if (ble == NULL) {
        return false;
    }
    if (pct > 100u) {
        pct = 100u;
    }
    ble->battery_pct = pct;
    if (!ble->connected || (ble->battery_cccd & 0x0001u) == 0u ||
        (ble->battery_sent && pct == ble->last_sent_battery)) {
        return false;
    }
    uint8_t ntf[4];
    ntf[0] = SUF_ATT_OP_HANDLE_VALUE_NTF;
    suf_write_le16(ntf + 1u, SUF_BLE_HDL_BAS_LEVEL_VAL);
    ntf[3] = pct;
    if (!att_send(ble, ntf, sizeof(ntf))) {
        return false;
    }
    ble->last_sent_battery = pct;
    ble->battery_sent = true;
    return true;
}

size_t suf_ble_hogp_build_adv(const suf_ble_hogp_t *ble, uint8_t *out, size_t max_len) {
    if (ble == NULL || out == NULL) {
        return 0u;
    }
    if (is_xbox(ble)) {
        return suf_bt_build_xbox_ble_adv(out, max_len);
    }
    static const uint8_t k_uhid_adv[] = {
        0x02u, 0x01u, 0x06u,             /* Flags: LE General Disc + BR/EDR off */
        0x03u, 0x19u, 0xC4u, 0x03u,      /* Appearance: Gamepad (0x03C4) */
        0x03u, 0x03u, 0x12u, 0x18u       /* Complete 16-bit UUID: HID (0x1812) */
    };
    if (max_len < sizeof(k_uhid_adv)) {
        return 0u;
    }
    suf_memcpy(out, k_uhid_adv, sizeof(k_uhid_adv));
    return sizeof(k_uhid_adv);
}

size_t suf_ble_hogp_build_scan_rsp(const suf_ble_hogp_t *ble, uint8_t *out, size_t max_len) {
    if (ble == NULL || out == NULL) {
        return 0u;
    }
    if (is_xbox(ble)) {
        return suf_bt_build_xbox_ble_scan_rsp(out, max_len);
    }
    static const char k_name[] = SUF_UHID_BLE_NAME;
    size_t name_len = sizeof(k_name) - 1u;
    size_t total = 2u + name_len;
    if (max_len < total) {
        return 0u;
    }
    out[0] = (uint8_t)(1u + name_len);
    out[1] = 0x09u;
    suf_memcpy(out + 2u, k_name, name_len);
    return total;
}

void suf_ble_hogp_derive_ediv_rand(
    const uint8_t ltk[16],
    const uint8_t peer_addr[6],
    uint16_t *ediv_out,
    uint8_t rand_out[8]) {
    if (ltk == NULL || peer_addr == NULL) {
        return;
    }
    uint8_t block[16] = {
        'S', 'U', 'F', 'B', 'L', 'E', 'I', 'D',
        0u, 0u,
        peer_addr[0], peer_addr[1], peer_addr[2],
        peer_addr[3], peer_addr[4], peer_addr[5]
    };
    uint8_t out[16];
    suf_smp_e(ltk, block, out);
    if (ediv_out != NULL) {
        *ediv_out = suf_read_le16(out);
    }
    if (rand_out != NULL) {
        suf_memcpy(rand_out, out + 2u, 8u);
    }
    suf_ble_secure_zero(out, sizeof(out));
}

bool suf_ble_hogp_lookup_ltk(
    const suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT],
    const uint8_t peer_addr[6],
    uint16_t ediv,
    const uint8_t rand[8],
    uint8_t ltk_out[16]) {
    if (slots == NULL || peer_addr == NULL || rand == NULL) {
        return false;
    }
    for (uint8_t i = 0u; i < SUF_BT_SLOT_COUNT; i++) {
        if (slots[i].valid && slots[i].addr_type == 1u &&
            suf_memcmp(slots[i].bd_addr, peer_addr, 6u) == 0) {
            uint16_t exp_ediv = 0u;
            uint8_t exp_rand[8];
            suf_ble_hogp_derive_ediv_rand(slots[i].link_key, peer_addr, &exp_ediv, exp_rand);
            bool match = (ediv == exp_ediv) && suf_ble_ct_equal(rand, exp_rand, 8u);
            suf_ble_secure_zero(&exp_ediv, sizeof(exp_ediv));
            suf_ble_secure_zero(exp_rand, sizeof(exp_rand));
            if (match) {
                if (ltk_out != NULL) {
                    suf_memcpy(ltk_out, slots[i].link_key, 16u);
                }
                return true;
            }
        }
    }
    return false;
}
