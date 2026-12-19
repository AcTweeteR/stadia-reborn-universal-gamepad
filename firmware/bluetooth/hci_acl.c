/* SPDX-License-Identifier: MIT
 * Adapted from bt_handle_acl in stadia-controller-re, revision
 * 94a19710032d820ab80d636a974c0f32e98e25d9.
 *
 * MIT License
 *
 * Copyright (c) 2026 Luis Gomez Arraga
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */
#include "hci_acl.h"

void suf_hci_acl_link(suf_hci_acl_t *rx, bool connected, uint16_t handle) {
    rx->connected = connected && handle <= 0x0effu;
    rx->handle = handle;
    rx->expected = 0u;
    rx->collected = 0u;
    rx->cid = 0u;
}

static suf_hci_acl_result_t malformed(suf_hci_acl_t *rx) {
    rx->expected = 0u;
    rx->collected = 0u;
    return SUF_HCI_ACL_MALFORMED;
}

suf_hci_acl_result_t suf_hci_acl_receive(suf_hci_acl_t *rx, const uint8_t *acl,
                                         size_t len, suf_hci_sdu_fn deliver, void *ctx) {
    if (!rx) return SUF_HCI_ACL_MALFORMED;
    if (!acl || len < 4u) return malformed(rx);
    uint16_t flags = suf_read_le16(acl);
    if (!rx->connected || (flags & 0x0fffu) != rx->handle || flags >> 14)
        return SUF_HCI_ACL_IGNORED;
    if (suf_read_le16(acl + 2) != len - 4u) return malformed(rx);

    uint8_t pb = (uint8_t)((flags >> 12) & 3u);
    const uint8_t *payload = acl + 4;
    size_t available = len - 4u;
    if (pb == 1u) {
        /* Continuation fragment. */
        if (!rx->expected || !available ||
            available > (size_t)(rx->expected - rx->collected))
            return malformed(rx);
        suf_memcpy(rx->bytes + rx->collected, payload, available);
        rx->collected += (uint16_t)available;
        if (rx->collected < rx->expected) return SUF_HCI_ACL_PENDING;
        uint16_t complete = rx->expected;
        rx->expected = 0u;
        rx->collected = 0u;
        if (deliver) deliver(ctx, rx->cid, rx->bytes, complete);
        return SUF_HCI_ACL_DELIVERED;
    }

    /* Start fragment. Drop any earlier incomplete SDU on this link. */
    rx->expected = 0u;
    rx->collected = 0u;
    if ((pb != 2u && pb != 0u) || available < 4u) return malformed(rx);
    uint16_t l2_len = suf_read_le16(payload);
    uint16_t cid = suf_read_le16(payload + 2);
    payload += 4;
    available -= 4;
    if (!cid || l2_len > SUF_HCI_ACL_SDU_MAX || available > l2_len)
        return malformed(rx);
    if (available == l2_len) {
        if (deliver) deliver(ctx, cid, payload, available);
        return SUF_HCI_ACL_DELIVERED;
    }
    rx->cid = cid;
    rx->expected = l2_len;
    rx->collected = (uint16_t)available;
    suf_memcpy(rx->bytes, payload, available);
    return SUF_HCI_ACL_PENDING;
}
