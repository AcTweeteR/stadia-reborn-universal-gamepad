/* SPDX-License-Identifier: MIT */
#ifndef SUF_BT_RUNTIME_H
#define SUF_BT_RUNTIME_H

#include "../core/suf_types.h"
#include "../haptics/haptics.h"
#include "../profiles/profile.h"
#include "../settings/settings.h"
#include "ble_hogp.h"
#include "bt_protocol.h"
#include "hci_acl.h"
#include "hci_acl_tx.h"
#include "hci_boot.h"
#include "hci_dispatch.h"
#include "hci_h4.h"
#include "hid_classic.h"
#include "l2cap_classic.h"
#include "sdp_classic.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SUF_BT_STATE_DISABLED = 0,
    SUF_BT_STATE_NO_HCD = 1,
    SUF_BT_STATE_BOOTING = 2,
    SUF_BT_STATE_CONFIGURING = 3,
    SUF_BT_STATE_READY = 4,
    SUF_BT_STATE_CONNECTING = 5,
    SUF_BT_STATE_CONNECTED = 6,
    SUF_BT_STATE_SUSPENDED = 7,
    SUF_BT_STATE_FAULT = 8
} suf_bt_state_t;

typedef enum {
    SUF_BT_MODE_CLASSIC = 0,
    SUF_BT_MODE_BLE = 1
} suf_bt_mode_t;

typedef enum {
    SUF_BT_ERR_NONE = 0,
    SUF_BT_ERR_HCD = 1,
    SUF_BT_ERR_RESET = 2,
    SUF_BT_ERR_UART_INIT = 3,
    SUF_BT_ERR_UART_RX = 4,
    SUF_BT_ERR_UART_TX = 5,
    SUF_BT_ERR_H4_FRAME = 6,
    SUF_BT_ERR_BOOT = 7,
    SUF_BT_ERR_CONFIG = 8,
    SUF_BT_ERR_HW_ERROR = 9,
    SUF_BT_ERR_HCI_FAULT = 10,
    SUF_BT_ERR_L2CAP = 11,
    SUF_BT_ERR_ACL_TX = 12
} suf_bt_error_t;

typedef struct {
    void *ctx;
    bool (*uart_init)(void *ctx, uint32_t baud);
    int (*uart_rx)(void *ctx, uint8_t *buf, size_t cap, size_t *got);
    int (*uart_tx)(void *ctx, const uint8_t *buf, size_t len);
    bool (*reset_radio)(void *ctx);
    void (*power_off_radio)(void *ctx);
    bool (*get_hcd)(void *ctx, const uint8_t **blob_out, size_t *size_out);
    bool (*get_entropy)(void *ctx, uint8_t *out, size_t len);
} suf_bt_transport_ops_t;

typedef struct {
    const suf_bt_transport_ops_t *ops;
    suf_bt_host_slot_t *slots;
    uint8_t *active_slot_ptr;
    suf_profile_runtime_t *profile_rt;
    suf_haptics_ctx_t *haptics;

    suf_bt_state_t state;
    suf_bt_mode_t mode;
    suf_profile_id_t active_profile;
    suf_profile_id_t effective_profile;

    uint8_t active_slot;
    uint8_t pending_switch_slot; /* 0..SUF_BT_SLOT_COUNT-1, or 0xFF when none */
    uint8_t last_error;
    uint8_t last_disconnect_reason;
    uint8_t hw_error_code;
    bool stk_valid;
    bool sleep_pending;
    bool slots_dirty;
    uint8_t pending_stk[16];

    uint32_t now_ms;
    uint32_t fault_count;
    uint32_t acl_rx_drop_count;

    suf_input_state_t last_input;
    suf_h4_t h4;
    suf_hci_boot_t boot;
    suf_hci_dispatch_t hci;
    suf_hci_acl_t acl_rx;
    suf_acl_tx_t acl_tx;
    suf_classic_link_t l2cap;
    suf_hid_classic_t hid_classic;
    suf_ble_hogp_t ble;
} suf_bt_runtime_t;

void suf_bt_runtime_init(
    suf_bt_runtime_t *rt,
    const suf_bt_transport_ops_t *ops,
    suf_bt_mode_t mode,
    suf_profile_id_t active_profile,
    suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT],
    uint8_t *active_slot_ptr,
    suf_profile_runtime_t *profile_rt,
    suf_haptics_ctx_t *haptics);

bool suf_bt_runtime_start(suf_bt_runtime_t *rt, uint32_t now_ms);
void suf_bt_runtime_stop(suf_bt_runtime_t *rt, uint32_t now_ms);
void suf_bt_runtime_tick(suf_bt_runtime_t *rt, uint32_t now_ms);

bool suf_bt_runtime_send_input(
    suf_bt_runtime_t *rt,
    const suf_input_state_t *input,
    uint32_t now_ms);
bool suf_bt_runtime_send_battery(suf_bt_runtime_t *rt, uint8_t pct);

bool suf_bt_runtime_switch_slot(
    suf_bt_runtime_t *rt,
    uint8_t target_slot,
    uint32_t now_ms);
bool suf_bt_runtime_clear_slot(suf_bt_runtime_t *rt, uint8_t slot_idx);
void suf_bt_runtime_clear_all_slots(suf_bt_runtime_t *rt);
uint8_t suf_bt_runtime_slot_valid_mask(const suf_bt_runtime_t *rt);

bool suf_bt_runtime_reconnect(suf_bt_runtime_t *rt, uint32_t now_ms);
void suf_bt_runtime_disconnect(suf_bt_runtime_t *rt, uint32_t now_ms);
void suf_bt_runtime_prepare_sleep(suf_bt_runtime_t *rt, uint32_t now_ms);
void suf_bt_runtime_resume(suf_bt_runtime_t *rt, uint32_t now_ms);

#ifdef __cplusplus
}
#endif

#endif /* SUF_BT_RUNTIME_H */
