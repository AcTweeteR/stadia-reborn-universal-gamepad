/* SPDX-License-Identifier: MIT */
#pragma once

#include "../core/suf_types.h"

#define SUF_CLASSIC_SIGNAL_CID 1u
#define SUF_CLASSIC_SDP_PSM 1u
#define SUF_CLASSIC_HID_CONTROL_PSM 0x11u
#define SUF_CLASSIC_HID_INTERRUPT_PSM 0x13u

typedef bool (*suf_classic_tx_fn)(void *, uint16_t, const uint8_t *, size_t);

typedef struct {
    uint32_t started;
    uint16_t peer, mtu;
    uint8_t pending, request_id;
    bool local_ok, peer_ok, closing, outgoing;
} suf_classic_channel_t;

typedef struct {
    suf_classic_channel_t channels[3];
    suf_classic_tx_fn tx;
    void *ctx;
    uint8_t last_id;
    bool authorized, fault;
} suf_classic_link_t;

/* A single foreground owner. TX must copy the complete PDU before return. */
void suf_classic_link_init(suf_classic_link_t *, suf_classic_tx_fn, void *);
/* Authorize HID only after the external link security policy grants it. */
void suf_classic_set_hid_authorized(suf_classic_link_t *, bool);
bool suf_classic_signal(suf_classic_link_t *, const uint8_t *, size_t, uint32_t);
bool suf_classic_tick(suf_classic_link_t *, uint32_t);
bool suf_classic_connect(suf_classic_link_t *, uint16_t psm, uint32_t now);
bool suf_classic_disconnect(suf_classic_link_t *, uint16_t, uint32_t);
bool suf_classic_channel(const suf_classic_link_t *, uint16_t, uint16_t *, uint16_t *, uint16_t *);
