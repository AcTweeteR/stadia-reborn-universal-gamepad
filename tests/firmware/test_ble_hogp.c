/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../../firmware/bluetooth/ble_crypto.h"
#include "../../firmware/bluetooth/ble_hogp.h"
#include "../../firmware/bluetooth/bt_protocol.h"
#include "../../firmware/haptics/haptics.h"

typedef struct {
    uint8_t data[256];
    size_t len;
    uint16_t cid;
} tx_pkt_t;

typedef struct {
    tx_pkt_t pkts[32];
    size_t count;
} tx_log_t;

typedef struct {
    uint32_t state;
    bool fail;
} det_rng_t;

static unsigned g_tests_run = 0u;

static bool log_tx(void *ctx, uint16_t cid, const uint8_t *pdu, size_t len) {
    tx_log_t *log = (tx_log_t *)ctx;
    assert(log->count < 32u && len <= sizeof(log->pkts[0].data));
    log->pkts[log->count].cid = cid;
    log->pkts[log->count].len = len;
    memcpy(log->pkts[log->count].data, pdu, len);
    log->count++;
    return true;
}

static bool det_entropy(void *ctx, uint8_t *out, size_t len) {
    det_rng_t *rng = (det_rng_t *)ctx;
    if (rng->fail) {
        return false;
    }
    for (size_t i = 0u; i < len; i++) {
        rng->state = rng->state * 1664525u + 1013904223u;
        out[i] = (uint8_t)(rng->state >> 24);
    }
    return true;
}

typedef struct {
    bool called;
    uint8_t stk_le[16];
} stk_cap_t;

static void capture_stk(void *ctx, const uint8_t stk_le[16]) {
    stk_cap_t *cap = (stk_cap_t *)ctx;
    cap->called = true;
    memcpy(cap->stk_le, stk_le, 16u);
}

static void write_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static uint16_t read_le16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static void test_fips197_aes128(void) {
    static const uint8_t key[16] = {
        0x2Bu, 0x7Eu, 0x15u, 0x16u, 0x28u, 0xAEu, 0xD2u, 0xA6u,
        0xABu, 0xF7u, 0x15u, 0x88u, 0x09u, 0xCFu, 0x4Fu, 0x3Cu
    };
    static const uint8_t pt[16] = {
        0x32u, 0x43u, 0xF6u, 0xA8u, 0x88u, 0x5Au, 0x30u, 0x8Du,
        0x31u, 0x31u, 0x98u, 0xA2u, 0xE0u, 0x37u, 0x07u, 0x34u
    };
    static const uint8_t expected[16] = {
        0x39u, 0x25u, 0x84u, 0x1Du, 0x02u, 0xDCu, 0x09u, 0xFBu,
        0xDCu, 0x11u, 0x85u, 0x97u, 0x19u, 0x6Au, 0x0Bu, 0x32u
    };
    uint8_t out[16];
    suf_aes128_encrypt(key, pt, out);
    assert(memcmp(out, expected, 16u) == 0);

    /* In-place check (out == in). */
    memcpy(out, pt, 16u);
    suf_aes128_encrypt(key, out, out);
    assert(memcmp(out, expected, 16u) == 0);
    g_tests_run++;
}

static void test_smp_vectors_c1_s1(void) {
    /* Bluetooth Core Spec Vol 3 Part H Appendix D.1 (c1, MSB-first). */
    const uint8_t k[16] = { 0 };
    static const uint8_t r[16] = {
        0x57u, 0x83u, 0xD5u, 0x21u, 0x56u, 0xADu, 0x6Fu, 0x0Eu,
        0x63u, 0x88u, 0x27u, 0x4Eu, 0xC6u, 0x70u, 0x2Eu, 0xE0u
    };
    static const uint8_t ia[6] = { 0xA1u, 0xA2u, 0xA3u, 0xA4u, 0xA5u, 0xA6u };
    static const uint8_t ra[6] = { 0xB1u, 0xB2u, 0xB3u, 0xB4u, 0xB5u, 0xB6u };
    static const uint8_t preq[7] = { 0x07u, 0x07u, 0x10u, 0x00u, 0x00u, 0x01u, 0x01u };
    static const uint8_t pres[7] = { 0x05u, 0x00u, 0x08u, 0x00u, 0x00u, 0x03u, 0x02u };
    static const uint8_t c1_exp[16] = {
        0x1Eu, 0x1Eu, 0x3Fu, 0xEFu, 0x87u, 0x89u, 0x88u, 0xEAu,
        0xD2u, 0xA7u, 0x4Du, 0xC5u, 0xBEu, 0xF1u, 0x3Bu, 0x86u
    };
    uint8_t out[16];
    suf_smp_c1(k, r, preq, pres, 0x01u, ia, 0x00u, ra, out);
    assert(memcmp(out, c1_exp, 16u) == 0);

    /* Bluetooth Core Spec Vol 3 Part H Appendix D.2 (s1, MSB-first). */
    static const uint8_t r1[16] = {
        0x00u, 0x0Fu, 0x0Eu, 0x0Du, 0x0Cu, 0x0Bu, 0x0Au, 0x09u,
        0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u, 0x77u, 0x88u
    };
    static const uint8_t r2[16] = {
        0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u, 0x07u, 0x08u,
        0x99u, 0xAAu, 0xBBu, 0xCCu, 0xDDu, 0xEEu, 0xFFu, 0x00u
    };
    static const uint8_t s1_exp[16] = {
        0x9Au, 0x1Fu, 0xE1u, 0xF0u, 0xE8u, 0xB0u, 0xF4u, 0x9Bu,
        0x5Bu, 0x42u, 0x16u, 0xAEu, 0x79u, 0x6Du, 0xA0u, 0x62u
    };
    suf_smp_s1(k, r1, r2, out);
    assert(memcmp(out, s1_exp, 16u) == 0);

    uint8_t rev[4] = { 1u, 2u, 3u, 4u };
    suf_ble_reverse_bytes(rev, rev, 4u);
    assert(rev[0] == 4u && rev[3] == 1u);
    assert(suf_ble_ct_equal(s1_exp, out, 16u));
    out[15] ^= 0x01u;
    assert(!suf_ble_ct_equal(s1_exp, out, 16u));
    g_tests_run++;
}

static void test_adv_scan_rsp_and_props(void) {
    suf_ble_hogp_t ble;
    uint8_t buf[32];

    suf_ble_hogp_init(&ble, SUF_PROFILE_XINPUT, NULL, NULL, NULL, NULL, 0u);
    size_t n = suf_ble_hogp_build_adv(&ble, buf, sizeof(buf));
    static const uint8_t tizen_msd[7] = { 0x06u, 0xFFu, 0x06u, 0x00u, 0x03u, 0x00u, 0x80u };
    assert(n == 18u && n <= 31u);
    assert(memcmp(buf + 7u, tizen_msd, 7u) == 0);
    n = suf_ble_hogp_build_scan_rsp(&ble, buf, sizeof(buf));
    assert(n == 26u && n <= 31u && buf[1] == 0x09u);
    assert(memcmp(buf + 2u, "Xbox Wireless Controller", 24u) == 0);

    suf_ble_hogp_init(&ble, SUF_PROFILE_UNIVERSAL_HID, NULL, NULL, NULL, NULL, 0u);
    n = suf_ble_hogp_build_adv(&ble, buf, sizeof(buf));
    assert(n == 11u && n <= 31u);
    assert(buf[2] == 0x06u && buf[5] == 0xC4u && buf[6] == 0x03u && buf[9] == 0x12u && buf[10] == 0x18u);
    n = suf_ble_hogp_build_scan_rsp(&ble, buf, sizeof(buf));
    assert(n == 23u && n <= 31u);
    assert(memcmp(buf + 2u, "SUF Universal Gamepad", 21u) == 0);

    assert((suf_bt_xbox_gatt_char_props(SUF_GATT_UUID_HID_CTRL_PT) & SUF_GATT_PROP_WRITE_NO_RSP) != 0u);
    assert((suf_bt_xbox_gatt_char_props(SUF_GATT_UUID_PROTOCOL_MODE) & SUF_GATT_PROP_WRITE_NO_RSP) != 0u);
    g_tests_run++;
}

static void check_report_map_blob(suf_profile_id_t profile) {
    suf_ble_hogp_t ble;
    tx_log_t log = {0};
    const uint8_t peer[6] = { 1, 2, 3, 4, 5, 6 };
    suf_ble_hogp_init(&ble, profile, log_tx, &log, NULL, NULL, 0u);
    suf_ble_hogp_on_connect(&ble, 1u, peer);
    suf_ble_hogp_on_encryption_change(&ble, true);

    /* Exchange MTU = 23 first so Report Map definitely takes multiple Read_Blob chunks. */
    uint8_t mtu_req[3] = { 0x02u, 23u, 0u };
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_ATT, mtu_req, sizeof(mtu_req), 0u));
    assert(log.pkts[0].data[0] == 0x03u && read_le16(log.pkts[0].data + 1u) == SUF_BLE_ATT_MAX_MTU);

    size_t map_len = 0u;
    const uint8_t *expected_map = suf_ble_hogp_report_map(profile, &map_len);
    assert(map_len > 44u);

    uint8_t assembled[256];
    size_t off = 0u;
    while (off < map_len) {
        log.count = 0u;
        uint8_t blob_req[5] = { 0x0Cu };
        write_le16(blob_req + 1u, SUF_BLE_HDL_HID_MAP_VAL);
        write_le16(blob_req + 3u, (uint16_t)off);
        assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_ATT, blob_req, sizeof(blob_req), 0u));
        assert(log.count == 1u && log.pkts[0].cid == SUF_BLE_CID_ATT);
        assert(log.pkts[0].data[0] == 0x0Du);
        size_t chunk = log.pkts[0].len - 1u;
        assert(chunk > 0u && chunk <= 22u);
        memcpy(assembled + off, log.pkts[0].data + 1u, chunk);
        off += chunk;
    }
    assert(off == map_len && memcmp(assembled, expected_map, map_len) == 0);

    /* Exact-end offset returns empty Read_Blob_Rsp; past-end returns Invalid Offset (0x07). */
    log.count = 0u;
    uint8_t end_req[5] = { 0x0Cu };
    write_le16(end_req + 1u, SUF_BLE_HDL_HID_MAP_VAL);
    write_le16(end_req + 3u, (uint16_t)map_len);
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_ATT, end_req, sizeof(end_req), 0u));
    assert(log.pkts[0].data[0] == 0x0Du && log.pkts[0].len == 1u);

    log.count = 0u;
    write_le16(end_req + 3u, (uint16_t)(map_len + 1u));
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_ATT, end_req, sizeof(end_req), 0u));
    assert(log.pkts[0].data[0] == 0x01u && log.pkts[0].data[4] == SUF_ATT_ERR_INVALID_OFFSET);
}

static void test_gatt_discovery_and_blob(void) {
    suf_ble_hogp_t ble;
    tx_log_t log = {0};
    const uint8_t peer[6] = { 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF };
    suf_ble_hogp_init(&ble, SUF_PROFILE_XINPUT, log_tx, &log, NULL, NULL, 0u);
    suf_ble_hogp_on_connect(&ble, 1u, peer);

    /* Exchange MTU (clamp > 247 to 247). */
    uint8_t mtu_req[3] = { 0x02u };
    write_le16(mtu_req + 1u, 512u);
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_ATT, mtu_req, sizeof(mtu_req), 0u));
    assert(ble.mtu == 247u && log.pkts[0].data[0] == 0x03u);

    /* Read By Group Type (Primary Services). */
    log.count = 0u;
    uint8_t grp[7] = { 0x10u, 0x01u, 0x00u, 0xFFu, 0xFFu, 0x00u, 0x28u };
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_ATT, grp, sizeof(grp), 0u));
    assert(log.pkts[0].data[0] == 0x11u && log.pkts[0].data[1] == 6u);
    assert(log.pkts[0].len == 2u + 5u * 6u);
    assert(read_le16(log.pkts[0].data + 2u + 4u * 6u) == SUF_BLE_HDL_HID_SVC);
    assert(read_le16(log.pkts[0].data + 2u + 4u * 6u + 2u) == SUF_BLE_HDL_LAST);
    assert(read_le16(log.pkts[0].data + 2u + 4u * 6u + 4u) == 0x1812u);

    /* Find By Type Value (HID service 0x1812). */
    log.count = 0u;
    uint8_t fbtv[9] = { 0x06u, 0x01u, 0x00u, 0xFFu, 0xFFu, 0x00u, 0x28u, 0x12u, 0x18u };
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_ATT, fbtv, sizeof(fbtv), 0u));
    assert(log.pkts[0].data[0] == 0x07u && log.pkts[0].len == 5u);
    assert(read_le16(log.pkts[0].data + 1u) == 0x0017u && read_le16(log.pkts[0].data + 3u) == 0x0026u);

    /* Read By Type (Characteristic declarations in HID service). */
    log.count = 0u;
    uint8_t rbt[7] = { 0x08u, 0x17u, 0x00u, 0x26u, 0x00u, 0x03u, 0x28u };
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_ATT, rbt, sizeof(rbt), 0u));
    assert(log.pkts[0].data[0] == 0x09u && log.pkts[0].data[1] == 7u);
    assert(log.pkts[0].len == 2u + 6u * 7u);
    /* Verify 0x2A4E & 0x2A4C characteristic declarations include WriteNoRsp (0x04). */
    assert(read_le16(log.pkts[0].data + 2u) == SUF_BLE_HDL_HID_PROTO_DECL);
    assert((log.pkts[0].data[4] & 0x04u) != 0u);
    assert(read_le16(log.pkts[0].data + 2u + 2u * 7u) == SUF_BLE_HDL_HID_CTRL_DECL);
    assert((log.pkts[0].data[4 + 2u * 7u] & 0x04u) != 0u);

    /* Find Info for Input Report descriptors (0x0022..0x0023). */
    log.count = 0u;
    uint8_t fi[5] = { 0x04u, 0x22u, 0x00u, 0x23u, 0x00u };
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_ATT, fi, sizeof(fi), 0u));
    assert(log.pkts[0].data[0] == 0x05u && log.pkts[0].data[1] == 0x01u && log.pkts[0].len == 10u);
    assert(read_le16(log.pkts[0].data + 4u) == 0x2902u);
    assert(read_le16(log.pkts[0].data + 8u) == 0x2908u);

    /* DIS Manufacturer / Model / PnP ID checks (Xbox 045E:0B13). */
    log.count = 0u;
    uint8_t rd[3] = { 0x0Au };
    write_le16(rd + 1u, SUF_BLE_HDL_DIS_MFG_VAL);
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_ATT, rd, sizeof(rd), 0u));
    assert(log.pkts[0].len == 10u && memcmp(log.pkts[0].data + 1u, "Microsoft", 9u) == 0);
    write_le16(rd + 1u, SUF_BLE_HDL_DIS_MODEL_VAL);
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_ATT, rd, sizeof(rd), 0u));
    assert(log.pkts[1].len == 5u && memcmp(log.pkts[1].data + 1u, "1914", 4u) == 0);
    write_le16(rd + 1u, SUF_BLE_HDL_DIS_PNP_VAL);
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_ATT, rd, sizeof(rd), 0u));
    static const uint8_t pnp_exp[7] = { 0x02u, 0x5Eu, 0x04u, 0x13u, 0x0Bu, 0x09u, 0x05u };
    assert(log.pkts[2].len == 8u && memcmp(log.pkts[2].data + 1u, pnp_exp, 7u) == 0);

    check_report_map_blob(SUF_PROFILE_XINPUT);
    check_report_map_blob(SUF_PROFILE_UNIVERSAL_HID);
    g_tests_run++;
}

static void test_encryption_gate(void) {
    suf_ble_hogp_t ble;
    tx_log_t log = {0};
    const uint8_t peer[6] = { 1, 2, 3, 4, 5, 6 };
    suf_ble_hogp_init(&ble, SUF_PROFILE_XINPUT, log_tx, &log, NULL, NULL, 0u);
    suf_ble_hogp_on_connect(&ble, 1u, peer);

    const uint16_t gated[] = {
        SUF_BLE_HDL_HID_MAP_VAL,
        SUF_BLE_HDL_HID_IN_VAL,
        SUF_BLE_HDL_HID_IN_CCCD,
        SUF_BLE_HDL_HID_OUT_VAL
    };
    for (size_t i = 0u; i < 4u; i++) {
        log.count = 0u;
        uint8_t rd[3] = { 0x0Au };
        write_le16(rd + 1u, gated[i]);
        assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_ATT, rd, sizeof(rd), 0u));
        assert(log.pkts[0].data[0] == 0x01u && log.pkts[0].data[4] == SUF_ATT_ERR_INSUFF_ENCRYPTION);
    }

    log.count = 0u;
    uint8_t wr[5] = { 0x12u, 0x22u, 0x00u, 0x01u, 0x00u };
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_ATT, wr, sizeof(wr), 0u));
    assert(log.pkts[0].data[0] == 0x01u && log.pkts[0].data[4] == SUF_ATT_ERR_INSUFF_ENCRYPTION);

    /* Declarations and HID Info remain readable before encryption. */
    log.count = 0u;
    uint8_t info[3] = { 0x0Au };
    write_le16(info + 1u, SUF_BLE_HDL_HID_INFO_VAL);
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_ATT, info, sizeof(info), 0u));
    assert(log.pkts[0].data[0] == 0x0Bu && log.pkts[0].len == 5u);
    g_tests_run++;
}

static void compute_peer_c1_le(
    const uint8_t mrand_le[16],
    const uint8_t preq_le[7],
    const uint8_t pres_le[7],
    uint8_t iat, const uint8_t ia_le[6],
    uint8_t rat, const uint8_t ra_le[6],
    uint8_t out_le[16]) {
    uint8_t tk[16] = { 0 };
    uint8_t r_be[16], preq_be[7], pres_be[7], ia_be[6], ra_be[6], c_be[16];
    suf_ble_reverse_bytes(r_be, mrand_le, 16u);
    suf_ble_reverse_bytes(preq_be, preq_le, 7u);
    suf_ble_reverse_bytes(pres_be, pres_le, 7u);
    suf_ble_reverse_bytes(ia_be, ia_le, 6u);
    suf_ble_reverse_bytes(ra_be, ra_le, 6u);
    suf_smp_c1(tk, r_be, preq_be, pres_be, iat, ia_be, rat, ra_be, c_be);
    suf_ble_reverse_bytes(out_le, c_be, 16u);
}

static void test_smp_bonding_and_fail_closed(void) {
    suf_ble_hogp_t ble;
    tx_log_t log = {0};
    det_rng_t rng = { .state = 0x12345678u, .fail = false };
    stk_cap_t stk = {0};
    suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT];
    memset(slots, 0, sizeof(slots));

    const uint8_t local_addr[6] = { 0x11, 0x22, 0x33, 0x44, 0x55, 0xC6 };
    const uint8_t peer_addr[6] = { 0xA1, 0xB2, 0xC3, 0xD4, 0xE5, 0xF6 };
    const uint8_t preq[7] = { 0x01u, 0x04u, 0x00u, 0x01u, 0x10u, 0x01u, 0x01u };
    const uint8_t mrand_le[16] = {
        0x10, 0x21, 0x32, 0x43, 0x54, 0x65, 0x76, 0x87,
        0x98, 0xA9, 0xBA, 0xCB, 0xDC, 0xED, 0xFE, 0x0F
    };

    /* 1. No-entropy fail-closed check. */
    suf_ble_hogp_init(&ble, SUF_PROFILE_XINPUT, log_tx, &log, NULL, slots, 2u);
    suf_ble_hogp_set_local_addr(&ble, 1u, local_addr);
    suf_ble_hogp_on_connect(&ble, 1u, peer_addr);
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_SMP, preq, 7u, 0u));
    assert(log.pkts[0].data[0] == SUF_SMP_PAIRING_RSP);
    uint8_t dummy_cfm[17] = { SUF_SMP_PAIRING_CONFIRM };
    log.count = 0u;
    assert(!suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_SMP, dummy_cfm, 17u, 0u));
    assert(log.pkts[0].data[0] == SUF_SMP_PAIRING_FAILED &&
           log.pkts[0].data[1] == SUF_SMP_ERR_NOT_SUPPORTED);

    /* 2. Confirm value mismatch rejection. */
    suf_ble_hogp_set_entropy(&ble, det_entropy, &rng);
    suf_ble_hogp_set_stk_callback(&ble, capture_stk, &stk);
    log.count = 0u;
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_SMP, preq, 7u, 0u));
    uint8_t pres[7];
    memcpy(pres, log.pkts[0].data, 7u);
    uint8_t mcfm[17] = { SUF_SMP_PAIRING_CONFIRM };
    compute_peer_c1_le(mrand_le, preq, pres, 1u, peer_addr, 1u, local_addr, mcfm + 1u);
    mcfm[1] ^= 0xFFu; /* Corrupt confirm */
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_SMP, mcfm, 17u, 0u));
    uint8_t mrand_pdu[17] = { SUF_SMP_PAIRING_RANDOM };
    memcpy(mrand_pdu + 1u, mrand_le, 16u);
    log.count = 0u;
    assert(!suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_SMP, mrand_pdu, 17u, 0u));
    assert(log.pkts[0].data[0] == SUF_SMP_PAIRING_FAILED &&
           log.pkts[0].data[1] == SUF_SMP_ERR_CONFIRM_FAILED);
    assert(!stk.called);

    /* 3. Full valid Just-Works pairing + LTK bond save + fast reconnect lookup. */
    log.count = 0u;
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_SMP, preq, 7u, 0u));
    memcpy(pres, log.pkts[0].data, 7u);
    compute_peer_c1_le(mrand_le, preq, pres, 1u, peer_addr, 1u, local_addr, mcfm + 1u);
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_SMP, mcfm, 17u, 0u));
    assert(log.pkts[1].data[0] == SUF_SMP_PAIRING_CONFIRM);
    uint8_t sconfirm_le[16];
    memcpy(sconfirm_le, log.pkts[1].data + 1u, 16u);

    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_SMP, mrand_pdu, 17u, 0u));
    assert(log.pkts[2].data[0] == SUF_SMP_PAIRING_RANDOM);
    uint8_t srand_le[16], check_sconfirm_le[16];
    memcpy(srand_le, log.pkts[2].data + 1u, 16u);
    compute_peer_c1_le(srand_le, preq, pres, 1u, peer_addr, 1u, local_addr, check_sconfirm_le);
    assert(memcmp(sconfirm_le, check_sconfirm_le, 16u) == 0);

    /* Verify STK == s1(0, srand_be, mrand_be) reversed to LE. */
    uint8_t tk[16] = { 0 }, sr_be[16], mr_be[16], stk_be[16], stk_exp_le[16];
    suf_ble_reverse_bytes(sr_be, srand_le, 16u);
    suf_ble_reverse_bytes(mr_be, mrand_le, 16u);
    suf_smp_s1(tk, sr_be, mr_be, stk_be);
    suf_ble_reverse_bytes(stk_exp_le, stk_be, 16u);
    assert(stk.called && memcmp(stk.stk_le, stk_exp_le, 16u) == 0);

    /* Controller finishes encryption -> sends 0x06 EncInfo + 0x07 MasterId & stores slot 2. */
    log.count = 0u;
    suf_ble_hogp_on_encryption_change(&ble, true);
    assert(log.count == 2u);
    assert(log.pkts[0].data[0] == SUF_SMP_ENCRYPTION_INFO && log.pkts[0].len == 17u);
    assert(log.pkts[1].data[0] == SUF_SMP_MASTER_IDENT && log.pkts[1].len == 11u);
    assert(slots[2].valid && slots[2].addr_type == 1u);
    assert(memcmp(slots[2].bd_addr, peer_addr, 6u) == 0);
    assert(memcmp(slots[2].link_key, log.pkts[0].data + 1u, 16u) == 0);

    /* Master_Identification (0x07) matches deterministic suf_ble_hogp_derive_ediv_rand. */
    uint16_t exp_ediv = 0u;
    uint8_t exp_rand[8];
    uint16_t exp_ediv2 = 0u;
    uint8_t exp_rand2[8];
    suf_ble_hogp_derive_ediv_rand(log.pkts[0].data + 1u, peer_addr, &exp_ediv, exp_rand);
    suf_ble_hogp_derive_ediv_rand(log.pkts[0].data + 1u, peer_addr, &exp_ediv2, exp_rand2);
    assert(exp_ediv == exp_ediv2 && memcmp(exp_rand, exp_rand2, 8u) == 0);
    assert(read_le16(log.pkts[1].data + 1u) == exp_ediv);
    assert(memcmp(log.pkts[1].data + 3u, exp_rand, 8u) == 0);

    /* Bond lookup ignores Classic addr_type=0 slot with same address and enforces (EDIV, Rand). */
    uint8_t classic_key[16];
    memset(classic_key, 0xCC, 16u);
    assert(suf_bt_slot_save(slots, 0u, 0u, peer_addr, classic_key, SUF_PROFILE_SWITCH_PRO));
    uint8_t found_ltk[16];
    assert(suf_ble_hogp_lookup_ltk(slots, peer_addr, exp_ediv, exp_rand, found_ltk));
    assert(memcmp(found_ltk, log.pkts[0].data + 1u, 16u) == 0);

    uint8_t bad_rand[8];
    memcpy(bad_rand, exp_rand, 8u);
    bad_rand[0] ^= 0x01u;
    uint8_t zero_rand[8] = { 0 };
    assert(!suf_ble_hogp_lookup_ltk(slots, peer_addr, (uint16_t)(exp_ediv ^ 1u), exp_rand, found_ltk));
    assert(!suf_ble_hogp_lookup_ltk(slots, peer_addr, exp_ediv, bad_rand, found_ltk));
    assert(!suf_ble_hogp_lookup_ltk(slots, peer_addr, 0u, zero_rand, found_ltk));
    assert(!suf_ble_hogp_lookup_ltk(slots, peer_addr, exp_ediv, NULL, found_ltk));

    /* 4. Entropy failure during LTK distribution fails closed. */
    suf_ble_hogp_on_disconnect(&ble);
    suf_ble_hogp_on_connect(&ble, 1u, peer_addr);
    log.count = 0u;
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_SMP, preq, 7u, 0u));
    memcpy(pres, log.pkts[0].data, 7u);
    compute_peer_c1_le(mrand_le, preq, pres, 1u, peer_addr, 1u, local_addr, mcfm + 1u);
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_SMP, mcfm, 17u, 0u));
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_SMP, mrand_pdu, 17u, 0u));
    rng.fail = true;
    log.count = 0u;
    suf_ble_hogp_on_encryption_change(&ble, true);
    assert(log.pkts[0].data[0] == SUF_SMP_PAIRING_FAILED &&
           log.pkts[0].data[1] == SUF_SMP_ERR_NOT_SUPPORTED);
    g_tests_run++;
}

static void test_input_battery_rumble_and_signal(void) {
    suf_ble_hogp_t ble;
    tx_log_t log = {0};
    suf_haptics_ctx_t hap;
    const uint8_t peer[6] = { 1, 2, 3, 4, 5, 6 };

    suf_haptics_init(&hap);
    suf_ble_hogp_init(&ble, SUF_PROFILE_XINPUT, log_tx, &log, &hap, NULL, 0u);
    suf_ble_hogp_on_connect(&ble, 1u, peer);

    /* Connection Parameter Update Request (CID 0x0005, 7.5..11.25 ms, lat=0, to=400). */
    assert(suf_ble_hogp_request_conn_params(&ble));
    assert(log.pkts[0].cid == SUF_BLE_CID_SIGNAL && log.pkts[0].len == 12u);
    assert(log.pkts[0].data[0] == 0x12u && read_le16(log.pkts[0].data + 2u) == 8u);
    assert(read_le16(log.pkts[0].data + 4u) == 6u && read_le16(log.pkts[0].data + 6u) == 9u);
    assert(read_le16(log.pkts[0].data + 8u) == 0u && read_le16(log.pkts[0].data + 10u) == 400u);
    uint8_t cpr[6] = { 0x13u, log.pkts[0].data[1], 0x02u, 0x00u, 0x00u, 0x00u };
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_SIGNAL, cpr, sizeof(cpr), 10u));

    suf_input_state_t in;
    memset(&in, 0, sizeof(in));
    in.lx = 0;
    in.ly = 32767;
    in.rx = -32767;
    in.ry = 0;
    in.lt = 65535u;
    in.rt = 32768u;
    in.buttons = SUF_BTN_A | SUF_BTN_Y | SUF_BTN_R1 | SUF_BTN_MENU |
                 SUF_BTN_STADIA | SUF_BTN_CAPTURE | SUF_BTN_DPAD_UP | SUF_BTN_DPAD_RIGHT;

    /* Blocked while unencrypted / CCCD off. */
    assert(!suf_ble_hogp_send_input(&ble, &in, 10u));
    suf_ble_hogp_on_encryption_change(&ble, true);
    assert(!suf_ble_hogp_send_input(&ble, &in, 10u));

    /* Enable Input CCCD. */
    uint8_t cccd_in[5] = { 0x12u, 0x22u, 0x00u, 0x01u, 0x00u };
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_ATT, cccd_in, sizeof(cccd_in), 20u));
    log.count = 0u;
    assert(suf_ble_hogp_send_input(&ble, &in, 30u));
    assert(log.pkts[0].len == 19u && log.pkts[0].data[0] == 0x1Bu);
    assert(read_le16(log.pkts[0].data + 1u) == SUF_BLE_HDL_HID_IN_VAL);
    const uint8_t *p = log.pkts[0].data + 3u;
    assert(read_le16(p + 0u) == 32768u); /* LX center */
    assert(read_le16(p + 2u) == 1u);     /* LY up (inverted) */
    assert(read_le16(p + 4u) == 1u);     /* RX left */
    assert(read_le16(p + 6u) == 32768u); /* RY center */
    assert(read_le16(p + 8u) == 1023u);  /* LT 10-bit */
    assert(read_le16(p + 10u) == 512u);  /* RT 10-bit */
    assert(p[12] == 2u);                 /* NE = 2 in 1..8 hat encoding */
    assert(p[13] == ((1u << 0) | (1u << 4) | (1u << 7)));
    assert(p[14] == ((1u << 3) | (1u << 4)));
    assert(p[15] == 0x01u);              /* Share */

    /* Suspend via HID Control Point 0x2A4C blocks input until Exit Suspend (0x01). */
    uint8_t susp[4] = { 0x52u, 0x1Du, 0x00u, 0x00u };
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_ATT, susp, sizeof(susp), 40u));
    assert(!suf_ble_hogp_send_input(&ble, &in, 50u));
    susp[3] = 0x01u;
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_ATT, susp, sizeof(susp), 60u));
    assert(suf_ble_hogp_send_input(&ble, &in, 70u));

    /* Battery notifications: first sends, unchanged skipped, changed sends. */
    assert(!suf_ble_hogp_send_battery(&ble, 80u));
    uint8_t cccd_bat[5] = { 0x12u, 0x16u, 0x00u, 0x01u, 0x00u };
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_ATT, cccd_bat, sizeof(cccd_bat), 80u));
    log.count = 0u;
    assert(suf_ble_hogp_send_battery(&ble, 80u));
    assert(log.pkts[0].data[0] == 0x1Bu && read_le16(log.pkts[0].data + 1u) == SUF_BLE_HDL_BAS_LEVEL_VAL);
    assert(log.pkts[0].data[3] == 80u);
    assert(!suf_ble_hogp_send_battery(&ble, 80u));
    assert(suf_ble_hogp_send_battery(&ble, 79u));
    assert(log.pkts[1].data[3] == 79u);

    /* Xbox BLE 8-byte rumble Write_Cmd -> haptics. */
    uint8_t rmb[11] = { 0x52u, 0x25u, 0x00u, 0x0Cu, 90u, 90u, 50u, 100u, 20u, 0u, 0u };
    /* mask=0x0C enables heavy(50) and light(100), ignoring LT/RT(90). */
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_ATT, rmb, sizeof(rmb), 90u));
    assert(hap.raw_left == (uint16_t)((50u * 65535u) / 100u));
    assert(hap.raw_right == 65535u);

    /* Universal HID 15-byte input notification + 4-byte rumble output. */
    suf_ble_hogp_init(&ble, SUF_PROFILE_UNIVERSAL_HID, log_tx, &log, &hap, NULL, 0u);
    suf_ble_hogp_on_connect(&ble, 1u, peer);
    suf_ble_hogp_on_encryption_change(&ble, true);
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_ATT, cccd_in, sizeof(cccd_in), 100u));
    log.count = 0u;
    assert(suf_ble_hogp_send_input(&ble, &in, 110u));
    assert(log.pkts[0].len == 18u && log.pkts[0].data[0] == 0x1Bu);
    assert(log.pkts[0].data[3] == (uint8_t)(in.buttons & 0xFFu));
    uint8_t urmb[7] = { 0x52u, 0x25u, 0x00u, 0x34u, 0x12u, 0x78u, 0x56u };
    assert(suf_ble_hogp_rx_l2cap(&ble, SUF_BLE_CID_ATT, urmb, sizeof(urmb), 120u));
    assert(hap.raw_left == 0x1234u && hap.raw_right == 0x5678u);
    g_tests_run++;
}

int main(void) {
    assert(sizeof(suf_ble_hogp_t) <= 1024u);
    test_fips197_aes128();
    test_smp_vectors_c1_s1();
    test_adv_scan_rsp_and_props();
    test_gatt_discovery_and_blob();
    test_encryption_gate();
    test_smp_bonding_and_fail_closed();
    test_input_battery_rumble_and_signal();
    printf("BLE HOGP tests passed (%u suites, sizeof(suf_ble_hogp_t)=%zu)\n",
           g_tests_run, sizeof(suf_ble_hogp_t));
    return 0;
}
