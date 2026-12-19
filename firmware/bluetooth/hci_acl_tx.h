/* SPDX-License-Identifier: MIT */
#pragma once

#include "hci_acl.h"

#define SUF_ACL_TX_QUEUE_DEPTH 4u

typedef int (*suf_acl_frame_fn)(void *, const uint8_t *, size_t);
typedef struct {
    uint8_t pdu[4u + SUF_HCI_ACL_SDU_MAX];
    uint16_t length, offset;
} suf_acl_tx_entry_t;

typedef struct {
    suf_acl_tx_entry_t queue[SUF_ACL_TX_QUEUE_DEPTH];
    suf_acl_frame_fn send;
    void *context;
    uint16_t handle, controller_mtu, credit_limit, outstanding;
    uint8_t head, count;
    bool connected, fault;
} suf_acl_tx_t;

/* Single Classic link and foreground owner. send returns zero only after the
 * entire H4 frame has been written. The callback must not reenter this queue. */
bool suf_acl_tx_init(suf_acl_tx_t *, uint16_t handle, uint16_t mtu,
                     uint16_t credits, suf_acl_frame_fn, void *);
void suf_acl_tx_disconnect(suf_acl_tx_t *);
bool suf_acl_tx_enqueue(void *, uint16_t cid, const uint8_t *, size_t);
/* 1 = fragment written, 0 = idle / out of credits, -1 = link fault. */
int suf_acl_tx_pump(suf_acl_tx_t *);
/* An HCI event, without the H4 indicator. Unrelated handles do not refund. */
bool suf_acl_tx_event(suf_acl_tx_t *, const uint8_t *, size_t);
