/* SPDX-License-Identifier: MIT */
#ifndef SUF_BT_PROTOCOL_H
#define SUF_BT_PROTOCOL_H

#include "../core/suf_types.h"
#include "../settings/settings.h"

#ifdef __cplusplus
extern "C" {
#endif

/* BCM43458F patchram opcodes. */
#define SUF_HCI_OP_DOWNLOAD_MINIDRIVER 0xFC2Eu
#define SUF_HCI_OP_WRITE_RAM           0xFC4Cu
#define SUF_HCI_OP_LAUNCH_RAM          0xFC4Eu

/* Standard Bluetooth SIG HCI opcodes (Vol 4 Part E). */
#define SUF_HCI_OP_CREATE_CONN         0x0405u
#define SUF_HCI_OP_DISCONNECT          0x0406u
#define SUF_HCI_OP_ACCEPT_CONN_REQ     0x0409u
#define SUF_HCI_OP_LINK_KEY_RPLY       0x040Bu
#define SUF_HCI_OP_LINK_KEY_NEG_RPLY   0x040Cu
#define SUF_HCI_OP_AUTH_REQUESTED      0x0411u
#define SUF_HCI_OP_SET_CONN_ENCRYPT    0x0413u
#define SUF_HCI_OP_IO_CAP_RPLY         0x042Bu
#define SUF_HCI_OP_USER_CONFIRM_RPLY   0x042Cu
#define SUF_HCI_OP_WRITE_DEF_LINK_POL  0x080Fu
#define SUF_HCI_OP_SET_EVENT_MASK      0x0C01u
#define SUF_HCI_OP_RESET               0x0C03u
#define SUF_HCI_OP_WRITE_LOCAL_NAME    0x0C13u
#define SUF_HCI_OP_WRITE_SCAN_ENABLE   0x0C1Au
#define SUF_HCI_OP_WRITE_AUTH_ENABLE   0x0C20u
#define SUF_HCI_OP_WRITE_CLASS_OF_DEV  0x0C24u
#define SUF_HCI_OP_WRITE_SSP_MODE      0x0C56u
#define SUF_HCI_OP_WRITE_LE_HOST_SUPP  0x0C6Du
#define SUF_HCI_OP_READ_LOCAL_FEATURES 0x1003u
#define SUF_HCI_OP_READ_BUFFER_SIZE    0x1005u
#define SUF_HCI_OP_READ_BD_ADDR        0x1009u
#define SUF_HCI_OP_LE_SET_EVENT_MASK   0x2001u
#define SUF_HCI_OP_LE_READ_BUFFER_SIZE 0x2002u
#define SUF_HCI_OP_LE_SET_ADV_PARAMS   0x2006u
#define SUF_HCI_OP_LE_SET_ADV_DATA     0x2008u
#define SUF_HCI_OP_LE_SET_SCAN_RSP     0x2009u
#define SUF_HCI_OP_LE_SET_ADV_ENABLE   0x200Au
#define SUF_HCI_OP_LE_LTK_RPLY         0x201Au
#define SUF_HCI_OP_LE_LTK_NEG_RPLY     0x201Bu

/* Switch 2 Classic BT parameters. */
#define SUF_SWITCH2_LINK_POLICY        0x0005u /* Role Switch + Sniff */
#define SUF_SWITCH2_AUTH_GEN_BOND      0x04u   /* General Bonding */

/* BLE HOGP Xbox Series (045E:0B13) / Samsung Tizen constants. */
#define SUF_XBOX_BLE_VID               0x045Eu
#define SUF_XBOX_BLE_PID               0x0B13u
#define SUF_XBOX_BLE_NAME              "Xbox Wireless Controller"
#define SUF_XBOX_DIS_MANUFACTURER      "Microsoft"
#define SUF_XBOX_DIS_MODEL             "1914"
#define SUF_GATT_UUID_HID_CTRL_PT      0x2A4Cu
#define SUF_GATT_UUID_PROTOCOL_MODE    0x2A4Eu
#define SUF_GATT_PROP_WRITE_NO_RSP     0x04u

/* UART TX callback (LPUART3 on RT1061, mock buffer in host unit tests). */
typedef int (*suf_bt_uart_tx_fn)(void *ctx, const uint8_t *data, size_t len);

typedef enum {
    SUF_HCD_STAGE_INIT = 0,
    SUF_HCD_STAGE_MINIDRIVER = 1,
    SUF_HCD_STAGE_WRITING = 2,
    SUF_HCD_STAGE_LAUNCHED = 3,
    SUF_HCD_STAGE_ERROR = 4
} suf_hcd_stage_t;

typedef struct {
    const uint8_t *data;
    size_t size;
    size_t offset;
    suf_hcd_stage_t stage;
    uint16_t cmd_count;
} suf_hcd_iter_t;

typedef struct {
    uint16_t opcode;
    uint8_t param_len;
    const uint8_t *params;
} suf_hcd_cmd_t;

void suf_hcd_iter_init(suf_hcd_iter_t *it, const uint8_t *blob, size_t size);
/* Returns 1 when next valid HCI command is produced, 0 at clean end, -1 on error. */
int suf_hcd_iter_next(suf_hcd_iter_t *it, suf_hcd_cmd_t *out);

/* Sends an HCI command packet (type 0x01 + opcode LE16 + len + payload). */
int suf_bt_send_hci_cmd(
    suf_bt_uart_tx_fn tx, void *tx_ctx,
    uint16_t opcode, const uint8_t *params, uint8_t param_len);

/* Builds Switch 2 Write Default Link Policy (0x080F = 0x0005) packet. */
size_t suf_bt_build_switch2_link_policy(uint8_t *out, size_t max_len);

/* Classic BT SDP records and macOS-safe paginated responder (ContinuationState). */
const uint8_t *suf_bt_sdp_record_switch_pro(size_t *len_out);
const uint8_t *suf_bt_sdp_record_universal_hid(size_t *len_out);

/* Returns bytes written to out. Handles 2-byte big-endian ContinuationState offset. */
size_t suf_bt_sdp_paginate(
    const uint8_t *record, size_t record_len,
    uint16_t offset, uint16_t max_chunk,
    uint8_t *out, size_t out_max,
    uint8_t *cont_state_out, uint8_t *cont_len_out);

/* BLE HOGP Xbox Series advertising (with Samsung Tizen MS MSD) & scan response (<=31 B). */
size_t suf_bt_build_xbox_ble_adv(uint8_t *out, size_t max_len);
size_t suf_bt_build_xbox_ble_scan_rsp(uint8_t *out, size_t max_len);
uint8_t suf_bt_xbox_gatt_char_props(uint16_t uuid16);

/* 4-slot Link Key / host switcher backed by suf_bt_host_slot_t array. */
bool suf_bt_slot_save(
    suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT],
    uint8_t slot_idx,
    uint8_t addr_type,
    const uint8_t bd_addr[6],
    const uint8_t link_key[16],
    suf_profile_id_t profile);
bool suf_bt_slot_switch(
    const suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT],
    uint8_t *active_slot,
    uint8_t target_slot,
    suf_bt_host_slot_t *out);
void suf_bt_slot_clear(suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT], uint8_t slot_idx);
int suf_bt_slot_find_by_addr(
    const suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT],
    uint8_t addr_type,
    const uint8_t bd_addr[6]);
void suf_bt_slot_clear_all(suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT]);

#ifdef __cplusplus
}
#endif

#endif /* SUF_BT_PROTOCOL_H */
