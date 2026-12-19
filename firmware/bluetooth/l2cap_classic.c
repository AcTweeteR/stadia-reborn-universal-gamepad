/* SPDX-License-Identifier: MIT
 * Signaling structure adapted from l2cap_handle_sig, stadia-controller-re.
 * Revision 94a19710032d820ab80d636a974c0f32e98e25d9.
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
#include "l2cap_classic.h"

enum {
    REJECT = 1, CONNECT = 2, CONNECT_RSP = 3, CONFIG = 4, CONFIG_RSP = 5,
    DISCONNECT = 6, DISCONNECT_RSP = 7, ECHO = 8, ECHO_RSP = 9, INFO = 10, INFO_RSP = 11,
    BASE_CID = 0x40, CHANNEL_COUNT = 3, DEFAULT_MTU = 672, MIN_MTU = 48,
    SIGNAL_MTU = 48, TIMEOUT_MS = 4000
};

static int psm_index(uint16_t psm) {
    switch (psm) {
    case SUF_CLASSIC_SDP_PSM: return 0;
    case SUF_CLASSIC_HID_CONTROL_PSM: return 1;
    case SUF_CLASSIC_HID_INTERRUPT_PSM: return 2;
    default: return -1;
    }
}

static suf_classic_channel_t *find(suf_classic_link_t *link, uint16_t cid) {
    if (cid < BASE_CID || cid >= BASE_CID + CHANNEL_COUNT) return NULL;
    suf_classic_channel_t *ch = &link->channels[cid - BASE_CID];
    return ch->peer ? ch : NULL;
}

void suf_classic_link_init(suf_classic_link_t *link, suf_classic_tx_fn tx, void *ctx) {
    if (!link) return;
    suf_memset(link, 0, sizeof(*link));
    link->tx = tx;
    link->ctx = ctx;
}

void suf_classic_set_hid_authorized(suf_classic_link_t *link, bool allowed) {
    if (!link) return;
    if (!allowed && (link->channels[1].peer || link->channels[1].outgoing ||
                     link->channels[2].peer || link->channels[2].outgoing))
        link->fault = true;
    link->authorized = allowed;
}

static bool send(suf_classic_link_t *link, uint8_t code, uint8_t id,
                 const uint8_t *params, uint16_t len) {
    uint8_t pdu[SIGNAL_MTU];
    if (!link->tx || link->fault || len > sizeof(pdu) - 4u) {
        link->fault = true;
        return false;
    }
    pdu[0] = code;
    pdu[1] = id;
    suf_write_le16(pdu + 2, len);
    suf_memcpy(pdu + 4, params, len);
    if (!link->tx(link->ctx, SUF_CLASSIC_SIGNAL_CID, pdu, len + 4u)) link->fault = true;
    return !link->fault;
}

static uint8_t alloc_id(suf_classic_link_t *link) {
    for (;;) {
        if (++link->last_id == 0) ++link->last_id;
        bool in_use = false;
        for (size_t i = 0; i < CHANNEL_COUNT; ++i)
            if (link->channels[i].pending == link->last_id) in_use = true;
        if (!in_use) return link->last_id;
    }
}

static bool connect(suf_classic_link_t *link, uint8_t id, const uint8_t *p, uint32_t now) {
    int index = psm_index(suf_read_le16(p));
    uint16_t peer = suf_read_le16(p + 2);
    uint16_t result = 0;
    suf_classic_channel_t *ch = index < 0 ? NULL : &link->channels[index];
    if (!ch) result = 2;  /* Unsupported PSM. */
    else if (index && !link->authorized) result = 3;
    else if (peer < BASE_CID) result = 6;
    else if (ch->outgoing) result = 4;
    else if (ch->peer && (ch->peer != peer || ch->request_id != id || ch->closing))
        result = ch->peer == peer ? 7 : 4;
    for (size_t i = 0; result == 0 && i < CHANNEL_COUNT; ++i)
        if (&link->channels[i] != ch && link->channels[i].peer == peer) result = 7;

    uint8_t rsp[8] = {0};
    if (!result) suf_write_le16(rsp, (uint16_t)(BASE_CID + index));
    suf_write_le16(rsp + 2, peer);
    suf_write_le16(rsp + 4, result);
    if (!send(link, CONNECT_RSP, id, rsp, sizeof(rsp))) return false;
    if (result || ch->peer) return true;

    ch->request_id = id;
    ch->peer = peer;
    ch->mtu = DEFAULT_MTU;
    ch->started = now;
    ch->pending = alloc_id(link);
    uint8_t cfg[8] = {0, 0, 0, 0, 1, 2, 0, 0};
    suf_write_le16(cfg, peer);
    suf_write_le16(cfg + 6, DEFAULT_MTU);
    return send(link, CONFIG, ch->pending, cfg, sizeof(cfg));
}

static bool reject_cid(suf_classic_link_t *link, uint8_t id, uint16_t cid, uint16_t peer) {
    uint8_t rsp[6] = {2, 0};
    suf_write_le16(rsp + 2, cid);
    suf_write_le16(rsp + 4, peer);
    return send(link, REJECT, id, rsp, sizeof(rsp));
}

static bool config(suf_classic_link_t *link, uint8_t id, const uint8_t *p, size_t len) {
    uint16_t cid = suf_read_le16(p);
    suf_classic_channel_t *ch = find(link, cid);
    if (!ch || ch->closing) return reject_cid(link, id, cid, 0);
    uint8_t rsp[SIGNAL_MTU - 4u] = {0};
    suf_write_le16(rsp, ch->peer);
    uint16_t flags = suf_read_le16(p + 2);
    suf_write_le16(rsp + 2, flags & 1u);
    uint16_t result = flags ? 2 : 0;
    uint16_t mtu = DEFAULT_MTU, rsp_len = 6;
    bool saw_mtu = false;
    for (size_t off = 4; result == 0 && off < len;) {
        if (len - off < 2u || p[off + 1u] > len - off - 2u) return false;
        uint8_t kind = p[off], size = p[off + 1u];
        if ((kind & 0x7fu) == 1) {
            if (size != 2u || saw_mtu) return false;
            saw_mtu = true;
            mtu = suf_read_le16(p + off + 2u);
            if (mtu < MIN_MTU) {
                result = 1;
                rsp[6] = 1;
                rsp[7] = 2;
                suf_write_le16(rsp + 8, MIN_MTU);
                rsp_len = 10;
            }
        } else if (!(kind & 0x80u)) {
            result = 2;
            if ((size_t)size + 8u <= sizeof(rsp)) {
                result = 3;
                suf_memcpy(rsp + 6, p + off, size + 2u);
                rsp_len = (uint16_t)(size + 8u);
            }
        }
        off += 2u + size;
    }
    suf_write_le16(rsp + 4, result);
    if (!send(link, CONFIG_RSP, id, rsp, rsp_len)) return false;
    if (!result) {
        ch->mtu = mtu;
        ch->peer_ok = true;
    }
    return true;
}

static bool signal_one(suf_classic_link_t *link, uint8_t code, uint8_t id,
                       const uint8_t *p, size_t len, uint32_t now) {
    suf_classic_channel_t *ch;
    switch (code) {
    case CONNECT:
        return len == 4u && connect(link, id, p, now);
    case CONFIG:
        return len >= 4u && config(link, id, p, len);
    case CONFIG_RSP: {
        if (len < 6u) return false;
        ch = find(link, suf_read_le16(p));
        if (!ch || ch->closing || ch->pending != id) return true;
        if (!suf_read_le16(p + 2) && !suf_read_le16(p + 4)) {
            /* The request proposed default MTU and Basic mode. Ignore only
             * well-formed response options consistent with that request. */
            for (size_t off = 6; off < len;) {
                if (len - off < 2u || p[off + 1u] > len - off - 2u) return false;
                uint8_t kind = p[off], size = p[off + 1u];
                if ((kind & 0x7fu) == 1) {
                    if (size != 2u || suf_read_le16(p + off + 2u) != DEFAULT_MTU)
                        return false;
                } else if (!(kind & 0x80u)) return false;
                off += 2u + size;
            }
            ch->local_ok = true;
            ch->pending = 0;
        }
        return true;
    }
    case DISCONNECT:
        if (len != 4u) return false;
        ch = find(link, suf_read_le16(p));
        if (!ch) return reject_cid(link, id, suf_read_le16(p), suf_read_le16(p + 2));
        if (ch->peer != suf_read_le16(p + 2)) return true;
        if (!send(link, DISCONNECT_RSP, id, p, 4)) return false;
        suf_memset(ch, 0, sizeof(*ch));
        return true;
    case DISCONNECT_RSP:
        if (len != 4u) return false;
        ch = find(link, suf_read_le16(p + 2));
        if (ch && ch->closing && ch->pending == id && ch->peer == suf_read_le16(p))
            suf_memset(ch, 0, sizeof(*ch));
        return true;
    case ECHO:
        return send(link, ECHO_RSP, id, p, 0);
    case INFO: {
        if (len != 2u) return false;
        uint8_t rsp[8] = {p[0], p[1]};
        if (suf_read_le16(p) == 2u) return send(link, INFO_RSP, id, rsp, 8);
        rsp[2] = 1;
        return send(link, INFO_RSP, id, rsp, 4);
    }
    case CONNECT_RSP: {
        if (len != 8u) return false;
        uint16_t dcid = suf_read_le16(p);
        uint16_t scid = suf_read_le16(p + 2);
        uint16_t result = suf_read_le16(p + 4);
        if (scid < BASE_CID || scid >= BASE_CID + CHANNEL_COUNT) return true;
        ch = &link->channels[scid - BASE_CID];
        if (!ch->outgoing || ch->pending != id) return true;
        if (result == 1u) {
            ch->started = now;
            return true;
        }
        if (result != 0u) {
            suf_memset(ch, 0, sizeof(*ch));
            return true;
        }
        if (dcid < BASE_CID) {
            suf_memset(ch, 0, sizeof(*ch));
            return false;
        }
        for (size_t i = 0; i < CHANNEL_COUNT; ++i) {
            if (&link->channels[i] != ch && link->channels[i].peer == dcid) {
                suf_memset(ch, 0, sizeof(*ch));
                return false;
            }
        }
        ch->peer = dcid;
        ch->mtu = DEFAULT_MTU;
        ch->outgoing = false;
        ch->started = now;
        ch->pending = alloc_id(link);
        uint8_t cfg[8] = {0, 0, 0, 0, 1, 2, 0, 0};
        suf_write_le16(cfg, dcid);
        suf_write_le16(cfg + 6, DEFAULT_MTU);
        return send(link, CONFIG, ch->pending, cfg, sizeof(cfg));
    }
    case REJECT: case ECHO_RSP: case INFO_RSP:
        return true;
    default: {
        const uint8_t unknown[2] = {0};
        return send(link, REJECT, id, unknown, sizeof(unknown));
    }
    }
}

bool suf_classic_tick(suf_classic_link_t *link, uint32_t now) {
    if (!link || link->fault) return false;
    for (size_t i = 0; i < CHANNEL_COUNT; ++i) {
        const suf_classic_channel_t *ch = &link->channels[i];
        if ((ch->outgoing || (ch->peer && (!ch->local_ok || !ch->peer_ok || ch->closing))) &&
            now - ch->started >= TIMEOUT_MS) {
            link->fault = true;
            return false;
        }
    }
    return true;
}

bool suf_classic_signal(suf_classic_link_t *link, const uint8_t *pdu, size_t len, uint32_t now) {
    if (!suf_classic_tick(link, now) || !pdu || len < 4u) return false;
    if (len > SIGNAL_MTU) {
        static const uint8_t exceeds[] = {1, 0, SIGNAL_MTU, 0};
        return pdu[1] && send(link, REJECT, pdu[1], exceeds, sizeof(exceeds));
    }
    /* Reject malformed framing before processing any command in this SDU. */
    for (size_t off = 0; off < len;) {
        if (len - off < 4u || !pdu[off + 1u]) return false;
        size_t body = suf_read_le16(pdu + off + 2u);
        if (body > len - off - 4u) return false;
        off += 4u + body;
    }
    for (size_t off = 0; off < len;) {
        size_t body = suf_read_le16(pdu + off + 2u);
        if (!signal_one(link, pdu[off], pdu[off + 1u], pdu + off + 4u, body, now))
            return false;
        off += 4u + body;
    }
    return true;
}

bool suf_classic_connect(suf_classic_link_t *link, uint16_t psm, uint32_t now) {
    int index = psm_index(psm);
    if (index <= 0 || !suf_classic_tick(link, now) || !link->authorized) return false;
    suf_classic_channel_t *ch = &link->channels[index];
    if (ch->peer || ch->outgoing || ch->closing) return false;
    uint8_t req[4];
    suf_write_le16(req, psm);
    suf_write_le16(req + 2, (uint16_t)(BASE_CID + index));
    uint8_t id = alloc_id(link);
    if (!send(link, CONNECT, id, req, sizeof(req))) return false;
    ch->outgoing = true;
    ch->pending = id;
    ch->started = now;
    return true;
}

bool suf_classic_disconnect(suf_classic_link_t *link, uint16_t psm, uint32_t now) {
    int index = psm_index(psm);
    if (index < 0 || !suf_classic_tick(link, now)) return false;
    suf_classic_channel_t *ch = &link->channels[index];
    if (!ch->peer || ch->closing) return false;
    uint8_t req[4];
    suf_write_le16(req, ch->peer);
    suf_write_le16(req + 2, (uint16_t)(BASE_CID + index));
    uint8_t id = alloc_id(link);
    if (!send(link, DISCONNECT, id, req, sizeof(req))) return false;
    ch->closing = true;
    ch->pending = id;
    ch->started = now;
    return true;
}

bool suf_classic_channel(const suf_classic_link_t *link, uint16_t psm, uint16_t *local,
                         uint16_t *peer, uint16_t *mtu) {
    int index = psm_index(psm);
    if (!link || link->fault || index < 0 || (index && !link->authorized)) return false;
    const suf_classic_channel_t *ch = &link->channels[index];
    if (!ch->peer || ch->closing || !ch->local_ok || !ch->peer_ok) return false;
    if (local) *local = (uint16_t)(BASE_CID + index);
    if (peer) *peer = ch->peer;
    if (mtu) *mtu = ch->mtu;
    return true;
}
