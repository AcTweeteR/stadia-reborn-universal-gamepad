/* SPDX-License-Identifier: MIT */
#pragma once

#include "../core/suf_types.h"

#define SUF_HCI_ACL_SDU_MAX 700u

typedef struct {
    uint8_t bytes[SUF_HCI_ACL_SDU_MAX];
    uint16_t handle;
    uint16_t expected;
    uint16_t collected;
    uint16_t cid;
    bool connected;
} suf_hci_acl_t;

/* A single point-to-point link, selected by the host upon connection.
 * Call on every connection and disconnect, including reuse of a handle. */
void suf_hci_acl_link(suf_hci_acl_t *, bool connected, uint16_t handle);

typedef enum {
    SUF_HCI_ACL_MALFORMED,
    SUF_HCI_ACL_IGNORED,
    SUF_HCI_ACL_PENDING,
    SUF_HCI_ACL_DELIVERED
} suf_hci_acl_result_t;

typedef void (*suf_hci_sdu_fn)(void *, uint16_t cid, const uint8_t *, size_t);

/* Input excludes the H4 indicator and includes the four-byte HCI ACL header.
 * Complete SDUs are borrowed for the synchronous callback. */
suf_hci_acl_result_t suf_hci_acl_receive(suf_hci_acl_t *, const uint8_t *, size_t,
                                         suf_hci_sdu_fn, void *);
