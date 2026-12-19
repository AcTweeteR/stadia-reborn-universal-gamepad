/* SPDX-License-Identifier: MIT */
#pragma once

#include "../core/suf_types.h"

#define SUF_H4_EVENT 0x04u
#define SUF_H4_ACL 0x02u
#define SUF_H4_SCO 0x03u
#define SUF_H4_ISO 0x05u
#define SUF_H4_MAX_BODY 1024u

typedef struct {
    uint8_t bytes[4u + SUF_H4_MAX_BODY];
    uint16_t used;
    uint16_t total;
    uint8_t type;
    uint8_t header;
    bool fault;
} suf_h4_t;

/* The packet excludes the H4 indicator and is valid only during the callback.
 * Use one foreground owner. Callbacks must not reenter the parser. */
typedef void (*suf_h4_rx_fn)(void *, uint8_t, const uint8_t *, size_t);

void suf_h4_reset(suf_h4_t *rx);
bool suf_h4_feed(suf_h4_t *rx, const uint8_t *bytes, size_t len,
                 suf_h4_rx_fn packet, void *ctx);
