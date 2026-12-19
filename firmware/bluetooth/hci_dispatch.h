/* SPDX-License-Identifier: MIT */
#ifndef SUF_HCI_DISPATCH_H
#define SUF_HCI_DISPATCH_H

#include "bt_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SUF_HCI_CMD_QUEUE_DEPTH   8u
#define SUF_HCI_CMD_MAX_PARAM     48u
#define SUF_HCI_DEFAULT_TIMEOUT   1000u
#define SUF_HCI_LOCAL_NAME_MAX    32u
#define SUF_HCI_ADV_MAX_LEN       31u

typedef enum {
    SUF_HCI_LINK_NONE = 0,
    SUF_HCI_LINK_CLASSIC = 1,
    SUF_HCI_LINK_BLE = 2
} suf_hci_link_type_t;

typedef enum {
    SUF_HCI_CFG_IDLE = 0,
    SUF_HCI_CFG_RUNNING = 1,
    SUF_HCI_CFG_READY = 2,
    SUF_HCI_CFG_FAILED = 3
} suf_hci_cfg_state_t;

typedef enum {
    SUF_HCI_FAULT_NONE = 0,
    SUF_HCI_FAULT_TX = 1,
    SUF_HCI_FAULT_TIMEOUT = 2,
    SUF_HCI_FAULT_HW_ERROR = 3,
    SUF_HCI_FAULT_CMD_STATUS = 4,
    SUF_HCI_FAULT_CONFIG = 5,
    SUF_HCI_FAULT_NOCP = 6,
    SUF_HCI_FAULT_QUEUE_FULL = 7
} suf_hci_fault_reason_t;

typedef struct {
    uint16_t opcode;
    uint8_t param_len;
    uint8_t params[SUF_HCI_CMD_MAX_PARAM];
} suf_hci_cmd_entry_t;

typedef struct {
    void (*on_classic_connected)(void *ctx, uint16_t handle, const uint8_t bd_addr[6]);
    void (*on_le_connected)(void *ctx, uint16_t handle, uint8_t addr_type, const uint8_t bd_addr[6]);
    void (*on_disconnected)(void *ctx, uint16_t handle, uint8_t reason);
    void (*on_security_change)(void *ctx, uint16_t handle, bool authenticated, bool encrypted);
    void (*on_hw_error)(void *ctx, uint8_t code);
    void (*on_slot_updated)(void *ctx, uint8_t slot_idx);
    bool (*on_num_completed)(void *ctx, const uint8_t *event, size_t len);
} suf_hci_dispatch_cb_t;

typedef struct {
    suf_bt_uart_tx_fn tx;
    void *tx_ctx;
    suf_bt_host_slot_t *slots;
    uint8_t *active_slot;
    const suf_hci_dispatch_cb_t *cb;
    void *cb_ctx;

    uint8_t cfg_state;
    uint8_t cfg_step;
    bool ble_mode;
    uint8_t adv_len;
    uint8_t scan_rsp_len;
    char local_name[SUF_HCI_LOCAL_NAME_MAX];
    uint8_t adv_data[SUF_HCI_ADV_MAX_LEN];
    uint8_t scan_rsp[SUF_HCI_ADV_MAX_LEN];

    uint8_t bd_addr[6];
    uint8_t local_features[8];
    uint16_t classic_acl_mtu;
    uint16_t classic_acl_credits;
    uint16_t le_acl_mtu;
    uint16_t le_acl_credits;

    uint8_t link_type;
    uint8_t peer_addr_type;
    uint16_t link_handle;
    uint8_t peer_addr[6];
    bool authenticated;
    bool encrypted;

    uint8_t cmd_credits;
    bool awaiting;
    uint16_t pending_opcode;
    uint32_t cmd_sent_ms;
    uint32_t cmd_timeout_ms;

    uint8_t controller_error_code;
    uint8_t last_hci_status;
    uint8_t q_head;
    uint8_t q_count;
    bool fault;
    uint8_t fault_reason;
    uint32_t unknown_event_count;

    suf_hci_cmd_entry_t cmd_queue[SUF_HCI_CMD_QUEUE_DEPTH];
} suf_hci_dispatch_t;

void suf_hci_dispatch_init(
    suf_hci_dispatch_t *d,
    suf_bt_uart_tx_fn tx,
    void *tx_ctx,
    suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT],
    uint8_t *active_slot,
    const suf_hci_dispatch_cb_t *cb,
    void *cb_ctx);

void suf_hci_dispatch_reset_session(suf_hci_dispatch_t *d);

void suf_hci_dispatch_configure_identity(
    suf_hci_dispatch_t *d,
    bool ble_mode,
    const char *local_name,
    const uint8_t *adv_data,
    uint8_t adv_len,
    const uint8_t *scan_rsp,
    uint8_t scan_rsp_len);

bool suf_hci_dispatch_start_config(suf_hci_dispatch_t *d, uint32_t now_ms);
bool suf_hci_dispatch_enqueue(
    suf_hci_dispatch_t *d,
    uint16_t opcode,
    const uint8_t *params,
    uint8_t len);
bool suf_hci_dispatch_tick(suf_hci_dispatch_t *d, uint32_t now_ms);
/* event excludes the H4 packet indicator byte (starts at event code). */
bool suf_hci_dispatch_event(
    suf_hci_dispatch_t *d,
    const uint8_t *event,
    size_t len,
    uint32_t now_ms);

bool suf_hci_dispatch_page_peer(suf_hci_dispatch_t *d, const uint8_t bd_addr[6]);
bool suf_hci_dispatch_disconnect(suf_hci_dispatch_t *d, uint8_t reason);
bool suf_hci_dispatch_set_adv_enable(suf_hci_dispatch_t *d, bool enable);
bool suf_hci_dispatch_set_scan_enable(suf_hci_dispatch_t *d, uint8_t enable_mask);
bool suf_hci_dispatch_reply_ltk(suf_hci_dispatch_t *d, bool found, const uint8_t ltk[16]);

#ifdef __cplusplus
}
#endif

#endif /* SUF_HCI_DISPATCH_H */
