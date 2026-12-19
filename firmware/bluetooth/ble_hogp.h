/* SPDX-License-Identifier: MIT */
#ifndef SUF_BLE_HOGP_H
#define SUF_BLE_HOGP_H

#include "../core/suf_types.h"
#include "../haptics/haptics.h"
#include "../settings/settings.h"
#include "ble_crypto.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Fixed BLE L2CAP CIDs. */
#define SUF_BLE_CID_ATT                 0x0004u
#define SUF_BLE_CID_SIGNAL              0x0005u
#define SUF_BLE_CID_SMP                 0x0006u

#define SUF_BLE_ATT_DEFAULT_MTU         23u
#define SUF_BLE_ATT_MAX_MTU             247u

/* Explicit GATT attribute handles. */
#define SUF_BLE_HDL_GAP_SVC             0x0001u
#define SUF_BLE_HDL_GAP_NAME_VAL        0x0003u
#define SUF_BLE_HDL_GAP_APPEAR_VAL      0x0005u
#define SUF_BLE_HDL_GAP_PPCP_VAL        0x0007u

#define SUF_BLE_HDL_GATT_SVC            0x0008u
#define SUF_BLE_HDL_GATT_SC_VAL         0x000Au
#define SUF_BLE_HDL_GATT_SC_CCCD        0x000Bu

#define SUF_BLE_HDL_DIS_SVC             0x000Cu
#define SUF_BLE_HDL_DIS_MFG_VAL         0x000Eu
#define SUF_BLE_HDL_DIS_MODEL_VAL       0x0010u
#define SUF_BLE_HDL_DIS_PNP_VAL         0x0012u

#define SUF_BLE_HDL_BAS_SVC             0x0013u
#define SUF_BLE_HDL_BAS_LEVEL_VAL       0x0015u
#define SUF_BLE_HDL_BAS_LEVEL_CCCD      0x0016u

#define SUF_BLE_HDL_HID_SVC             0x0017u
#define SUF_BLE_HDL_HID_PROTO_DECL      0x0018u
#define SUF_BLE_HDL_HID_PROTO_VAL       0x0019u
#define SUF_BLE_HDL_HID_INFO_VAL        0x001Bu
#define SUF_BLE_HDL_HID_CTRL_DECL       0x001Cu
#define SUF_BLE_HDL_HID_CTRL_VAL        0x001Du
#define SUF_BLE_HDL_HID_MAP_VAL         0x001Fu
#define SUF_BLE_HDL_HID_IN_VAL          0x0021u
#define SUF_BLE_HDL_HID_IN_CCCD         0x0022u
#define SUF_BLE_HDL_HID_IN_REF          0x0023u
#define SUF_BLE_HDL_HID_OUT_VAL         0x0025u
#define SUF_BLE_HDL_HID_OUT_REF         0x0026u
#define SUF_BLE_HDL_LAST                0x0026u

/* ATT error codes. */
#define SUF_ATT_ERR_INVALID_HANDLE      0x01u
#define SUF_ATT_ERR_READ_NOT_PERM       0x02u
#define SUF_ATT_ERR_WRITE_NOT_PERM      0x03u
#define SUF_ATT_ERR_REQ_NOT_SUPPORTED   0x06u
#define SUF_ATT_ERR_INVALID_OFFSET      0x07u
#define SUF_ATT_ERR_ATTR_NOT_FOUND      0x0Au
#define SUF_ATT_ERR_UNSUPPORTED_GROUP   0x0Eu
#define SUF_ATT_ERR_INSUFF_ENCRYPTION   0x0Fu
#define SUF_ATT_ERR_INVALID_ATTR_LEN    0x0Du

/* SMP opcodes & error codes. */
#define SUF_SMP_PAIRING_REQ             0x01u
#define SUF_SMP_PAIRING_RSP             0x02u
#define SUF_SMP_PAIRING_CONFIRM         0x03u
#define SUF_SMP_PAIRING_RANDOM          0x04u
#define SUF_SMP_PAIRING_FAILED          0x05u
#define SUF_SMP_ENCRYPTION_INFO         0x06u
#define SUF_SMP_MASTER_IDENT            0x07u

#define SUF_SMP_ERR_CONFIRM_FAILED      0x04u
#define SUF_SMP_ERR_NOT_SUPPORTED       0x05u
#define SUF_SMP_ERR_ENC_KEY_SIZE        0x06u
#define SUF_SMP_ERR_UNSPECIFIED         0x08u
#define SUF_SMP_ERR_INVALID_PARAMS      0x0Au

/* TX callback signature matches suf_classic_tx_fn. */
typedef bool (*suf_ble_tx_fn)(void *ctx, uint16_t cid, const uint8_t *pdu, size_t len);

/* Notifies platform HCI layer that Legacy Pairing STK (LSB-first) is ready. */
typedef void (*suf_ble_stk_fn)(void *ctx, const uint8_t stk_le[16]);

typedef enum {
    SUF_SMP_IDLE = 0,
    SUF_SMP_WAIT_CONFIRM = 1,
    SUF_SMP_WAIT_RANDOM = 2,
    SUF_SMP_WAIT_ENCRYPT = 3,
    SUF_SMP_BONDED = 4
} suf_smp_state_t;

typedef struct {
    suf_ble_tx_fn tx;
    void *tx_ctx;
    suf_ble_entropy_fn entropy_cb;
    void *entropy_ctx;
    suf_ble_stk_fn on_stk_ready;
    void *on_stk_ctx;
    suf_haptics_ctx_t *haptics;
    suf_bt_host_slot_t *slots;

    uint8_t local_addr[6];
    uint8_t peer_addr[6];
    uint8_t local_addr_type;
    uint8_t peer_addr_type;

    uint8_t profile;             /* SUF_PROFILE_XINPUT or Universal HID fallback. */
    uint8_t bond_slot;           /* 0..SUF_BT_SLOT_COUNT-1 */
    uint8_t protocol_mode;       /* 0=Boot, 1=Report (default). */
    uint8_t battery_pct;
    uint8_t last_sent_battery;
    uint8_t sig_id;
    uint8_t smp_state;

    bool connected;
    bool encrypted;
    bool suspended;
    bool require_encryption;
    bool battery_sent;

    uint16_t mtu;
    uint16_t svc_changed_cccd;
    uint16_t battery_cccd;
    uint16_t input_cccd;

    uint8_t last_input[16];
    uint8_t last_output[8];
    uint8_t preq[7];
    uint8_t pres[7];
    uint8_t peer_confirm[16];
    uint8_t smp_rand[16];
} suf_ble_hogp_t;

void suf_ble_hogp_init(
    suf_ble_hogp_t *ble,
    suf_profile_id_t profile,
    suf_ble_tx_fn tx,
    void *tx_ctx,
    suf_haptics_ctx_t *haptics,
    suf_bt_host_slot_t *slots,
    uint8_t bond_slot);

void suf_ble_hogp_set_entropy(suf_ble_hogp_t *ble, suf_ble_entropy_fn cb, void *ctx);
void suf_ble_hogp_set_stk_callback(suf_ble_hogp_t *ble, suf_ble_stk_fn cb, void *ctx);
void suf_ble_hogp_set_local_addr(suf_ble_hogp_t *ble, uint8_t addr_type, const uint8_t addr[6]);
void suf_ble_hogp_set_require_encryption(suf_ble_hogp_t *ble, bool required);

void suf_ble_hogp_on_connect(
    suf_ble_hogp_t *ble,
    uint8_t peer_addr_type,
    const uint8_t peer_addr[6]);
void suf_ble_hogp_on_disconnect(suf_ble_hogp_t *ble);
void suf_ble_hogp_on_encryption_change(suf_ble_hogp_t *ble, bool encrypted);

/* Fixed-CID L2CAP RX router (CID 0x0004 ATT, 0x0005 Signal, 0x0006 SMP). */
bool suf_ble_hogp_rx_l2cap(
    suf_ble_hogp_t *ble,
    uint16_t cid,
    const uint8_t *pdu,
    size_t len,
    uint32_t now_ms);

/* Sends LE L2CAP Connection Parameter Update Request (7.5..11.25 ms, lat=0, to=400). */
bool suf_ble_hogp_request_conn_params(suf_ble_hogp_t *ble);

/* Notification senders. */
bool suf_ble_hogp_send_input(
    suf_ble_hogp_t *ble,
    const suf_input_state_t *input,
    uint32_t now_ms);
bool suf_ble_hogp_send_battery(suf_ble_hogp_t *ble, uint8_t pct);

/* Encodes 16-byte Xbox Series BLE input report payload (excludes Report ID 0x01). */
bool suf_ble_hogp_encode_xbox_input(const suf_input_state_t *in, uint8_t out[16]);

/* Advertising / scan response builders for the configured profile (<=31 B). */
size_t suf_ble_hogp_build_adv(const suf_ble_hogp_t *ble, uint8_t *out, size_t max_len);
size_t suf_ble_hogp_build_scan_rsp(const suf_ble_hogp_t *ble, uint8_t *out, size_t max_len);

/* Accessors for Report Map verification / host integration. */
const uint8_t *suf_ble_hogp_report_map(suf_profile_id_t profile, size_t *len_out);

/* Derives deterministic BLE EDIV/Rand from LTK and peer address (no extra flash fields). */
void suf_ble_hogp_derive_ediv_rand(
    const uint8_t ltk[16],
    const uint8_t peer_addr[6],
    uint16_t *ediv_out,
    uint8_t rand_out[8]);

/* Looks up a bonded BLE LTK (addr_type == 1) matching peer_addr and derived (EDIV, Rand). */
bool suf_ble_hogp_lookup_ltk(
    const suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT],
    const uint8_t peer_addr[6],
    uint16_t ediv,
    const uint8_t rand[8],
    uint8_t ltk_out[16]);

#ifdef __cplusplus
}
#endif

#endif /* SUF_BLE_HOGP_H */
