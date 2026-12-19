/* SPDX-License-Identifier: MIT */
#ifndef SUF_SDP_CLASSIC_H
#define SUF_SDP_CLASSIC_H

#include "../core/suf_types.h"
#include "l2cap_classic.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SUF_SDP_HANDLE_HID 0x00010000u
#define SUF_SDP_HANDLE_PNP 0x00010001u

/* Build Bluetooth HID 1.1.1 (0x00010000) or PnP/Device ID (0x00010001) SDP
 * record into dst. Non-Switch profiles map to Universal HID (1209:945F).
 * Returns byte length written, or 0 if max_len is insufficient. */
size_t suf_sdp_build_hid_record(suf_profile_id_t profile, uint8_t *dst, size_t max_len);
size_t suf_sdp_build_pnp_record(suf_profile_id_t profile, uint8_t *dst, size_t max_len);

/* Handle one SDP L2CAP request PDU (0x02/0x04/0x06) and transmit response(s)
 * via tx(tx_ctx, peer_cid, ...). Stateless; uses only bounded stack buffers. */
bool suf_sdp_classic_handle(
    suf_profile_id_t profile,
    const uint8_t *pdu,
    size_t pdu_len,
    uint16_t peer_mtu,
    suf_classic_tx_fn tx,
    void *tx_ctx,
    uint16_t peer_cid);

#ifdef __cplusplus
}
#endif

#endif /* SUF_SDP_CLASSIC_H */
