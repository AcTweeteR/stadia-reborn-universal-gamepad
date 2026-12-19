/* SPDX-License-Identifier: MIT */
#include "hci_h4.h"

void suf_h4_reset(suf_h4_t *rx) {
    rx->used = 0;
    rx->total = 0;
    rx->type = 0;
    rx->header = 0;
    rx->fault = false;
}

static uint8_t header_size(uint8_t type) {
    switch (type) {
    case SUF_H4_ACL: case SUF_H4_ISO: return 4;
    case SUF_H4_SCO: return 3;
    case SUF_H4_EVENT: return 2;
    default: return 0;
    }
}

static uint16_t body_size(const suf_h4_t *rx) {
    switch (rx->type) {
    case SUF_H4_EVENT: return rx->bytes[1];
    case SUF_H4_SCO: return rx->bytes[2];
    case SUF_H4_ISO: return suf_read_le16(rx->bytes + 2) & 0x3fffu;
    default: return suf_read_le16(rx->bytes + 2);
    }
}

bool suf_h4_feed(suf_h4_t *rx, const uint8_t *bytes, size_t len,
                 suf_h4_rx_fn packet, void *ctx) {
    if (rx == NULL || rx->fault || (len && bytes == NULL)) return false;
    for (size_t i = 0; i < len; ++i) {
        const uint8_t byte = bytes[i];
        if (!rx->type) {
            rx->type = byte;
            rx->header = header_size(byte);
            if (!rx->header) {
                rx->fault = true;
                return false;
            }
            continue;
        }
        rx->bytes[rx->used++] = byte;
        if (rx->used == rx->header) {
            uint16_t body = body_size(rx);
            if (body > SUF_H4_MAX_BODY) {
                rx->fault = true;
                return false;
            }
            rx->total = (uint16_t)(rx->header + body);
        }
        if (rx->total && rx->used == rx->total) {
            if (packet) packet(ctx, rx->type, rx->bytes, rx->used);
            suf_h4_reset(rx);
        }
    }
    return true;
}
