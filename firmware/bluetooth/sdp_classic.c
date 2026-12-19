/* SPDX-License-Identifier: MIT
 * Switch Pro SDP record, 170-byte HID descriptor, and SDP chunking structure
 * adapted from bt_hid.h, gomezluisj/stadia-controller-re.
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
#include "sdp_classic.h"

enum {
    SDP_PDU_ERROR = 0x01u,
    SDP_PDU_SEARCH_REQ = 0x02u,
    SDP_PDU_SEARCH_RSP = 0x03u,
    SDP_PDU_ATTR_REQ = 0x04u,
    SDP_PDU_ATTR_RSP = 0x05u,
    SDP_PDU_SEARCH_ATTR_REQ = 0x06u,
    SDP_PDU_SEARCH_ATTR_RSP = 0x07u,

    SDP_ERR_INVALID_HANDLE = 0x0002u,
    SDP_ERR_INVALID_SYNTAX = 0x0003u,
    SDP_ERR_INVALID_CONT = 0x0005u,

    SDP_MAX_ATTR_CHUNK = 256u,
    SDP_SCRATCH_MAX = 480u,
    SDP_MAX_SEARCH_UUIDS = 12u
};

/* Standard Switch Pro Controller HID Report Descriptor (170 bytes). */
static const uint8_t k_switch_bt_hid_desc[] = {
    0x05u, 0x01u, 0x09u, 0x05u, 0xA1u, 0x01u,
    0x06u, 0x01u, 0xFFu,
    0x85u, 0x21u, 0x09u, 0x21u, 0x75u, 0x08u, 0x95u, 0x30u, 0x81u, 0x02u,
    0x85u, 0x30u, 0x09u, 0x30u, 0x75u, 0x08u, 0x95u, 0x30u, 0x81u, 0x02u,
    0x85u, 0x31u, 0x09u, 0x31u, 0x75u, 0x08u, 0x96u, 0x69u, 0x01u, 0x81u, 0x02u,
    0x85u, 0x32u, 0x09u, 0x32u, 0x75u, 0x08u, 0x96u, 0x69u, 0x01u, 0x81u, 0x02u,
    0x85u, 0x33u, 0x09u, 0x33u, 0x75u, 0x08u, 0x96u, 0x69u, 0x01u, 0x81u, 0x02u,
    0x85u, 0x3Fu, 0x05u, 0x09u, 0x19u, 0x01u, 0x29u, 0x10u, 0x15u, 0x00u, 0x25u, 0x01u,
    0x75u, 0x01u, 0x95u, 0x10u, 0x81u, 0x02u,
    0x05u, 0x01u, 0x09u, 0x39u, 0x15u, 0x00u, 0x25u, 0x07u, 0x75u, 0x04u, 0x95u, 0x01u,
    0x81u, 0x42u, 0x05u, 0x09u, 0x75u, 0x04u, 0x95u, 0x01u, 0x81u, 0x01u,
    0x05u, 0x01u, 0x09u, 0x30u, 0x09u, 0x31u, 0x09u, 0x33u, 0x09u, 0x34u, 0x16u, 0x00u, 0x00u,
    0x27u, 0xFFu, 0xFFu, 0x00u, 0x00u, 0x75u, 0x10u, 0x95u, 0x04u, 0x81u, 0x02u,
    0x06u, 0x00u, 0xFFu, 0x85u, 0x01u, 0x09u, 0x01u, 0x75u, 0x08u, 0x95u, 0x30u, 0x91u, 0x02u,
    0x85u, 0x10u, 0x09u, 0x10u, 0x75u, 0x08u, 0x95u, 0x30u, 0x91u, 0x02u,
    0x85u, 0x11u, 0x09u, 0x11u, 0x75u, 0x08u, 0x95u, 0x30u, 0x91u, 0x02u,
    0x85u, 0x12u, 0x09u, 0x12u, 0x75u, 0x08u, 0x95u, 0x30u, 0x91u, 0x02u,
    0xC0u
};
_Static_assert(sizeof(k_switch_bt_hid_desc) == 170u, "Switch Pro HID descriptor must be 170 bytes");

/* Universal HID report descriptor (mirrors k_rdesc_universal_hid in usb_descriptors.c). */
static const uint8_t k_universal_bt_hid_desc[] = {
    0x05u, 0x01u, 0x09u, 0x05u, 0xA1u, 0x01u,
    0x85u, 0x01u,
    0x05u, 0x09u, 0x19u, 0x01u, 0x29u, 0x11u, 0x15u, 0x00u, 0x25u, 0x01u,
    0x75u, 0x01u, 0x95u, 0x11u, 0x81u, 0x02u,
    0x75u, 0x07u, 0x95u, 0x01u, 0x81u, 0x03u,
    0x05u, 0x01u, 0x09u, 0x39u, 0x15u, 0x00u, 0x25u, 0x07u, 0x46u, 0x3Bu, 0x01u,
    0x75u, 0x08u, 0x95u, 0x01u, 0x81u, 0x42u,
    0x09u, 0x30u, 0x09u, 0x31u, 0x09u, 0x32u, 0x09u, 0x35u,
    0x15u, 0x00u, 0x26u, 0xFFu, 0x00u, 0x75u, 0x08u, 0x95u, 0x04u, 0x81u, 0x02u,
    0x05u, 0x02u, 0x09u, 0xC5u, 0x09u, 0xC4u,
    0x15u, 0x00u, 0x27u, 0xFFu, 0xFFu, 0x00u, 0x00u, 0x75u, 0x10u, 0x95u, 0x02u, 0x81u, 0x02u,
    0x06u, 0x00u, 0xFFu, 0x09u, 0x20u, 0x09u, 0x21u, 0x09u, 0x22u,
    0x26u, 0xFFu, 0x00u, 0x75u, 0x08u, 0x95u, 0x03u, 0x81u, 0x02u,
    0x85u, 0x02u,
    0x09u, 0x23u, 0x15u, 0x00u, 0x27u, 0xFFu, 0xFFu, 0x00u, 0x00u,
    0x75u, 0x10u, 0x95u, 0x02u, 0x91u, 0x02u,
    0xC0u
};
_Static_assert(sizeof(k_universal_bt_hid_desc) == 121u, "Universal HID descriptor must be 121 bytes");

/* Bluetooth SIG Base UUID tail (bytes 4..15). */
static const uint8_t k_bt_base_uuid_tail[12] = {
    0x00u, 0x00u, 0x10u, 0x00u, 0x80u, 0x00u,
    0x00u, 0x80u, 0x5Fu, 0x9Bu, 0x34u, 0xFBu
};

typedef struct {
    uint8_t *dst;
    size_t max;
    size_t pos;
    bool overflow;
} sdp_writer_t;

static void w_put(sdp_writer_t *w, const void *src, size_t n) {
    if (w->overflow || n > w->max - w->pos) {
        w->overflow = true;
        return;
    }
    suf_memcpy(w->dst + w->pos, src, n);
    w->pos += n;
}

static void w_u8(sdp_writer_t *w, uint8_t v) {
    w_put(w, &v, 1u);
}

static void w_attr_id(sdp_writer_t *w, uint16_t id) {
    uint8_t hdr[3] = { 0x09u, 0u, 0u };
    suf_write_be16(hdr + 1, id);
    w_put(w, hdr, sizeof(hdr));
}

static void w_attr_u8(sdp_writer_t *w, uint16_t id, uint8_t val) {
    w_attr_id(w, id);
    uint8_t buf[2] = { 0x08u, val };
    w_put(w, buf, sizeof(buf));
}

static void w_attr_u16(sdp_writer_t *w, uint16_t id, uint16_t val) {
    w_attr_id(w, id);
    uint8_t buf[3] = { 0x09u, 0u, 0u };
    suf_write_be16(buf + 1, val);
    w_put(w, buf, sizeof(buf));
}

static void w_attr_u32(sdp_writer_t *w, uint16_t id, uint32_t val) {
    w_attr_id(w, id);
    uint8_t buf[5] = { 0x0Au, 0u, 0u, 0u, 0u };
    suf_write_be16(buf + 1, (uint16_t)(val >> 16));
    suf_write_be16(buf + 3, (uint16_t)(val & 0xFFFFu));
    w_put(w, buf, sizeof(buf));
}

static void w_attr_bool(sdp_writer_t *w, uint16_t id, bool val) {
    w_attr_id(w, id);
    uint8_t buf[2] = { 0x28u, val ? 0x01u : 0x00u };
    w_put(w, buf, sizeof(buf));
}

static uint32_t read_be32(const uint8_t *p) {
    return ((uint32_t)suf_read_be16(p) << 16) | (uint32_t)suf_read_be16(p + 2);
}

static bool is_switch_pro(suf_profile_id_t profile) {
    return profile == SUF_PROFILE_SWITCH_PRO;
}

size_t suf_sdp_build_hid_record(suf_profile_id_t profile, uint8_t *dst, size_t max_len) {
    if (dst == NULL || max_len < 3u) {
        return 0u;
    }
    const bool sw = is_switch_pro(profile);
    const uint8_t *rdesc = sw ? k_switch_bt_hid_desc : k_universal_bt_hid_desc;
    const size_t rdesc_len = sw ? sizeof(k_switch_bt_hid_desc) : sizeof(k_universal_bt_hid_desc);
    const uint8_t *sname = (const uint8_t *)(sw ? "Wireless Gamepad" : "SUF Universal Gamepad");
    const size_t sname_len = sw ? 16u : 21u;

    sdp_writer_t w = { .dst = dst, .max = max_len, .pos = 3u, .overflow = false };
    dst[0] = 0x36u;

    w_attr_u32(&w, 0x0000u, SUF_SDP_HANDLE_HID);

    static const uint8_t k_class_hid[] = {
        0x09u, 0x00u, 0x01u, 0x35u, 0x03u, 0x19u, 0x11u, 0x24u
    };
    static const uint8_t k_proto_ctrl[] = {
        0x09u, 0x00u, 0x04u, 0x35u, 0x0Du,
        0x35u, 0x06u, 0x19u, 0x01u, 0x00u, 0x09u, 0x00u, 0x11u,
        0x35u, 0x03u, 0x19u, 0x00u, 0x11u
    };
    static const uint8_t k_proto_intr[] = {
        0x09u, 0x00u, 0x0Du, 0x35u, 0x0Fu, 0x35u, 0x0Du,
        0x35u, 0x06u, 0x19u, 0x01u, 0x00u, 0x09u, 0x00u, 0x13u,
        0x35u, 0x03u, 0x19u, 0x00u, 0x11u
    };
    w_put(&w, k_class_hid, sizeof(k_class_hid));
    w_put(&w, k_proto_ctrl, sizeof(k_proto_ctrl));
    w_put(&w, k_proto_intr, sizeof(k_proto_intr));

    w_attr_id(&w, 0x0100u);
    w_u8(&w, 0x25u);
    w_u8(&w, (uint8_t)sname_len);
    w_put(&w, sname, sname_len);

    w_attr_u16(&w, 0x0200u, 0x0100u); /* HIDDeviceReleaseNumber */
    w_attr_u16(&w, 0x0201u, 0x0111u); /* HIDParserVersion */
    w_attr_u8(&w, 0x0202u, 0x08u);    /* HIDDeviceSubclass: Gamepad */
    w_attr_u8(&w, 0x0203u, 0x21u);    /* HIDCountryCode */
    w_attr_bool(&w, 0x0204u, true);   /* HIDVirtualCable */
    w_attr_bool(&w, 0x0205u, true);   /* HIDReconnectInitiate */

    w_attr_id(&w, 0x0206u);
    w_u8(&w, 0x35u);
    w_u8(&w, (uint8_t)(rdesc_len + 6u));
    w_u8(&w, 0x35u);
    w_u8(&w, (uint8_t)(rdesc_len + 4u));
    w_u8(&w, 0x08u);
    w_u8(&w, 0x22u);
    w_u8(&w, 0x25u);
    w_u8(&w, (uint8_t)rdesc_len);
    w_put(&w, rdesc, rdesc_len);

    w_attr_u16(&w, 0x020Bu, 0x0100u); /* HIDProfileVersion */
    w_attr_bool(&w, 0x020Eu, true);   /* HIDNormallyConnectable */

    if (w.overflow) {
        return 0u;
    }
    suf_write_be16(dst + 1, (uint16_t)(w.pos - 3u));
    return w.pos;
}

size_t suf_sdp_build_pnp_record(suf_profile_id_t profile, uint8_t *dst, size_t max_len) {
    if (dst == NULL || max_len < 2u) {
        return 0u;
    }
    const bool sw = is_switch_pro(profile);
    const uint16_t vid = sw ? 0x057Eu : 0x1209u;
    const uint16_t pid = sw ? 0x2009u : 0x945Fu;

    sdp_writer_t w = { .dst = dst, .max = max_len, .pos = 2u, .overflow = false };
    dst[0] = 0x35u;

    w_attr_u32(&w, 0x0000u, SUF_SDP_HANDLE_PNP);
    static const uint8_t k_class_pnp[] = {
        0x09u, 0x00u, 0x01u, 0x35u, 0x03u, 0x19u, 0x12u, 0x00u
    };
    w_put(&w, k_class_pnp, sizeof(k_class_pnp));
    w_attr_u16(&w, 0x0200u, 0x0103u); /* SpecificationID */
    w_attr_u16(&w, 0x0201u, vid);     /* VendorID */
    w_attr_u16(&w, 0x0202u, pid);     /* ProductID */
    w_attr_u16(&w, 0x0203u, 0x0100u); /* Version */
    w_attr_bool(&w, 0x0204u, true);   /* PrimaryRecord */
    w_attr_u16(&w, 0x0205u, 0x0002u); /* VendorIDSource: USB-IF */

    if (w.overflow || w.pos - 2u > 255u) {
        return 0u;
    }
    dst[1] = (uint8_t)(w.pos - 2u);
    return w.pos;
}

/* Strict SDP DataElement size parser; returns 0 on truncated/malformed input. */
static size_t sdp_de_size(const uint8_t *p, size_t avail, size_t *hdr_out) {
    if (p == NULL || avail == 0u) {
        return 0u;
    }
    uint8_t type = (uint8_t)(p[0] >> 3);
    uint8_t size_desc = (uint8_t)(p[0] & 0x07u);
    size_t hdr = 1u;
    size_t payload = 0u;

    if (type == 0u) {
        if (size_desc != 0u) {
            return 0u;
        }
    } else if (size_desc <= 4u) {
        payload = (size_t)1u << size_desc;
    } else if (size_desc == 5u) {
        if (avail < 2u) {
            return 0u;
        }
        hdr = 2u;
        payload = p[1];
    } else if (size_desc == 6u) {
        if (avail < 3u) {
            return 0u;
        }
        hdr = 3u;
        payload = suf_read_be16(p + 1);
    } else {
        if (avail < 5u) {
            return 0u;
        }
        hdr = 5u;
        uint32_t n = read_be32(p + 1);
        if (n > avail - hdr) {
            return 0u;
        }
        payload = n;
    }

    if (payload > avail - hdr) {
        return 0u;
    }
    if (hdr_out != NULL) {
        *hdr_out = hdr;
    }
    return hdr + payload;
}

static bool sdp_extract_uuid16(const uint8_t *el, size_t el_len, uint16_t *out) {
    if ((el[0] >> 3) != 3u) {
        return false;
    }
    if (el_len == 3u && (el[0] & 0x07u) == 1u) {
        *out = suf_read_be16(el + 1);
        return true;
    }
    if (el_len == 5u && (el[0] & 0x07u) == 2u) {
        uint32_t u32 = read_be32(el + 1);
        *out = (u32 <= 0xFFFFu) ? (uint16_t)u32 : 0xFFFFu;
        return true;
    }
    if (el_len == 17u && (el[0] & 0x07u) == 4u) {
        if (suf_memcmp(el + 5, k_bt_base_uuid_tail, sizeof(k_bt_base_uuid_tail)) == 0 &&
            suf_read_be16(el + 1) == 0u) {
            *out = suf_read_be16(el + 3);
        } else {
            *out = 0xFFFFu;
        }
        return true;
    }
    return false;
}

static bool sdp_parse_search_pattern(
    const uint8_t *p,
    size_t avail,
    size_t *consumed_out,
    bool *match_hid_out,
    bool *match_pnp_out) {
    size_t hdr = 0u;
    size_t total = sdp_de_size(p, avail, &hdr);
    if (total == 0u || (p[0] >> 3) != 6u) {
        return false;
    }
    size_t pos = hdr;
    size_t count = 0u;
    bool has_hid = false;
    bool has_pnp = false;
    bool has_l2cap = false;
    bool has_other = false;

    while (pos < total) {
        size_t ehdr = 0u;
        size_t elen = sdp_de_size(p + pos, total - pos, &ehdr);
        uint16_t uuid16 = 0u;
        if (elen == 0u || !sdp_extract_uuid16(p + pos, elen, &uuid16)) {
            return false;
        }
        if (uuid16 == 0x1124u) {
            has_hid = true;
        } else if (uuid16 == 0x1200u) {
            has_pnp = true;
        } else if (uuid16 == 0x0100u) {
            has_l2cap = true;
        } else {
            has_other = true;
        }
        pos += elen;
        count++;
        if (count > SDP_MAX_SEARCH_UUIDS) {
            return false;
        }
    }
    if (count == 0u) {
        return false;
    }
    *consumed_out = total;
    *match_hid_out = !has_other && !has_pnp && (has_hid || has_l2cap);
    *match_pnp_out = !has_other && !has_hid && (has_pnp || has_l2cap);
    return true;
}

static bool sdp_validate_attr_id_list(const uint8_t *p, size_t avail, size_t *consumed_out) {
    size_t hdr = 0u;
    size_t total = sdp_de_size(p, avail, &hdr);
    if (total == 0u || (p[0] >> 3) != 6u) {
        return false;
    }
    size_t pos = hdr;
    size_t count = 0u;
    while (pos < total) {
        size_t ehdr = 0u;
        size_t elen = sdp_de_size(p + pos, total - pos, &ehdr);
        if (elen == 0u || (p[pos] != 0x09u && p[pos] != 0x0Au)) {
            return false;
        }
        pos += elen;
        count++;
    }
    if (count == 0u) {
        return false;
    }
    *consumed_out = total;
    return true;
}

/* Returns 0=ok, SDP_ERR_INVALID_SYNTAX, or SDP_ERR_INVALID_CONT. */
static uint16_t sdp_parse_cont(const uint8_t *p, size_t avail, uint8_t *clen_out, uint16_t *off_out) {
    if (avail == 0u) {
        return SDP_ERR_INVALID_SYNTAX;
    }
    uint8_t clen = p[0];
    if ((size_t)1u + clen != avail) {
        return SDP_ERR_INVALID_SYNTAX;
    }
    *clen_out = clen;
    if (clen == 0u) {
        *off_out = 0u;
        return 0u;
    }
    if (clen != 2u) {
        return SDP_ERR_INVALID_CONT;
    }
    *off_out = suf_read_be16(p + 1);
    return 0u;
}

static bool sdp_send_error(
    suf_classic_tx_fn tx,
    void *tx_ctx,
    uint16_t peer_cid,
    uint8_t tid_hi,
    uint8_t tid_lo,
    uint16_t err_code) {
    uint8_t rsp[7] = { SDP_PDU_ERROR, tid_hi, tid_lo, 0x00u, 0x02u, 0u, 0u };
    suf_write_be16(rsp + 5, err_code);
    return tx(tx_ctx, peer_cid, rsp, sizeof(rsp));
}

static bool sdp_send_attr_chunk(
    suf_classic_tx_fn tx,
    void *tx_ctx,
    uint16_t peer_cid,
    uint16_t peer_mtu,
    uint8_t rsp_pdu_id,
    uint8_t tid_hi,
    uint8_t tid_lo,
    const uint8_t *full_list,
    size_t full_len,
    uint16_t max_attr_bytes,
    uint16_t offset) {
    uint8_t rsp[7u + SDP_MAX_ATTR_CHUNK + 3u];
    uint16_t mtu_cap = (uint16_t)(peer_mtu - 12u);
    uint16_t cap = max_attr_bytes;
    if (cap > mtu_cap) {
        cap = mtu_cap;
    }
    if (cap > SDP_MAX_ATTR_CHUNK) {
        cap = SDP_MAX_ATTR_CHUNK;
    }

    size_t chunk = full_len - offset;
    if (chunk > cap) {
        chunk = cap;
    }
    suf_memcpy(rsp + 7, full_list + offset, chunk);

    size_t cont_sz = 1u;
    if ((size_t)offset + chunk < full_len) {
        uint16_t next_off = (uint16_t)((size_t)offset + chunk);
        rsp[7u + chunk] = 0x02u;
        suf_write_be16(rsp + 8u + chunk, next_off);
        cont_sz = 3u;
    } else {
        rsp[7u + chunk] = 0x00u;
    }

    uint16_t param_len = (uint16_t)(2u + chunk + cont_sz);
    rsp[0] = rsp_pdu_id;
    rsp[1] = tid_hi;
    rsp[2] = tid_lo;
    suf_write_be16(rsp + 3, param_len);
    suf_write_be16(rsp + 5, (uint16_t)chunk);
    return tx(tx_ctx, peer_cid, rsp, 7u + chunk + cont_sz);
}

bool suf_sdp_classic_handle(
    suf_profile_id_t profile,
    const uint8_t *pdu,
    size_t pdu_len,
    uint16_t peer_mtu,
    suf_classic_tx_fn tx,
    void *tx_ctx,
    uint16_t peer_cid) {
    if (tx == NULL || pdu == NULL || pdu_len < 5u || peer_mtu <= 12u) {
        return false;
    }

    const uint8_t pdu_id = pdu[0];
    const uint8_t tid_hi = pdu[1];
    const uint8_t tid_lo = pdu[2];
    const uint16_t param_len = suf_read_be16(pdu + 3);
    if ((size_t)param_len != pdu_len - 5u) {
        return sdp_send_error(tx, tx_ctx, peer_cid, tid_hi, tid_lo, SDP_ERR_INVALID_SYNTAX);
    }

    const uint8_t *params = pdu + 5;
    const size_t plen = param_len;

    if (pdu_id == SDP_PDU_SEARCH_REQ) {
        size_t pat_len = 0u;
        bool match_hid = false;
        bool match_pnp = false;
        if (!sdp_parse_search_pattern(params, plen, &pat_len, &match_hid, &match_pnp) ||
            plen - pat_len < 3u) {
            return sdp_send_error(tx, tx_ctx, peer_cid, tid_hi, tid_lo, SDP_ERR_INVALID_SYNTAX);
        }
        uint16_t max_count = suf_read_be16(params + pat_len);
        uint8_t clen = 0u;
        uint16_t offset = 0u;
        uint16_t cerr = sdp_parse_cont(params + pat_len + 2u, plen - pat_len - 2u, &clen, &offset);
        if (max_count == 0u || cerr == SDP_ERR_INVALID_SYNTAX) {
            return sdp_send_error(tx, tx_ctx, peer_cid, tid_hi, tid_lo, SDP_ERR_INVALID_SYNTAX);
        }
        if (cerr != 0u || clen != 0u) {
            return sdp_send_error(tx, tx_ctx, peer_cid, tid_hi, tid_lo, SDP_ERR_INVALID_CONT);
        }

        uint32_t handles[2] = { 0u, 0u };
        uint16_t total = 0u;
        if (match_hid) {
            handles[total++] = SUF_SDP_HANDLE_HID;
        }
        if (match_pnp) {
            handles[total++] = SUF_SDP_HANDLE_PNP;
        }
        uint16_t count = (total < max_count) ? total : max_count;

        uint8_t rsp[18];
        uint16_t rparam = (uint16_t)(5u + count * 4u);
        rsp[0] = SDP_PDU_SEARCH_RSP;
        rsp[1] = tid_hi;
        rsp[2] = tid_lo;
        suf_write_be16(rsp + 3, rparam);
        suf_write_be16(rsp + 5, total);
        suf_write_be16(rsp + 7, count);
        size_t pos = 9u;
        for (uint16_t i = 0u; i < count; i++) {
            suf_write_be16(rsp + pos, (uint16_t)(handles[i] >> 16));
            suf_write_be16(rsp + pos + 2u, (uint16_t)(handles[i] & 0xFFFFu));
            pos += 4u;
        }
        rsp[pos++] = 0x00u;
        return tx(tx_ctx, peer_cid, rsp, pos);
    }

    if (pdu_id == SDP_PDU_ATTR_REQ) {
        if (plen < 8u) {
            return sdp_send_error(tx, tx_ctx, peer_cid, tid_hi, tid_lo, SDP_ERR_INVALID_SYNTAX);
        }
        uint32_t handle = read_be32(params);
        uint16_t max_bytes = suf_read_be16(params + 4);
        size_t idlist_len = 0u;
        if (max_bytes == 0u || !sdp_validate_attr_id_list(params + 6, plen - 6u, &idlist_len)) {
            return sdp_send_error(tx, tx_ctx, peer_cid, tid_hi, tid_lo, SDP_ERR_INVALID_SYNTAX);
        }
        uint8_t clen = 0u;
        uint16_t offset = 0u;
        uint16_t cerr = sdp_parse_cont(params + 6u + idlist_len, plen - 6u - idlist_len, &clen, &offset);
        if (cerr == SDP_ERR_INVALID_SYNTAX) {
            return sdp_send_error(tx, tx_ctx, peer_cid, tid_hi, tid_lo, SDP_ERR_INVALID_SYNTAX);
        }
        if (handle != SUF_SDP_HANDLE_HID && handle != SUF_SDP_HANDLE_PNP) {
            return sdp_send_error(tx, tx_ctx, peer_cid, tid_hi, tid_lo, SDP_ERR_INVALID_HANDLE);
        }

        uint8_t full_list[SDP_SCRATCH_MAX];
        size_t full_len = (handle == SUF_SDP_HANDLE_PNP)
                              ? suf_sdp_build_pnp_record(profile, full_list, sizeof(full_list))
                              : suf_sdp_build_hid_record(profile, full_list, sizeof(full_list));
        if (full_len == 0u || cerr != 0u || (clen == 2u && (offset == 0u || offset >= full_len))) {
            return sdp_send_error(tx, tx_ctx, peer_cid, tid_hi, tid_lo, SDP_ERR_INVALID_CONT);
        }
        return sdp_send_attr_chunk(tx, tx_ctx, peer_cid, peer_mtu, SDP_PDU_ATTR_RSP,
                                   tid_hi, tid_lo, full_list, full_len, max_bytes, offset);
    }

    if (pdu_id == SDP_PDU_SEARCH_ATTR_REQ) {
        size_t pat_len = 0u;
        bool match_hid = false;
        bool match_pnp = false;
        if (!sdp_parse_search_pattern(params, plen, &pat_len, &match_hid, &match_pnp) ||
            plen - pat_len < 4u) {
            return sdp_send_error(tx, tx_ctx, peer_cid, tid_hi, tid_lo, SDP_ERR_INVALID_SYNTAX);
        }
        uint16_t max_bytes = suf_read_be16(params + pat_len);
        size_t id_pos = pat_len + 2u;
        size_t idlist_len = 0u;
        if (max_bytes == 0u || !sdp_validate_attr_id_list(params + id_pos, plen - id_pos, &idlist_len)) {
            return sdp_send_error(tx, tx_ctx, peer_cid, tid_hi, tid_lo, SDP_ERR_INVALID_SYNTAX);
        }
        uint8_t clen = 0u;
        uint16_t offset = 0u;
        uint16_t cerr = sdp_parse_cont(params + id_pos + idlist_len,
                                       plen - id_pos - idlist_len, &clen, &offset);
        if (cerr == SDP_ERR_INVALID_SYNTAX) {
            return sdp_send_error(tx, tx_ctx, peer_cid, tid_hi, tid_lo, SDP_ERR_INVALID_SYNTAX);
        }

        uint8_t full_list[SDP_SCRATCH_MAX];
        full_list[0] = 0x36u;
        size_t full_len = 3u;
        if (match_hid) {
            size_t n = suf_sdp_build_hid_record(profile, full_list + full_len,
                                                sizeof(full_list) - full_len);
            if (n == 0u) {
                return false;
            }
            full_len += n;
        }
        if (match_pnp) {
            size_t n = suf_sdp_build_pnp_record(profile, full_list + full_len,
                                                sizeof(full_list) - full_len);
            if (n == 0u) {
                return false;
            }
            full_len += n;
        }
        suf_write_be16(full_list + 1, (uint16_t)(full_len - 3u));

        if (cerr != 0u || (clen == 2u && (offset == 0u || offset >= full_len))) {
            return sdp_send_error(tx, tx_ctx, peer_cid, tid_hi, tid_lo, SDP_ERR_INVALID_CONT);
        }
        return sdp_send_attr_chunk(tx, tx_ctx, peer_cid, peer_mtu, SDP_PDU_SEARCH_ATTR_RSP,
                                   tid_hi, tid_lo, full_list, full_len, max_bytes, offset);
    }

    return sdp_send_error(tx, tx_ctx, peer_cid, tid_hi, tid_lo, SDP_ERR_INVALID_SYNTAX);
}
