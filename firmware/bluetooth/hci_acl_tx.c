/* SPDX-License-Identifier: MIT */
#include "hci_acl_tx.h"
#include "hci_h4.h"

bool suf_acl_tx_init(suf_acl_tx_t *tx, uint16_t handle, uint16_t mtu,
                     uint16_t credits, suf_acl_frame_fn send, void *context) {
    if (!tx) return false;
    suf_memset(tx, 0, sizeof(*tx));
    if (!send || handle > 0x0effu || mtu < 4u || !credits) return false;
    tx->handle = handle;
    tx->controller_mtu = mtu;
    tx->credit_limit = credits;
    tx->send = send;
    tx->context = context;
    tx->connected = true;
    return true;
}

void suf_acl_tx_disconnect(suf_acl_tx_t *tx) {
    if (tx) suf_memset(tx, 0, sizeof(*tx));
}

bool suf_acl_tx_enqueue(void *ctx, uint16_t cid, const uint8_t *data, size_t length) {
    suf_acl_tx_t *tx = ctx;
    if (!tx || !tx->connected || tx->fault || !cid || (!data && length) ||
        length > SUF_HCI_ACL_SDU_MAX || tx->count == SUF_ACL_TX_QUEUE_DEPTH)
        return false;
    size_t tail = (tx->head + tx->count) % SUF_ACL_TX_QUEUE_DEPTH;
    suf_acl_tx_entry_t *entry = &tx->queue[tail];
    entry->offset = 0;
    entry->length = (uint16_t)(length + 4u);
    suf_write_le16(entry->pdu, (uint16_t)length);
    suf_write_le16(entry->pdu + 2, cid);
    if (length) suf_memcpy(entry->pdu + 4, data, length);
    ++tx->count;
    return true;
}

int suf_acl_tx_pump(suf_acl_tx_t *tx) {
    if (!tx || !tx->connected || tx->fault) return -1;
    if (!tx->count || tx->outstanding == tx->credit_limit) return 0;
    suf_acl_tx_entry_t *entry = &tx->queue[tx->head];
    uint16_t n = entry->length - entry->offset;
    if (n > tx->controller_mtu) n = tx->controller_mtu;
    uint8_t packet[9u + SUF_HCI_ACL_SDU_MAX];
    packet[0] = SUF_H4_ACL;
    suf_write_le16(packet + 1, tx->handle | (entry->offset ? 0x1000u : 0x2000u));
    suf_write_le16(packet + 3, n);
    suf_memcpy(packet + 5, entry->pdu + entry->offset, n);
    if (tx->send(tx->context, packet, 5u + n) != 0) {
        /* A partially transmitted H4 frame requires a transport reset. */
        tx->fault = true;
        return -1;
    }
    ++tx->outstanding;
    entry->offset += n;
    if (entry->offset == entry->length) {
        tx->head = (tx->head + 1u) % SUF_ACL_TX_QUEUE_DEPTH;
        --tx->count;
    }
    return 1;
}

bool suf_acl_tx_event(suf_acl_tx_t *tx, const uint8_t *event, size_t length) {
    if (!tx || !tx->connected || tx->fault || !event || length < 2u)
        return false;
    if (event[0] != 0x13u) return true;
    if (length < 3u || length != 3u + 4u * event[2] ||
        length != 2u + event[1]) return false;
    uint32_t completed = 0u;
    for (size_t offset = 3; offset < length; offset += 4) {
        if (suf_read_le16(event + offset) == tx->handle)
            completed += suf_read_le16(event + offset + 2);
    }
    if (completed > tx->outstanding) return false;
    tx->outstanding -= (uint16_t)completed;
    return true;
}
