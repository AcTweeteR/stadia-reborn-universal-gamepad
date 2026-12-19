/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../../firmware/bluetooth/bt_protocol.h"
#include "../../firmware/bluetooth/hci_dispatch.h"
#include "../../firmware/bluetooth/l2cap_classic.h"

typedef struct {
    uint8_t cmds[32][260];
    size_t lens[32];
    size_t count;
    int fail_code;
} mock_tx_t;

typedef struct {
    unsigned classic_conn_count;
    unsigned le_conn_count;
    unsigned disc_count;
    unsigned sec_count;
    unsigned hw_err_count;
    unsigned slot_upd_count;
    unsigned nocp_count;
    uint16_t last_handle;
    uint8_t last_addr[6];
    uint8_t last_addr_type;
    uint8_t last_reason;
    bool last_auth;
    bool last_enc;
    uint8_t last_hw_err;
    uint8_t last_slot_idx;
    bool nocp_return;
} mock_cb_t;

static int mock_uart_tx(void *ctx, const uint8_t *data, size_t len) {
    mock_tx_t *t = (mock_tx_t *)ctx;
    if (t->fail_code != 0) {
        return t->fail_code;
    }
    assert(t->count < 32u && len <= sizeof(t->cmds[0]));
    memcpy(t->cmds[t->count], data, len);
    t->lens[t->count++] = len;
    return 0;
}

static uint16_t cmd_opcode(const mock_tx_t *t, size_t idx) {
    assert(idx < t->count && t->lens[idx] >= 4u && t->cmds[idx][0] == 0x01u);
    assert(t->lens[idx] == (size_t)(4u + t->cmds[idx][3]));
    return suf_read_le16(t->cmds[idx] + 1);
}

static void on_classic_conn(void *ctx, uint16_t handle, const uint8_t bd_addr[6]) {
    mock_cb_t *c = (mock_cb_t *)ctx;
    c->classic_conn_count++;
    c->last_handle = handle;
    memcpy(c->last_addr, bd_addr, 6u);
}

static void on_le_conn(void *ctx, uint16_t handle, uint8_t addr_type, const uint8_t bd_addr[6]) {
    mock_cb_t *c = (mock_cb_t *)ctx;
    c->le_conn_count++;
    c->last_handle = handle;
    c->last_addr_type = addr_type;
    memcpy(c->last_addr, bd_addr, 6u);
}

static void on_disc(void *ctx, uint16_t handle, uint8_t reason) {
    mock_cb_t *c = (mock_cb_t *)ctx;
    c->disc_count++;
    c->last_handle = handle;
    c->last_reason = reason;
}

static void on_sec(void *ctx, uint16_t handle, bool authenticated, bool encrypted) {
    mock_cb_t *c = (mock_cb_t *)ctx;
    c->sec_count++;
    c->last_handle = handle;
    c->last_auth = authenticated;
    c->last_enc = encrypted;
}

static void on_hw_err(void *ctx, uint8_t code) {
    mock_cb_t *c = (mock_cb_t *)ctx;
    c->hw_err_count++;
    c->last_hw_err = code;
}

static void on_slot_upd(void *ctx, uint8_t slot_idx) {
    mock_cb_t *c = (mock_cb_t *)ctx;
    c->slot_upd_count++;
    c->last_slot_idx = slot_idx;
}

static bool on_nocp(void *ctx, const uint8_t *event, size_t len) {
    mock_cb_t *c = (mock_cb_t *)ctx;
    assert(event != NULL && len >= 3u && event[0] == 0x13u);
    c->nocp_count++;
    return c->nocp_return;
}

static const suf_hci_dispatch_cb_t k_cbs = {
    on_classic_conn,
    on_le_conn,
    on_disc,
    on_sec,
    on_hw_err,
    on_slot_upd,
    on_nocp
};

static void send_cc(
    suf_hci_dispatch_t *d,
    uint8_t credits,
    uint16_t opcode,
    uint8_t status,
    const uint8_t *extra,
    uint8_t extra_len,
    uint32_t now_ms) {
    uint8_t evt[32];
    evt[0] = 0x0Eu;
    evt[1] = (uint8_t)(4u + extra_len);
    evt[2] = credits;
    suf_write_le16(evt + 3, opcode);
    evt[5] = status;
    if (extra_len > 0u) {
        memcpy(evt + 6, extra, extra_len);
    }
    assert(suf_hci_dispatch_event(d, evt, (size_t)(6u + extra_len), now_ms));
}

static void run_common_cfg(suf_hci_dispatch_t *d, mock_tx_t *tx, uint32_t *t, bool ble_mode) {
    static const uint16_t k_ops[11] = {
        SUF_HCI_OP_READ_BD_ADDR,
        SUF_HCI_OP_READ_BUFFER_SIZE,
        SUF_HCI_OP_READ_LOCAL_FEATURES,
        SUF_HCI_OP_SET_EVENT_MASK,
        SUF_HCI_OP_WRITE_SSP_MODE,
        SUF_HCI_OP_WRITE_DEF_LINK_POL,
        SUF_HCI_OP_WRITE_CLASS_OF_DEV,
        SUF_HCI_OP_WRITE_LOCAL_NAME,
        SUF_HCI_OP_WRITE_LE_HOST_SUPP,
        SUF_HCI_OP_LE_SET_EVENT_MASK,
        SUF_HCI_OP_LE_READ_BUFFER_SIZE
    };
    const uint8_t bd[6] = { 0x66, 0x55, 0x44, 0x33, 0x22, 0x11 };
    const uint8_t bufs[7] = { 0xFD, 0x03, 0x3C, 0x07, 0x00, 0x04, 0x00 }; /* ACL MTU 1021, 7 pkts */
    const uint8_t feat[8] = { 0xFF, 0xFE, 0x8F, 0xFE, 0xDB, 0xFF, 0x7B, 0x87 };
    const uint8_t le_buf[3] = { 0xFB, 0x00, 0x0F }; /* LE MTU 251, 15 pkts */

    assert(suf_hci_dispatch_start_config(d, *t));
    assert(d->cfg_state == SUF_HCI_CFG_RUNNING);
    for (size_t i = 0; i < 11u; i++) {
        assert(tx->count == i + 1u);
        assert(cmd_opcode(tx, i) == k_ops[i]);
        if (i == 6u) {
            assert(tx->cmds[i][3] == 3u);
            assert(tx->cmds[i][4] == 0x08u && tx->cmds[i][5] == 0x25u && tx->cmds[i][6] == 0x00u);
        } else if (i == 7u) {
            assert(tx->cmds[i][3] == 248u);
            if (ble_mode) {
                assert(strcmp((const char *)(tx->cmds[i] + 4), SUF_XBOX_BLE_NAME) == 0);
            } else {
                assert(strcmp((const char *)(tx->cmds[i] + 4), "Stadia Universal") == 0);
            }
            assert(tx->cmds[i][4 + 247] == 0u);
        }
        *t += 10u;
        if (i == 0u) send_cc(d, 1u, k_ops[i], 0u, bd, sizeof(bd), *t);
        else if (i == 1u) send_cc(d, 1u, k_ops[i], 0u, bufs, sizeof(bufs), *t);
        else if (i == 2u) send_cc(d, 1u, k_ops[i], 0u, feat, sizeof(feat), *t);
        else if (i == 10u) send_cc(d, 1u, k_ops[i], 0u, le_buf, sizeof(le_buf), *t);
        else send_cc(d, 1u, k_ops[i], 0u, NULL, 0u, *t);
        assert(suf_hci_dispatch_tick(d, *t));
    }
    assert(memcmp(d->bd_addr, bd, 6u) == 0);
    assert(d->classic_acl_mtu == 1021u && d->classic_acl_credits == 7u);
    assert(memcmp(d->local_features, feat, 8u) == 0);
    assert(d->le_acl_mtu == 251u && d->le_acl_credits == 15u);
}

static void test_opcodes_and_slots(void) {
    assert(SUF_HCI_OP_WRITE_AUTH_ENABLE == 0x0C20u);
    assert(SUF_HCI_OP_WRITE_CLASS_OF_DEV == 0x0C24u);
    assert(SUF_HCI_OP_CREATE_CONN == 0x0405u);
    assert(SUF_HCI_OP_DISCONNECT == 0x0406u);
    assert(SUF_HCI_OP_ACCEPT_CONN_REQ == 0x0409u);
    assert(SUF_HCI_OP_LINK_KEY_RPLY == 0x040Bu);
    assert(SUF_HCI_OP_LINK_KEY_NEG_RPLY == 0x040Cu);
    assert(SUF_HCI_OP_AUTH_REQUESTED == 0x0411u);
    assert(SUF_HCI_OP_SET_CONN_ENCRYPT == 0x0413u);
    assert(SUF_HCI_OP_IO_CAP_RPLY == 0x042Bu);
    assert(SUF_HCI_OP_USER_CONFIRM_RPLY == 0x042Cu);
    assert(SUF_HCI_OP_SET_EVENT_MASK == 0x0C01u);
    assert(SUF_HCI_OP_RESET == 0x0C03u);
    assert(SUF_HCI_OP_WRITE_LOCAL_NAME == 0x0C13u);
    assert(SUF_HCI_OP_WRITE_SSP_MODE == 0x0C56u);
    assert(SUF_HCI_OP_WRITE_LE_HOST_SUPP == 0x0C6Du);
    assert(SUF_HCI_OP_READ_LOCAL_FEATURES == 0x1003u);
    assert(SUF_HCI_OP_READ_BUFFER_SIZE == 0x1005u);
    assert(SUF_HCI_OP_READ_BD_ADDR == 0x1009u);
    assert(SUF_HCI_OP_LE_SET_EVENT_MASK == 0x2001u);
    assert(SUF_HCI_OP_LE_READ_BUFFER_SIZE == 0x2002u);
    assert(SUF_HCI_OP_LE_SET_ADV_PARAMS == 0x2006u);
    assert(SUF_HCI_OP_LE_SET_ADV_ENABLE == 0x200Au);
    assert(SUF_HCI_OP_LE_LTK_RPLY == 0x201Au);
    assert(SUF_HCI_OP_LE_LTK_NEG_RPLY == 0x201Bu);

    suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT];
    memset(slots, 0, sizeof(slots));
    const uint8_t a1[6] = { 1, 2, 3, 4, 5, 6 };
    const uint8_t a2[6] = { 6, 5, 4, 3, 2, 1 };
    const uint8_t k[16] = { 0xA0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
    assert(suf_bt_slot_save(slots, 0u, 0u, a1, k, SUF_PROFILE_UNIVERSAL_HID));
    assert(suf_bt_slot_save(slots, 2u, 1u, a2, k, SUF_PROFILE_XINPUT));
    assert(suf_bt_slot_find_by_addr(slots, 0u, a1) == 0);
    assert(suf_bt_slot_find_by_addr(slots, 1u, a1) == -1);
    assert(suf_bt_slot_find_by_addr(slots, 1u, a2) == 2);
    assert(suf_bt_slot_find_by_addr(slots, 2u, a2) == -1);
    assert(suf_bt_slot_find_by_addr(NULL, 0u, a1) == -1);
    suf_bt_slot_clear_all(slots);
    assert(suf_bt_slot_find_by_addr(slots, 0u, a1) == -1);
    assert(suf_bt_slot_find_by_addr(slots, 1u, a2) == -1);
}

static void test_classic_and_ble_config(void) {
    suf_hci_dispatch_t d;
    mock_tx_t tx = {0};
    mock_cb_t cb = { .nocp_return = true };
    suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT] = {0};
    uint8_t active = 0u;
    uint32_t t = 100u;

    assert(sizeof(suf_hci_dispatch_t) <= 1024u);
    suf_hci_dispatch_init(&d, mock_uart_tx, &tx, slots, &active, &k_cbs, &cb);
    suf_hci_dispatch_configure_identity(&d, false, "Stadia Universal", NULL, 0u, NULL, 0u);
    run_common_cfg(&d, &tx, &t, false);
    assert(tx.count == 12u);
    assert(cmd_opcode(&tx, 11u) == SUF_HCI_OP_WRITE_SCAN_ENABLE);
    assert(tx.cmds[11][4] == 0x03u);
    send_cc(&d, 1u, SUF_HCI_OP_WRITE_SCAN_ENABLE, 0u, NULL, 0u, t + 5u);
    assert(d.cfg_state == SUF_HCI_CFG_READY && !d.fault);

    /* BLE config sequence with zero-credit stall and opcode==0 grant. */
    memset(&tx, 0, sizeof(tx));
    suf_hci_dispatch_init(&d, mock_uart_tx, &tx, slots, &active, &k_cbs, &cb);
    uint8_t adv[31], scan[31];
    size_t adv_len = suf_bt_build_xbox_ble_adv(adv, sizeof(adv));
    size_t scan_len = suf_bt_build_xbox_ble_scan_rsp(scan, sizeof(scan));
    suf_hci_dispatch_configure_identity(&d, true, SUF_XBOX_BLE_NAME, adv, (uint8_t)adv_len, scan, (uint8_t)scan_len);
    t = 0u;
    run_common_cfg(&d, &tx, &t, true);
    assert(cmd_opcode(&tx, 11u) == SUF_HCI_OP_LE_SET_ADV_PARAMS);
    assert(tx.cmds[11][3] == 15u && tx.cmds[11][8] == 0x00u);
    send_cc(&d, 0u, SUF_HCI_OP_LE_SET_ADV_PARAMS, 0u, NULL, 0u, t + 5u);
    assert(suf_hci_dispatch_tick(&d, t + 6u) && tx.count == 12u); /* stalled on 0 credits */
    const uint8_t grant[] = { 0x0Eu, 3u, 1u, 0x00u, 0x00u };
    assert(suf_hci_dispatch_event(&d, grant, sizeof(grant), t + 7u));
    assert(suf_hci_dispatch_tick(&d, t + 8u) && tx.count == 13u);
    assert(cmd_opcode(&tx, 12u) == SUF_HCI_OP_LE_SET_ADV_DATA && tx.cmds[12][3] == 32u);
    assert(tx.cmds[12][4] == adv_len && memcmp(tx.cmds[12] + 5, adv, adv_len) == 0);
    send_cc(&d, 1u, SUF_HCI_OP_LE_SET_ADV_DATA, 0u, NULL, 0u, t + 9u);
    assert(suf_hci_dispatch_tick(&d, t + 10u) && tx.count == 14u);
    assert(cmd_opcode(&tx, 13u) == SUF_HCI_OP_LE_SET_SCAN_RSP && tx.cmds[13][3] == 32u);
    assert(tx.cmds[13][4] == scan_len && memcmp(tx.cmds[13] + 5, scan, scan_len) == 0);
    send_cc(&d, 1u, SUF_HCI_OP_LE_SET_SCAN_RSP, 0u, NULL, 0u, t + 11u);
    assert(suf_hci_dispatch_tick(&d, t + 12u) && tx.count == 15u);
    assert(cmd_opcode(&tx, 14u) == SUF_HCI_OP_LE_SET_ADV_ENABLE && tx.cmds[14][4] == 1u);
    send_cc(&d, 1u, SUF_HCI_OP_LE_SET_ADV_ENABLE, 0u, NULL, 0u, t + 13u);
    assert(d.cfg_state == SUF_HCI_CFG_READY && !d.fault);
}

static void test_classic_events_and_security(void) {
    suf_hci_dispatch_t d;
    mock_tx_t tx = {0};
    mock_cb_t cb = { .nocp_return = true };
    suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT] = {0};
    uint8_t active = 1u;
    const uint8_t peer[6] = { 0xDE, 0xAD, 0xBE, 0xEF, 0x01, 0x02 };
    const uint8_t key[16] = { 1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16 };

    suf_hci_dispatch_init(&d, mock_uart_tx, &tx, slots, &active, &k_cbs, &cb);

    /* Connection Request (0x04) -> Accept_Conn_Req role=slave (0x01) */
    const uint8_t conn_req[] = { 0x04u, 10u, 0xDE,0xAD,0xBE,0xEF,0x01,0x02, 0x08,0x25,0x00, 0x01u };
    assert(suf_hci_dispatch_event(&d, conn_req, sizeof(conn_req), 1u));
    assert(suf_hci_dispatch_tick(&d, 2u) && cmd_opcode(&tx, 0u) == SUF_HCI_OP_ACCEPT_CONN_REQ);
    assert(tx.cmds[0][10] == 0x01u);
    const uint8_t cs_ok[] = { 0x0Fu, 4u, 0x00u, 1u, 0x09u, 0x04u };
    assert(suf_hci_dispatch_event(&d, cs_ok, sizeof(cs_ok), 3u));

    /* Connection Complete (0x03) */
    const uint8_t conn_ok[] = { 0x03u, 11u, 0x00u, 0x42u, 0x00u, 0xDE,0xAD,0xBE,0xEF,0x01,0x02, 0x01u, 0x00u };
    assert(suf_hci_dispatch_event(&d, conn_ok, sizeof(conn_ok), 4u));
    assert(d.link_type == SUF_HCI_LINK_CLASSIC && d.link_handle == 0x0042u);
    assert(cb.classic_conn_count == 1u && cb.last_handle == 0x0042u);

    /* Link Key Request miss -> neg reply */
    uint8_t lkr[8] = { 0x17u, 6u };
    memcpy(lkr + 2, peer, 6u);
    assert(suf_hci_dispatch_event(&d, lkr, sizeof(lkr), 5u));
    assert(suf_hci_dispatch_tick(&d, 6u) && cmd_opcode(&tx, 1u) == SUF_HCI_OP_LINK_KEY_NEG_RPLY);
    send_cc(&d, 1u, SUF_HCI_OP_LINK_KEY_NEG_RPLY, 0u, NULL, 0u, 7u);

    /* SSP IO Cap Request + Response + User Confirmation + SSP Complete */
    uint8_t io_req[8] = { 0x31u, 6u };
    memcpy(io_req + 2, peer, 6u);
    assert(suf_hci_dispatch_event(&d, io_req, sizeof(io_req), 8u));
    assert(suf_hci_dispatch_tick(&d, 9u) && cmd_opcode(&tx, 2u) == SUF_HCI_OP_IO_CAP_RPLY);
    assert(tx.cmds[2][10] == 0x03u && tx.cmds[2][11] == 0x00u && tx.cmds[2][12] == 0x04u);
    send_cc(&d, 1u, SUF_HCI_OP_IO_CAP_RPLY, 0u, NULL, 0u, 10u);

    const uint8_t io_rsp[11] = { 0x32u, 9u, 0,0,0,0,0,0, 3,0,4 };
    assert(suf_hci_dispatch_event(&d, io_rsp, sizeof(io_rsp), 11u));
    uint8_t uc_req[12] = { 0x33u, 10u };
    memcpy(uc_req + 2, peer, 6u);
    assert(suf_hci_dispatch_event(&d, uc_req, sizeof(uc_req), 12u));
    assert(suf_hci_dispatch_tick(&d, 13u) && cmd_opcode(&tx, 3u) == SUF_HCI_OP_USER_CONFIRM_RPLY);
    send_cc(&d, 1u, SUF_HCI_OP_USER_CONFIRM_RPLY, 0u, NULL, 0u, 14u);
    uint8_t ssp_done[9] = { 0x36u, 7u, 0u };
    memcpy(ssp_done + 3, peer, 6u);
    assert(suf_hci_dispatch_event(&d, ssp_done, sizeof(ssp_done), 15u));

    /* Link Key Notification (0x18) saves to active slot (1) */
    uint8_t lkn[25] = { 0x18u, 23u };
    memcpy(lkn + 2, peer, 6u);
    memcpy(lkn + 8, key, 16u);
    lkn[24] = 0x04u;
    assert(suf_hci_dispatch_event(&d, lkn, sizeof(lkn), 16u));
    assert(cb.slot_upd_count == 1u && cb.last_slot_idx == 1u);
    assert(suf_bt_slot_find_by_addr(slots, 0u, peer) == 1);

    /* Link Key Request hit -> reply with saved key */
    assert(suf_hci_dispatch_event(&d, lkr, sizeof(lkr), 17u));
    assert(suf_hci_dispatch_tick(&d, 18u) && cmd_opcode(&tx, 4u) == SUF_HCI_OP_LINK_KEY_RPLY);
    assert(memcmp(tx.cmds[4] + 10, key, 16u) == 0);
    send_cc(&d, 1u, SUF_HCI_OP_LINK_KEY_RPLY, 0u, NULL, 0u, 19u);

    /* Auth (0x06) and Encryption Change (0x08) */
    const uint8_t auth_ok[] = { 0x06u, 3u, 0u, 0x42u, 0u };
    const uint8_t enc_ok[] = { 0x08u, 4u, 0u, 0x42u, 0u, 0x01u };
    assert(suf_hci_dispatch_event(&d, auth_ok, sizeof(auth_ok), 20u));
    assert(d.authenticated && !d.encrypted && cb.sec_count == 1u);
    assert(suf_hci_dispatch_event(&d, enc_ok, sizeof(enc_ok), 21u));
    assert(d.authenticated && d.encrypted && cb.sec_count == 2u && cb.last_enc);

    /* Disconnect clears stale security state before handle reuse */
    const uint8_t disc[] = { 0x05u, 4u, 0u, 0x42u, 0u, 0x13u };
    assert(suf_hci_dispatch_event(&d, disc, sizeof(disc), 22u));
    assert(d.link_type == SUF_HCI_LINK_NONE && !d.authenticated && !d.encrypted && cb.disc_count == 1u);
    assert(suf_hci_dispatch_event(&d, conn_ok, sizeof(conn_ok), 23u));
    assert(!d.authenticated && !d.encrypted && d.link_handle == 0x0042u);

    /* Helper commands */
    assert(suf_hci_dispatch_page_peer(&d, peer));
    assert(suf_hci_dispatch_tick(&d, 24u) && cmd_opcode(&tx, 5u) == SUF_HCI_OP_CREATE_CONN);
    const uint8_t cs_page[] = { 0x0Fu, 4u, 0x00u, 1u, 0x05u, 0x04u };
    assert(suf_hci_dispatch_event(&d, cs_page, sizeof(cs_page), 25u));
    assert(suf_hci_dispatch_disconnect(&d, 0x13u));
    assert(suf_hci_dispatch_tick(&d, 26u) && cmd_opcode(&tx, 6u) == SUF_HCI_OP_DISCONNECT);
    assert(suf_hci_dispatch_event(&d, (const uint8_t[]){ 0x0Fu, 4u, 0x00u, 1u, 0x06u, 0x04u }, 6u, 27u));
    assert(suf_hci_dispatch_set_scan_enable(&d, 0x00u));
    assert(suf_hci_dispatch_tick(&d, 28u) && cmd_opcode(&tx, 7u) == SUF_HCI_OP_WRITE_SCAN_ENABLE);
}

static void test_le_meta_and_faults(void) {
    suf_hci_dispatch_t d;
    mock_tx_t tx = {0};
    mock_cb_t cb = { .nocp_return = true };
    suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT] = {0};
    uint8_t active = 0u;
    const uint8_t le_peer[6] = { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66 };
    const uint8_t ltk[16] = { 0xF0, 1,2,3,4,5,6,7,8,9,10,11,12,13,14,15 };

    suf_hci_dispatch_init(&d, mock_uart_tx, &tx, slots, &active, &k_cbs, &cb);
    suf_hci_dispatch_set_adv_enable(&d, false);
    assert(suf_hci_dispatch_tick(&d, 1u) && cmd_opcode(&tx, 0u) == SUF_HCI_OP_LE_SET_ADV_ENABLE);
    send_cc(&d, 1u, SUF_HCI_OP_LE_SET_ADV_ENABLE, 0u, NULL, 0u, 2u);

    /* LE Connection Complete (0x01) + LTK miss */
    uint8_t le_cc[21] = { 0x3Eu, 19u, 0x01u, 0x00u, 0x50u, 0x00u, 0x01u, 0x01u };
    memcpy(le_cc + 8, le_peer, 6u);
    assert(suf_hci_dispatch_event(&d, le_cc, sizeof(le_cc), 3u));
    assert(d.link_type == SUF_HCI_LINK_BLE && d.link_handle == 0x0050u && cb.le_conn_count == 1u);
    const uint8_t ltk_req[15] = { 0x3Eu, 13u, 0x05u, 0x50u, 0x00u };
    assert(suf_hci_dispatch_event(&d, ltk_req, sizeof(ltk_req), 4u));
    assert(suf_hci_dispatch_tick(&d, 5u) && cmd_opcode(&tx, 1u) == SUF_HCI_OP_LE_LTK_NEG_RPLY);
    send_cc(&d, 1u, SUF_HCI_OP_LE_LTK_NEG_RPLY, 0u, NULL, 0u, 6u);

    /* LE Enhanced Connection Complete (0x0A) with identity random (3 -> 1) + LTK hit */
    assert(suf_bt_slot_save(slots, 3u, 1u, le_peer, ltk, SUF_PROFILE_XINPUT));
    uint8_t le_ecc[33] = { 0x3Eu, 31u, 0x0Au, 0x00u, 0x51u, 0x00u, 0x01u, 0x03u };
    memcpy(le_ecc + 8, le_peer, 6u);
    assert(suf_hci_dispatch_event(&d, le_ecc, sizeof(le_ecc), 7u));
    assert(d.link_handle == 0x0051u && d.peer_addr_type == 1u && cb.le_conn_count == 2u);
    const uint8_t ltk_req2[15] = { 0x3Eu, 13u, 0x05u, 0x51u, 0x00u };
    assert(suf_hci_dispatch_event(&d, ltk_req2, sizeof(ltk_req2), 8u));
    assert(suf_hci_dispatch_tick(&d, 9u) && cmd_opcode(&tx, 2u) == SUF_HCI_OP_LE_LTK_RPLY);
    assert(memcmp(tx.cmds[2] + 6, ltk, 16u) == 0);
    send_cc(&d, 1u, SUF_HCI_OP_LE_LTK_RPLY, 0u, NULL, 0u, 10u);

    /* Unknown event + truncated/malformed event rejection */
    const uint8_t unk[] = { 0x77u, 2u, 0xAAu, 0xBBu };
    assert(suf_hci_dispatch_event(&d, unk, sizeof(unk), 11u) && d.unknown_event_count == 1u);
    assert(!suf_hci_dispatch_event(&d, unk, 2u, 11u));
    assert(!suf_hci_dispatch_event(&d, (const uint8_t[]){ 0x03u, 4u, 0, 0, 0, 0 }, 6u, 11u));
    assert(!suf_hci_dispatch_event(&d, (const uint8_t[]){ 0x13u, 3u, 1u, 0x51u, 0u }, 5u, 11u));
    assert(!suf_hci_dispatch_event(&d, (const uint8_t[]){ 0x3Eu, 0u }, 2u, 11u));

    /* NOCP credit recovery and overflow fault */
    const uint8_t nocp[] = { 0x13u, 5u, 1u, 0x51u, 0x00u, 1u, 0u };
    assert(suf_hci_dispatch_event(&d, nocp, sizeof(nocp), 12u) && cb.nocp_count == 1u);
    cb.nocp_return = false;
    assert(!suf_hci_dispatch_event(&d, nocp, sizeof(nocp), 13u) && d.fault && d.fault_reason == SUF_HCI_FAULT_NOCP);

    /* Command Complete error during config */
    memset(&tx, 0, sizeof(tx));
    suf_hci_dispatch_init(&d, mock_uart_tx, &tx, slots, &active, &k_cbs, &cb);
    assert(suf_hci_dispatch_start_config(&d, 10u));
    send_cc(&d, 1u, SUF_HCI_OP_READ_BD_ADDR, 0x0Cu, NULL, 0u, 11u);
    assert(d.cfg_state == SUF_HCI_CFG_FAILED && d.fault && d.last_hci_status == 0x0Cu);

    /* Command Status error */
    memset(&tx, 0, sizeof(tx));
    suf_hci_dispatch_init(&d, mock_uart_tx, &tx, slots, &active, &k_cbs, &cb);
    assert(suf_hci_dispatch_start_config(&d, 10u));
    const uint8_t cs_err[] = { 0x0Fu, 4u, 0x01u, 1u, 0x09u, 0x10u };
    assert(suf_hci_dispatch_event(&d, cs_err, sizeof(cs_err), 12u));
    assert(d.fault && d.fault_reason == SUF_HCI_FAULT_CMD_STATUS && d.last_hci_status == 0x01u);

    /* Command timeout (with uint32 wrap-around) */
    memset(&tx, 0, sizeof(tx));
    suf_hci_dispatch_init(&d, mock_uart_tx, &tx, slots, &active, &k_cbs, &cb);
    assert(suf_hci_dispatch_start_config(&d, 0xFFFFFF00u));
    assert(suf_hci_dispatch_tick(&d, 0x00000100u)); /* 512 ms elapsed */
    assert(!suf_hci_dispatch_tick(&d, 0x00000300u)); /* 1024 ms elapsed */
    assert(d.fault && d.fault_reason == SUF_HCI_FAULT_TIMEOUT);

    /* Hardware Error tears down active link */
    memset(&tx, 0, sizeof(tx));
    memset(&cb, 0, sizeof(cb));
    suf_hci_dispatch_init(&d, mock_uart_tx, &tx, slots, &active, &k_cbs, &cb);
    assert(suf_hci_dispatch_event(&d, le_cc, sizeof(le_cc), 1u));
    const uint8_t hw_err[] = { 0x10u, 1u, 0x42u };
    assert(suf_hci_dispatch_event(&d, hw_err, sizeof(hw_err), 2u));
    assert(d.fault && d.fault_reason == SUF_HCI_FAULT_HW_ERROR && d.controller_error_code == 0x42u);
    assert(d.link_type == SUF_HCI_LINK_NONE && cb.hw_err_count == 1u && cb.last_hw_err == 0x42u && cb.disc_count == 1u);
}

typedef struct {
    uint8_t frames[16][48];
    size_t lens[16];
    size_t count;
} l2cap_wire_t;

static bool l2cap_tx(void *ctx, uint16_t cid, const uint8_t *pdu, size_t len) {
    l2cap_wire_t *w = (l2cap_wire_t *)ctx;
    assert(cid == SUF_CLASSIC_SIGNAL_CID && w->count < 16u && len <= 48u);
    memcpy(w->frames[w->count], pdu, len);
    w->lens[w->count++] = len;
    return true;
}

static void test_l2cap_outbound(void) {
    suf_classic_link_t link;
    l2cap_wire_t w = {0};

    /* Unauthorized and SDP PSM rejected */
    suf_classic_link_init(&link, l2cap_tx, &w);
    assert(!suf_classic_connect(&link, SUF_CLASSIC_HID_CONTROL_PSM, 0u));
    suf_classic_set_hid_authorized(&link, true);
    assert(!suf_classic_connect(&link, SUF_CLASSIC_SDP_PSM, 0u));
    assert(w.count == 0u);

    /* Outbound HID Control: Pending extends timeout, Success sends CONFIG */
    assert(suf_classic_connect(&link, SUF_CLASSIC_HID_CONTROL_PSM, 100u));
    assert(w.count == 1u && w.frames[0][0] == 0x02u && w.frames[0][1] == 0x01u);
    assert(suf_read_le16(w.frames[0] + 4) == SUF_CLASSIC_HID_CONTROL_PSM);
    assert(suf_read_le16(w.frames[0] + 6) == 0x0041u);
    assert(!suf_classic_connect(&link, SUF_CLASSIC_HID_CONTROL_PSM, 101u));

    const uint8_t pending[] = { 0x03u, 0x01u, 8u, 0u, 0x55u, 0x00u, 0x41u, 0x00u, 0x01u, 0x00u, 0x00u, 0x00u };
    assert(suf_classic_signal(&link, pending, sizeof(pending), 3500u));
    assert(suf_classic_tick(&link, 5000u)); /* extended from 3500 -> deadline 7500 */

    const uint8_t success[] = { 0x03u, 0x01u, 8u, 0u, 0x55u, 0x00u, 0x41u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u };
    assert(suf_classic_signal(&link, success, sizeof(success), 5001u));
    assert(w.count == 2u && w.frames[1][0] == 0x04u);
    assert(suf_read_le16(w.frames[1] + 4) == 0x0055u);
    assert(suf_read_le16(w.frames[1] + 10) == 672u);

    /* Duplicate peer CID rejected on Interrupt channel */
    assert(suf_classic_connect(&link, SUF_CLASSIC_HID_INTERRUPT_PSM, 5002u));
    uint8_t intr_id = w.frames[2][1];
    const uint8_t dup_cid[] = { 0x03u, intr_id, 8u, 0u, 0x55u, 0x00u, 0x42u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u };
    assert(!suf_classic_signal(&link, dup_cid, sizeof(dup_cid), 5003u));

    /* Rejected CONNECT_RSP clears slot cleanly */
    assert(suf_classic_connect(&link, SUF_CLASSIC_HID_INTERRUPT_PSM, 5004u));
    intr_id = w.frames[3][1];
    const uint8_t rej[] = { 0x03u, intr_id, 8u, 0u, 0x00u, 0x00u, 0x42u, 0x00u, 0x04u, 0x00u, 0x00u, 0x00u };
    assert(suf_classic_signal(&link, rej, sizeof(rej), 5005u));
    assert(suf_classic_connect(&link, SUF_CLASSIC_HID_INTERRUPT_PSM, 5006u));

    /* Outbound timeout faults the link */
    assert(!suf_classic_tick(&link, 5006u + 4000u));
    assert(link.fault);
}

int main(void) {
    test_opcodes_and_slots();
    test_classic_and_ble_config();
    test_classic_events_and_security();
    test_le_meta_and_faults();
    test_l2cap_outbound();
    printf("HCI dispatch & outbound L2CAP tests passed (sizeof(suf_hci_dispatch_t)=%zu)\n",
           sizeof(suf_hci_dispatch_t));
    return 0;
}
