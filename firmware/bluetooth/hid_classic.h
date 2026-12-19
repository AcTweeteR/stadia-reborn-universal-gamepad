/* SPDX-License-Identifier: MIT */
#ifndef SUF_HID_CLASSIC_H
#define SUF_HID_CLASSIC_H

#include "../core/suf_types.h"
#include "../haptics/haptics.h"
#include "../profiles/profile.h"
#include "l2cap_classic.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    suf_profile_id_t profile;
    suf_profile_runtime_t *rt;
    suf_haptics_ctx_t *haptics;
    uint8_t protocol_mode;     /* 1 = Report (default), 0 = Boot */
    bool suspended;
    bool unplug_requested;
    bool subcmd_pending;
    uint8_t subcmd_resp[50];   /* [0xA1, 0x21, 48-byte Switch Pro BT payload] */
    uint32_t tx_input_count;
    uint32_t rx_output_count;
    uint32_t tx_drop_count;
    suf_led_cue_t last_led_cue;
} suf_hid_classic_t;

void suf_hid_classic_init(
    suf_hid_classic_t *hid,
    suf_profile_id_t profile,
    suf_profile_runtime_t *rt,
    suf_haptics_ctx_t *haptics);

void suf_hid_classic_reset_link(suf_hid_classic_t *hid);

bool suf_hid_classic_on_control(
    suf_hid_classic_t *hid,
    const uint8_t *pdu,
    size_t len,
    uint16_t peer_ctrl_cid,
    uint16_t peer_ctrl_mtu,
    suf_classic_tx_fn tx,
    void *tx_ctx,
    const suf_input_state_t *input,
    uint32_t now_ms);

bool suf_hid_classic_on_interrupt(
    suf_hid_classic_t *hid,
    const uint8_t *pdu,
    size_t len,
    const suf_input_state_t *input,
    uint32_t now_ms);

bool suf_hid_classic_pump(
    suf_hid_classic_t *hid,
    uint16_t peer_intr_cid,
    uint16_t peer_intr_mtu,
    suf_classic_tx_fn tx,
    void *tx_ctx);

bool suf_hid_classic_send_input(
    suf_hid_classic_t *hid,
    const suf_input_state_t *input,
    uint16_t peer_intr_cid,
    uint16_t peer_intr_mtu,
    suf_classic_tx_fn tx,
    void *tx_ctx);

#ifdef __cplusplus
}
#endif

#endif /* SUF_HID_CLASSIC_H */
