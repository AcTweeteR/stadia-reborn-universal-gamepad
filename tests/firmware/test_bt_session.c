/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../../firmware/bluetooth/ble_crypto.h"
#include "../../firmware/bluetooth/bt_runtime.h"

/* Minimal valid BCM43458F HCD blob: one Write_RAM + Launch_RAM. */
static const uint8_t k_test_hcd[] = {
    0x4Cu, 0xFCu, 0x06u, 0x00u, 0x00u, 0x20u, 0x00u, 0xDEu, 0xADu,
    0x4Eu, 0xFCu, 0x04u, 0x00u, 0x00u, 0x20u, 0x00u
};

#define SIM_BUF_CAP 8192u
#define SIM_MAX_PKTS 128u
#define SIM_PKT_CAP 768u

typedef struct {
    uint8_t data[SIM_PKT_CAP];
    size_t len;
} sim_pkt_t;

typedef struct {
    /* Transport counters & knobs. */
    bool hcd_present;
    const uint8_t *hcd_ptr;
    size_t hcd_size;
    bool inject_uart_rx_err;
    bool split_partial_after_boot;
    bool partial_tail_sent;
    uint32_t uart_init_calls;
    uint32_t reset_radio_calls;
    uint32_t power_off_calls;
    uint32_t uart_rx_calls;
    uint32_t uart_tx_calls;
    uint8_t entropy_seed;

    /* Host RX queue (bytes flowing controller -> runtime). */
    uint8_t rx_buf[SIM_BUF_CAP];
    size_t rx_head;
    size_t rx_tail;
    size_t rx_len;

    /* Captured raw H4 packets sent by runtime (TX: runtime -> controller). */
    sim_pkt_t tx_cmds[SIM_MAX_PKTS];
    size_t tx_cmd_count;
    sim_pkt_t tx_acls[SIM_MAX_PKTS];
    size_t tx_acl_count;

    /* Simulated controller state. */
    bool ble_mode;
    uint8_t bd_addr[6];
    uint16_t reset_count;
    uint16_t classic_mtu;
    uint16_t classic_credits;
    uint16_t le_mtu;
    uint16_t le_credits;
    uint16_t conn_handle;
    bool saw_link_policy_0005;
    bool saw_local_name;
    char captured_name[32];
    uint8_t captured_adv[32];
    uint8_t captured_adv_len;
    uint8_t captured_scan[32];
    uint8_t captured_scan_len;
    uint8_t last_scan_enable;
    uint8_t last_adv_enable;
    uint16_t last_ltk_op;
    uint8_t last_ltk_reply[16];
    bool saw_disconnect_cmd;
    bool saw_create_conn;
    uint8_t last_page_addr[6];
    uint16_t last_accept_op;
} sim_ctrl_t;

static void sim_init(sim_ctrl_t *s, bool ble_mode) {
    memset(s, 0, sizeof(*s));
    s->hcd_present = true;
    s->hcd_ptr = k_test_hcd;
    s->hcd_size = sizeof(k_test_hcd);
    s->ble_mode = ble_mode;
    s->bd_addr[0] = 0x11u;
    s->bd_addr[1] = 0x22u;
    s->bd_addr[2] = 0x33u;
    s->bd_addr[3] = 0x44u;
    s->bd_addr[4] = 0x55u;
    s->bd_addr[5] = 0x66u;
    s->classic_mtu = 251u;
    s->classic_credits = 4u;
    s->le_mtu = 27u;
    s->le_credits = 4u;
    s->entropy_seed = 0x10u;
}

static void sim_push_rx(sim_ctrl_t *s, const uint8_t *data, size_t len) {
    assert(s->rx_len + len <= SIM_BUF_CAP);
    for (size_t i = 0; i < len; i++) {
        s->rx_buf[s->rx_tail] = data[i];
        s->rx_tail = (s->rx_tail + 1u) % SIM_BUF_CAP;
    }
    s->rx_len += len;
}

static void sim_emit_event(sim_ctrl_t *s, uint8_t code, const uint8_t *params, uint8_t plen) {
    uint8_t hdr[3] = { SUF_H4_EVENT, code, plen };
    sim_push_rx(s, hdr, 3u);
    if (plen > 0u) {
        sim_push_rx(s, params, plen);
    }
}

static void sim_emit_cmd_complete(
    sim_ctrl_t *s, uint16_t opcode, uint8_t status, const uint8_t *extra, uint8_t extra_len) {
    uint8_t p[64];
    p[0] = 1u; /* Num HCI Command Packets */
    suf_write_le16(p + 1u, opcode);
    p[3] = status;
    if (extra_len > 0u) {
        memcpy(p + 4u, extra, extra_len);
    }
    sim_emit_event(s, 0x0Eu, p, (uint8_t)(4u + extra_len));
}

static void sim_emit_cmd_status(sim_ctrl_t *s, uint16_t opcode, uint8_t status) {
    uint8_t p[4];
    p[0] = status;
    p[1] = 1u;
    suf_write_le16(p + 2u, opcode);
    sim_emit_event(s, 0x0Fu, p, 4u);
}

static void sim_emit_nocp(sim_ctrl_t *s, uint16_t handle, uint16_t completed) {
    uint8_t p[5];
    p[0] = 1u;
    suf_write_le16(p + 1u, handle);
    suf_write_le16(p + 3u, completed);
    sim_emit_event(s, 0x13u, p, 5u);
}

static void sim_emit_acl(sim_ctrl_t *s, uint16_t handle, uint16_t cid, const uint8_t *sdu, size_t len) {
    uint8_t hdr[9];
    hdr[0] = SUF_H4_ACL;
    suf_write_le16(hdr + 1u, (uint16_t)(handle | 0x2000u));
    suf_write_le16(hdr + 3u, (uint16_t)(len + 4u));
    suf_write_le16(hdr + 5u, (uint16_t)len);
    suf_write_le16(hdr + 7u, cid);
    sim_push_rx(s, hdr, 9u);
    if (len > 0u) {
        sim_push_rx(s, sdu, len);
    }
}

static void sim_handle_cmd(sim_ctrl_t *s, const uint8_t *buf, size_t len) {
    assert(len >= 4u && buf[0] == 0x01u);
    assert(s->tx_cmd_count < SIM_MAX_PKTS);
    sim_pkt_t *slot = &s->tx_cmds[s->tx_cmd_count++];
    assert(len <= SIM_PKT_CAP);
    memcpy(slot->data, buf, len);
    slot->len = len;

    uint16_t op = suf_read_le16(buf + 1u);
    uint8_t plen = buf[3];
    const uint8_t *p = buf + 4u;
    assert(len == (size_t)(4u + plen));

    switch (op) {
    case SUF_HCI_OP_RESET:
        s->reset_count++;
        sim_emit_cmd_complete(s, op, 0u, NULL, 0u);
        if (s->split_partial_after_boot && s->reset_count == 2u) {
            /* Append first 3 bytes of a benign vendor event (0xFF, len=2) in the same batch. */
            static const uint8_t partial[] = { SUF_H4_EVENT, 0xFFu, 0x02u };
            sim_push_rx(s, partial, sizeof(partial));
            s->partial_tail_sent = true;
        }
        break;
    case SUF_HCI_OP_DOWNLOAD_MINIDRIVER:
    case SUF_HCI_OP_WRITE_RAM:
    case SUF_HCI_OP_LAUNCH_RAM:
    case SUF_HCI_OP_SET_EVENT_MASK:
    case SUF_HCI_OP_WRITE_SSP_MODE:
    case SUF_HCI_OP_WRITE_CLASS_OF_DEV:
    case SUF_HCI_OP_WRITE_LE_HOST_SUPP:
    case SUF_HCI_OP_LE_SET_EVENT_MASK:
    case SUF_HCI_OP_LE_SET_ADV_PARAMS:
        sim_emit_cmd_complete(s, op, 0u, NULL, 0u);
        break;
    case SUF_HCI_OP_WRITE_DEF_LINK_POL:
        if (plen == 2u && suf_read_le16(p) == SUF_SWITCH2_LINK_POLICY) {
            s->saw_link_policy_0005 = true;
        }
        sim_emit_cmd_complete(s, op, 0u, NULL, 0u);
        break;
    case SUF_HCI_OP_WRITE_LOCAL_NAME:
        s->saw_local_name = true;
        memset(s->captured_name, 0, sizeof(s->captured_name));
        for (size_t i = 0; i < 31u && i < plen && p[i] != 0u; i++) {
            s->captured_name[i] = (char)p[i];
        }
        sim_emit_cmd_complete(s, op, 0u, NULL, 0u);
        break;
    case SUF_HCI_OP_WRITE_SCAN_ENABLE:
        s->last_scan_enable = plen ? p[0] : 0u;
        sim_emit_cmd_complete(s, op, 0u, NULL, 0u);
        break;
    case SUF_HCI_OP_LE_SET_ADV_DATA:
        s->captured_adv_len = p[0];
        assert(s->captured_adv_len <= 31u);
        memcpy(s->captured_adv, p + 1u, s->captured_adv_len);
        sim_emit_cmd_complete(s, op, 0u, NULL, 0u);
        break;
    case SUF_HCI_OP_LE_SET_SCAN_RSP:
        s->captured_scan_len = p[0];
        assert(s->captured_scan_len <= 31u);
        memcpy(s->captured_scan, p + 1u, s->captured_scan_len);
        sim_emit_cmd_complete(s, op, 0u, NULL, 0u);
        break;
    case SUF_HCI_OP_LE_SET_ADV_ENABLE:
        s->last_adv_enable = plen ? p[0] : 0u;
        sim_emit_cmd_complete(s, op, 0u, NULL, 0u);
        break;
    case SUF_HCI_OP_READ_BD_ADDR:
        sim_emit_cmd_complete(s, op, 0u, s->bd_addr, 6u);
        break;
    case SUF_HCI_OP_READ_BUFFER_SIZE: {
        uint8_t extra[7];
        suf_write_le16(extra + 0u, s->classic_mtu);
        extra[2] = 64u;
        suf_write_le16(extra + 3u, s->classic_credits);
        suf_write_le16(extra + 5u, 1u);
        sim_emit_cmd_complete(s, op, 0u, extra, 7u);
        break;
    }
    case SUF_HCI_OP_READ_LOCAL_FEATURES: {
        static const uint8_t feat[8] = { 0xFF, 0xFF, 0x8D, 0xFE, 0xDB, 0xFF, 0x7B, 0x87 };
        sim_emit_cmd_complete(s, op, 0u, feat, 8u);
        break;
    }
    case SUF_HCI_OP_LE_READ_BUFFER_SIZE: {
        uint8_t extra[3];
        suf_write_le16(extra + 0u, s->le_mtu);
        extra[2] = (uint8_t)s->le_credits;
        sim_emit_cmd_complete(s, op, 0u, extra, 3u);
        break;
    }
    case SUF_HCI_OP_ACCEPT_CONN_REQ:
        s->last_accept_op = op;
        sim_emit_cmd_status(s, op, 0u);
        break;
    case SUF_HCI_OP_DISCONNECT:
        s->saw_disconnect_cmd = true;
        sim_emit_cmd_status(s, op, 0u);
        break;
    case SUF_HCI_OP_CREATE_CONN:
        s->saw_create_conn = true;
        assert(plen == 13u);
        memcpy(s->last_page_addr, p, 6u);
        sim_emit_cmd_status(s, op, 0u);
        break;
    case SUF_HCI_OP_LE_LTK_RPLY:
        s->last_ltk_op = op;
        assert(plen == 18u);
        memcpy(s->last_ltk_reply, p + 2u, 16u);
        sim_emit_cmd_complete(s, op, 0u, p, 2u);
        break;
    case SUF_HCI_OP_LE_LTK_NEG_RPLY:
        s->last_ltk_op = op;
        assert(plen == 2u);
        sim_emit_cmd_complete(s, op, 0u, p, 2u);
        break;
    default:
        assert(false && "Unexpected HCI command opcode");
    }
}

static bool sim_uart_init(void *ctx, uint32_t baud) {
    sim_ctrl_t *s = (sim_ctrl_t *)ctx;
    assert(baud == 115200u);
    s->uart_init_calls++;
    return true;
}

static int sim_uart_rx(void *ctx, uint8_t *buf, size_t cap, size_t *got) {
    sim_ctrl_t *s = (sim_ctrl_t *)ctx;
    s->uart_rx_calls++;
    if (s->inject_uart_rx_err) {
        *got = 0u;
        return -1;
    }
    if (s->rx_len == 0u && s->partial_tail_sent) {
        static const uint8_t rest[] = { 0xAAu, 0xBBu };
        s->partial_tail_sent = false;
        sim_push_rx(s, rest, sizeof(rest));
    }
    size_t n = (s->rx_len < cap) ? s->rx_len : cap;
    for (size_t i = 0; i < n; i++) {
        buf[i] = s->rx_buf[s->rx_head];
        s->rx_head = (s->rx_head + 1u) % SIM_BUF_CAP;
    }
    s->rx_len -= n;
    *got = n;
    if (s->rx_len == 0u && s->partial_tail_sent) {
        static const uint8_t rest[] = { 0xAAu, 0xBBu };
        s->partial_tail_sent = false;
        sim_push_rx(s, rest, sizeof(rest));
    }
    return 0;
}

static int sim_uart_tx(void *ctx, const uint8_t *buf, size_t len) {
    sim_ctrl_t *s = (sim_ctrl_t *)ctx;
    s->uart_tx_calls++;
    if (buf[0] == 0x01u) {
        sim_handle_cmd(s, buf, len);
    } else if (buf[0] == SUF_H4_ACL) {
        assert(s->tx_acl_count < SIM_MAX_PKTS);
        assert(len <= SIM_PKT_CAP);
        sim_pkt_t *slot = &s->tx_acls[s->tx_acl_count++];
        memcpy(slot->data, buf, len);
        slot->len = len;
    } else {
        assert(false && "Unexpected H4 TX indicator");
    }
    return 0;
}

static bool sim_reset_radio(void *ctx) {
    sim_ctrl_t *s = (sim_ctrl_t *)ctx;
    s->reset_radio_calls++;
    return true;
}

static void sim_power_off_radio(void *ctx) {
    sim_ctrl_t *s = (sim_ctrl_t *)ctx;
    s->power_off_calls++;
}

static bool sim_get_hcd(void *ctx, const uint8_t **blob_out, size_t *size_out) {
    sim_ctrl_t *s = (sim_ctrl_t *)ctx;
    if (!s->hcd_present) {
        return false;
    }
    *blob_out = s->hcd_ptr;
    *size_out = s->hcd_size;
    return true;
}

static bool sim_get_entropy(void *ctx, uint8_t *out, size_t len) {
    sim_ctrl_t *s = (sim_ctrl_t *)ctx;
    for (size_t i = 0; i < len; i++) {
        out[i] = (uint8_t)(s->entropy_seed + (uint8_t)i);
    }
    s->entropy_seed = (uint8_t)(s->entropy_seed + 0x23u);
    return true;
}

static suf_bt_transport_ops_t make_ops(sim_ctrl_t *s) {
    suf_bt_transport_ops_t ops = {
        .ctx = s,
        .uart_init = sim_uart_init,
        .uart_rx = sim_uart_rx,
        .uart_tx = sim_uart_tx,
        .reset_radio = sim_reset_radio,
        .power_off_radio = sim_power_off_radio,
        .get_hcd = sim_get_hcd,
        .get_entropy = sim_get_entropy
    };
    return ops;
}

static uint32_t run_until_ready(suf_bt_runtime_t *rt, sim_ctrl_t *sim, uint32_t now_ms) {
    (void)sim;
    for (int i = 0; i < 80 && rt->state != SUF_BT_STATE_READY; i++) {
        now_ms += 20u;
        suf_bt_runtime_tick(rt, now_ms);
        assert(rt->state != SUF_BT_STATE_FAULT);
    }
    assert(rt->state == SUF_BT_STATE_READY);
    return now_ms;
}

static void drain_acl_with_nocp(suf_bt_runtime_t *rt, sim_ctrl_t *sim, uint16_t handle, uint32_t *now_ms) {
    for (int i = 0; i < 8; i++) {
        if (rt->acl_tx.outstanding > 0u) {
            sim_emit_nocp(sim, handle, rt->acl_tx.outstanding);
        }
        *now_ms += 5u;
        suf_bt_runtime_tick(rt, *now_ms);
        if (rt->acl_tx.count == 0u && rt->acl_tx.outstanding == 0u) {
            break;
        }
    }
}

/* Reassemble complete L2CAP SDU for target CID starting from *cursor; advances *cursor. */
static size_t pop_tx_sdu(
    const sim_ctrl_t *sim, size_t *cursor, uint16_t handle, uint16_t *cid_out, uint8_t *out, size_t cap) {
    size_t got = 0u;
    size_t expected = 0u;
    while (*cursor < sim->tx_acl_count) {
        const sim_pkt_t *p = &sim->tx_acls[(*cursor)++];
        assert(p->len >= 5u && p->data[0] == SUF_H4_ACL);
        uint16_t flags = suf_read_le16(p->data + 1u);
        assert((flags & 0x0FFFu) == handle);
        uint8_t pb = (uint8_t)((flags >> 12) & 0x03u);
        uint16_t acl_len = suf_read_le16(p->data + 3u);
        assert(p->len == (size_t)(5u + acl_len));
        if (pb == 2u) {
            assert(acl_len >= 4u);
            expected = suf_read_le16(p->data + 5u);
            *cid_out = suf_read_le16(p->data + 7u);
            size_t chunk = acl_len - 4u;
            assert(chunk <= cap);
            memcpy(out, p->data + 9u, chunk);
            got = chunk;
        } else {
            assert(pb == 1u && expected > 0u);
            assert(got + acl_len <= cap);
            memcpy(out + got, p->data + 5u, acl_len);
            got += acl_len;
        }
        if (got == expected) {
            return expected;
        }
    }
    return 0u;
}

static uint16_t open_classic_channel(
    suf_bt_runtime_t *rt, sim_ctrl_t *sim, uint16_t handle,
    uint16_t psm, uint16_t host_cid, uint8_t req_id, uint32_t *now_ms, size_t *acl_cursor) {
    uint8_t conn_req[8] = { 0x02u, req_id, 0x04u, 0x00u, 0, 0, 0, 0 };
    suf_write_le16(conn_req + 4u, psm);
    suf_write_le16(conn_req + 6u, host_cid);
    sim_emit_acl(sim, handle, SUF_CLASSIC_SIGNAL_CID, conn_req, sizeof(conn_req));
    *now_ms += 5u;
    suf_bt_runtime_tick(rt, *now_ms);
    drain_acl_with_nocp(rt, sim, handle, now_ms);

    uint16_t cid = 0u;
    uint8_t sdu[128];
    size_t n = pop_tx_sdu(sim, acl_cursor, handle, &cid, sdu, sizeof(sdu));
    assert(cid == SUF_CLASSIC_SIGNAL_CID && n == 12u && sdu[0] == 0x03u);
    assert(suf_read_le16(sdu + 8u) == 0u); /* Success */
    uint16_t local_cid = suf_read_le16(sdu + 4u);

    /* Consume device's outgoing CONFIG request and reply CONFIG_RSP (success). */
    n = pop_tx_sdu(sim, acl_cursor, handle, &cid, sdu, sizeof(sdu));
    assert(cid == SUF_CLASSIC_SIGNAL_CID && n == 12u && sdu[0] == 0x04u);
    uint8_t dev_cfg_id = sdu[1];
    uint8_t cfg_rsp[10] = { 0x05u, dev_cfg_id, 0x06u, 0x00u, 0, 0, 0, 0, 0, 0 };
    suf_write_le16(cfg_rsp + 4u, local_cid);
    sim_emit_acl(sim, handle, SUF_CLASSIC_SIGNAL_CID, cfg_rsp, sizeof(cfg_rsp));

    /* Host sends CONFIG request (MTU 672) to device. */
    uint8_t host_cfg[12] = { 0x04u, (uint8_t)(req_id + 1u), 0x08u, 0x00u, 0, 0, 0, 0, 0x01u, 0x02u, 0xA0u, 0x02u };
    suf_write_le16(host_cfg + 4u, local_cid);
    sim_emit_acl(sim, handle, SUF_CLASSIC_SIGNAL_CID, host_cfg, sizeof(host_cfg));

    *now_ms += 5u;
    suf_bt_runtime_tick(rt, *now_ms);
    drain_acl_with_nocp(rt, sim, handle, now_ms);

    n = pop_tx_sdu(sim, acl_cursor, handle, &cid, sdu, sizeof(sdu));
    assert(cid == SUF_CLASSIC_SIGNAL_CID && n == 10u && sdu[0] == 0x05u);
    assert(suf_read_le16(sdu + 8u) == 0u);
    return local_cid;
}

static void test_missing_hcd_safe_degradation(void) {
    sim_ctrl_t sim;
    sim_init(&sim, false);
    sim.hcd_present = false;
    suf_bt_transport_ops_t ops = make_ops(&sim);
    suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT];
    memset(slots, 0, sizeof(slots));
    uint8_t active_slot = 0u;
    suf_profile_runtime_t prt;
    memset(&prt, 0, sizeof(prt));
    suf_haptics_ctx_t hap;
    suf_haptics_init(&hap);
    suf_bt_runtime_t rt;

    suf_bt_runtime_init(&rt, &ops, SUF_BT_MODE_CLASSIC, SUF_PROFILE_SWITCH_PRO, slots, &active_slot, &prt, &hap);
    assert(!suf_bt_runtime_start(&rt, 0u));
    assert(rt.state == SUF_BT_STATE_NO_HCD);

    for (uint32_t i = 1u; i <= 50u; i++) {
        suf_bt_runtime_tick(&rt, i * 10u);
        assert(rt.state == SUF_BT_STATE_NO_HCD);
    }
    assert(sim.uart_init_calls == 0u);
    assert(sim.reset_radio_calls == 0u);
    assert(sim.uart_rx_calls == 0u);
    assert(sim.uart_tx_calls == 0u);
    assert(sim.power_off_calls == 0u);

    /* Empty HCD blob (size == 0) must also stay in NO_HCD without touching radio. */
    sim.hcd_present = true;
    sim.hcd_size = 0u;
    suf_bt_runtime_init(&rt, &ops, SUF_BT_MODE_CLASSIC, SUF_PROFILE_SWITCH_PRO, slots, &active_slot, &prt, &hap);
    assert(!suf_bt_runtime_start(&rt, 600u));
    assert(rt.state == SUF_BT_STATE_NO_HCD);
    assert(sim.uart_init_calls == 0u && sim.reset_radio_calls == 0u);
    printf("[PASS] test_missing_hcd_safe_degradation\n");
}

static void connect_classic_link(
    suf_bt_runtime_t *rt, sim_ctrl_t *sim, uint16_t handle, const uint8_t peer[6],
    uint32_t *now_ms, uint16_t *ctrl_cid_out, uint16_t *intr_cid_out, size_t *acl_cursor) {
    /* Incoming ACL Connection Request (0x04). */
    uint8_t creq[10];
    memcpy(creq, peer, 6u);
    creq[6] = 0x04u; creq[7] = 0x05u; creq[8] = 0x00u; /* CoD */
    creq[9] = 0x01u; /* ACL */
    sim_emit_event(sim, 0x04u, creq, sizeof(creq));
    *now_ms += 5u;
    suf_bt_runtime_tick(rt, *now_ms);
    assert(sim->last_accept_op == SUF_HCI_OP_ACCEPT_CONN_REQ);

    /* Connection Complete (0x03). */
    uint8_t ccmp[11];
    ccmp[0] = 0x00u;
    suf_write_le16(ccmp + 1u, handle);
    memcpy(ccmp + 3u, peer, 6u);
    ccmp[9] = 0x01u; /* ACL */
    ccmp[10] = 0x00u;
    sim_emit_event(sim, 0x03u, ccmp, sizeof(ccmp));

    /* Auth Complete (0x06) + Encryption Change (0x08). */
    uint8_t auth[3] = { 0x00u, 0, 0 };
    suf_write_le16(auth + 1u, handle);
    sim_emit_event(sim, 0x06u, auth, sizeof(auth));
    uint8_t enc[4] = { 0x00u, 0, 0, 0x01u };
    suf_write_le16(enc + 1u, handle);
    sim_emit_event(sim, 0x08u, enc, sizeof(enc));

    *now_ms += 5u;
    suf_bt_runtime_tick(rt, *now_ms);
    assert(rt->state == SUF_BT_STATE_CONNECTING);
    assert(rt->l2cap.authorized);

    *ctrl_cid_out = open_classic_channel(rt, sim, handle, SUF_CLASSIC_HID_CONTROL_PSM, 0x0051u, 0x10u, now_ms, acl_cursor);
    *intr_cid_out = open_classic_channel(rt, sim, handle, SUF_CLASSIC_HID_INTERRUPT_PSM, 0x0052u, 0x20u, now_ms, acl_cursor);
    assert(*ctrl_cid_out == 0x0041u && *intr_cid_out == 0x0042u);
    assert(rt->state == SUF_BT_STATE_CONNECTED);
}

static void test_classic_17_step_switch_pro(void) {
    sim_ctrl_t sim;
    sim_init(&sim, false);
    sim.split_partial_after_boot = true;
    suf_bt_transport_ops_t ops = make_ops(&sim);
    suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT];
    memset(slots, 0, sizeof(slots));
    uint8_t active_slot = 0u;
    suf_profile_runtime_t prt;
    memset(&prt, 0, sizeof(prt));
    prt.rumble_enabled = true;
    suf_haptics_ctx_t hap;
    suf_haptics_init(&hap);
    suf_bt_runtime_t rt;

    /* Steps 1-3: Boot, HCD download with split trailing H4 byte, post-boot HCI config. */
    suf_bt_runtime_init(&rt, &ops, SUF_BT_MODE_CLASSIC, SUF_PROFILE_SWITCH_PRO, slots, &active_slot, &prt, &hap);
    assert(suf_bt_runtime_start(&rt, 0u));
    assert(rt.state == SUF_BT_STATE_BOOTING);
    uint32_t now_ms = run_until_ready(&rt, &sim, 0u);
    assert(sim.reset_count == 2u);
    assert(!sim.partial_tail_sent); /* Split trailing event completed cleanly. */
    assert(rt.hci.unknown_event_count == 1u);
    assert(sim.saw_link_policy_0005);
    assert(sim.saw_local_name && strcmp(sim.captured_name, "Pro Controller") == 0);
    assert(memcmp(rt.hci.bd_addr, sim.bd_addr, 6u) == 0);
    assert(sim.last_scan_enable == 0x03u);

    /* Steps 4-5: Incoming ACL + auth/enc + L2CAP SDP open. */
    const uint16_t handle = 0x000Bu;
    static const uint8_t peer[6] = { 0xAAu, 0xBBu, 0xCCu, 0xDDu, 0xEEu, 0xFFu };
    uint8_t creq[10];
    memcpy(creq, peer, 6u);
    creq[6] = 0x04u; creq[7] = 0x05u; creq[8] = 0x00u; creq[9] = 0x01u;
    sim_emit_event(&sim, 0x04u, creq, sizeof(creq));
    now_ms += 5u;
    suf_bt_runtime_tick(&rt, now_ms);
    assert(sim.last_accept_op == SUF_HCI_OP_ACCEPT_CONN_REQ);

    uint8_t ccmp[11];
    ccmp[0] = 0x00u; suf_write_le16(ccmp + 1u, handle); memcpy(ccmp + 3u, peer, 6u); ccmp[9] = 0x01u; ccmp[10] = 0x00u;
    sim_emit_event(&sim, 0x03u, ccmp, sizeof(ccmp));
    uint8_t auth[3] = { 0x00u, 0, 0 }; suf_write_le16(auth + 1u, handle);
    sim_emit_event(&sim, 0x06u, auth, sizeof(auth));
    uint8_t enc[4] = { 0x00u, 0, 0, 0x01u }; suf_write_le16(enc + 1u, handle);
    sim_emit_event(&sim, 0x08u, enc, sizeof(enc));
    now_ms += 5u;
    suf_bt_runtime_tick(&rt, now_ms);
    assert(rt.state == SUF_BT_STATE_CONNECTING);
    assert(rt.l2cap.authorized);

    size_t acl_cursor = 0u;
    uint16_t sdp_local = open_classic_channel(&rt, &sim, handle, SUF_CLASSIC_SDP_PSM, 0x0050u, 0x01u, &now_ms, &acl_cursor);
    assert(sdp_local == 0x0040u);

    /* Steps 6-7: SDP ServiceSearchAttributeRequest (macOS max_attr=64) -> reassemble & compare. */
    uint8_t reassembled[512];
    size_t reasm_len = 0u;
    uint8_t cont[4] = { 0u };
    uint8_t cont_len = 0u;
    uint16_t tid = 1u;
    do {
        uint8_t req[64];
        size_t pos = 0u;
        req[pos++] = 0x06u; /* ServiceSearchAttributeRequest */
        suf_write_be16(req + pos, tid++); pos += 2u;
        size_t plen_pos = pos; pos += 2u;
        /* Pattern: SEQ { UUID16(0x0100) } — L2CAP matches both HID and PnP records. */
        req[pos++] = 0x35u; req[pos++] = 0x03u;
        req[pos++] = 0x19u; req[pos++] = 0x01u; req[pos++] = 0x00u;
        suf_write_be16(req + pos, 64u); pos += 2u; /* macOS-style small chunk */
        /* AttrIDList: SEQ { range 0x0000..0xFFFF } */
        req[pos++] = 0x35u; req[pos++] = 0x05u;
        req[pos++] = 0x0Au; req[pos++] = 0x00u; req[pos++] = 0x00u; req[pos++] = 0xFFu; req[pos++] = 0xFFu;
        req[pos++] = cont_len;
        if (cont_len > 0u) {
            memcpy(req + pos, cont, cont_len);
            pos += cont_len;
        }
        suf_write_be16(req + plen_pos, (uint16_t)(pos - 5u));
        sim_emit_acl(&sim, handle, sdp_local, req, pos);
        now_ms += 5u;
        suf_bt_runtime_tick(&rt, now_ms);
        drain_acl_with_nocp(&rt, &sim, handle, &now_ms);

        uint16_t cid = 0u;
        uint8_t rsp[128];
        size_t rlen = pop_tx_sdu(&sim, &acl_cursor, handle, &cid, rsp, sizeof(rsp));
        assert(cid == 0x0050u && rlen >= 8u && rsp[0] == 0x07u);
        uint16_t byte_count = suf_read_be16(rsp + 5u);
        assert(reasm_len + byte_count <= sizeof(reassembled));
        memcpy(reassembled + reasm_len, rsp + 7u, byte_count);
        reasm_len += byte_count;
        cont_len = rsp[7u + byte_count];
        assert(cont_len <= 2u);
        if (cont_len > 0u) {
            memcpy(cont, rsp + 8u + byte_count, cont_len);
        }
    } while (cont_len > 0u);

    uint8_t expected_sdp[512];
    size_t hid_n = suf_sdp_build_hid_record(SUF_PROFILE_SWITCH_PRO, expected_sdp + 3u, sizeof(expected_sdp) - 3u);
    size_t pnp_n = suf_sdp_build_pnp_record(SUF_PROFILE_SWITCH_PRO, expected_sdp + 3u + hid_n, sizeof(expected_sdp) - 3u - hid_n);
    expected_sdp[0] = 0x36u;
    suf_write_be16(expected_sdp + 1u, (uint16_t)(hid_n + pnp_n));
    assert(reasm_len == 3u + hid_n + pnp_n);
    assert(memcmp(reassembled, expected_sdp, reasm_len) == 0);

    /* Steps 8-9: Open HID Control (0x0011) & Interrupt (0x0013) -> CONNECTED. */
    uint16_t ctrl_cid = open_classic_channel(&rt, &sim, handle, SUF_CLASSIC_HID_CONTROL_PSM, 0x0051u, 0x10u, &now_ms, &acl_cursor);
    uint16_t intr_cid = open_classic_channel(&rt, &sim, handle, SUF_CLASSIC_HID_INTERRUPT_PSM, 0x0052u, 0x20u, &now_ms, &acl_cursor);
    assert(ctrl_cid == 0x0041u && intr_cid == 0x0042u);
    assert(rt.state == SUF_BT_STATE_CONNECTED);
    assert(prt.bt_connected);

    /* Steps 10 & 12: Send input -> verify exact ACL wire bytes of Switch Pro 0x3F report. */
    suf_input_state_t in;
    memset(&in, 0, sizeof(in));
    in.buttons = SUF_BTN_A | SUF_BTN_B | SUF_BTN_MENU;
    in.lx = 16384; in.ly = -16384; in.rx = -8192; in.ry = 8192;
    in.rt = 65535u;
    assert(suf_bt_runtime_send_input(&rt, &in, now_ms));
    drain_acl_with_nocp(&rt, &sim, handle, &now_ms);

    /* Independent H4 ACL wire reference for Switch Pro 0x3F report on handle 0x000B, CID 0x0052. */
    static const uint8_t k_ref_3f_wire[] = {
        0x02u, 0x0Bu, 0x20u, 0x11u, 0x00u, /* H4 ACL, handle=0x000B PB=2, acl_len=17 */
        0x0Du, 0x00u, 0x52u, 0x00u,        /* L2CAP len=13, CID=0x0052 */
        0xA1u, 0x3Fu,                      /* HIDP DATA|INPUT, report 0x3F */
        0x83u, 0x02u,                      /* B(0)|A(1)|RT(7)|Menu(9) = 0x0283 */
        0x08u,                             /* Neutral hat */
        0x00u, 0xB2u,                      /* LX: 2848 << 4 = 0xB200 */
        0xF0u, 0xB1u,                      /* LY: (4095-1248) << 4 = 0xB1F0 */
        0x00u, 0x67u,                      /* RX: 1648 << 4 = 0x6700 */
        0xF0u, 0x66u                       /* RY: (4095-2448) << 4 = 0x66F0 */
    };
    assert(acl_cursor < sim.tx_acl_count);
    assert(sim.tx_acls[acl_cursor].len == sizeof(k_ref_3f_wire));
    assert(memcmp(sim.tx_acls[acl_cursor].data, k_ref_3f_wire, sizeof(k_ref_3f_wire)) == 0);
    acl_cursor++;

    /* Step 11: Switch Pro subcommands 0x01, 0x02, 0x10, 0x03(0x30), 0x48(0x01). */
    const uint8_t subcmds[] = { 0x01u, 0x02u, 0x10u, 0x03u, 0x48u };
    const uint8_t subargs[] = { 0x03u, 0x00u, 0x00u, 0x30u, 0x01u };
    for (size_t i = 0; i < sizeof(subcmds); i++) {
        uint8_t out_pdu[14] = { 0xA2u, 0x01u, (uint8_t)i, 0, 0, 0, 0, 0, 0, 0, 0, subcmds[i], subargs[i], 0 };
        sim_emit_acl(&sim, handle, intr_cid, out_pdu, sizeof(out_pdu));
        now_ms += 5u;
        suf_bt_runtime_tick(&rt, now_ms);
        drain_acl_with_nocp(&rt, &sim, handle, &now_ms);
        uint16_t cid = 0u;
        uint8_t sdu[64];
        size_t n = pop_tx_sdu(&sim, &acl_cursor, handle, &cid, sdu, sizeof(sdu));
        assert(cid == 0x0052u && n == 50u && sdu[0] == 0xA1u && sdu[1] == 0x21u && sdu[15] == subcmds[i]);
    }
    assert(prt.input_mode == 0x30u);

    /* Send fresh input -> Switch Pro 0x30 full report (50 B) on exact ACL wire framing. */
    assert(suf_bt_runtime_send_input(&rt, &in, now_ms));
    drain_acl_with_nocp(&rt, &sim, handle, &now_ms);
    assert(acl_cursor < sim.tx_acl_count);
    assert(sim.tx_acls[acl_cursor].len == 59u);
    assert(sim.tx_acls[acl_cursor].data[0] == 0x02u);
    assert(suf_read_le16(sim.tx_acls[acl_cursor].data + 1u) == 0x200Bu);
    assert(suf_read_le16(sim.tx_acls[acl_cursor].data + 3u) == 54u);
    assert(suf_read_le16(sim.tx_acls[acl_cursor].data + 5u) == 50u);
    assert(suf_read_le16(sim.tx_acls[acl_cursor].data + 7u) == 0x0052u);
    assert(sim.tx_acls[acl_cursor].data[9] == 0xA1u && sim.tx_acls[acl_cursor].data[10] == 0x30u);
    acl_cursor++;

    /* Steps 13-14: Host sends 0xA2 0x10 HD rumble output -> haptics receives non-zero cmd. */
    static const uint8_t k_rumble_pdu[11] = {
        0xA2u, 0x10u, 0x01u,
        0x80u, 0xC8u, 0x40u, 0x40u, /* Left HF=0xC8 -> 100% (65535) */
        0x80u, 0x64u, 0x40u, 0x40u  /* Right HF=0x64 -> 50% (32767) */
    };
    sim_emit_acl(&sim, handle, intr_cid, k_rumble_pdu, sizeof(k_rumble_pdu));
    now_ms += 5u;
    suf_bt_runtime_tick(&rt, now_ms);
    assert(hap.active && hap.raw_left == 65535u && hap.raw_right == 32767u);

    /* Steps 15-16: Host disconnects (0x05) -> all state cleared cleanly. */
    uint8_t disc[4] = { 0x00u, 0, 0, 0x13u };
    suf_write_le16(disc + 1u, handle);
    sim_emit_event(&sim, 0x05u, disc, sizeof(disc));
    now_ms += 5u;
    suf_bt_runtime_tick(&rt, now_ms);
    assert(rt.state == SUF_BT_STATE_READY);
    assert(!rt.acl_rx.connected && !rt.acl_tx.connected && rt.acl_tx.outstanding == 0u);
    assert(!suf_classic_channel(&rt.l2cap, SUF_CLASSIC_HID_CONTROL_PSM, NULL, NULL, NULL));
    assert(!suf_classic_channel(&rt.l2cap, SUF_CLASSIC_HID_INTERRUPT_PSM, NULL, NULL, NULL));
    assert(!hap.active && hap.raw_left == 0u && hap.raw_right == 0u && hap.pwm_left == 0u);
    assert(!prt.bt_connected);
    assert(sim.last_scan_enable == 0x03u);

    /* Step 17: Reconnect reusing the EXACT SAME ACL handle 0x000B; verify zero stale leakage. */
    connect_classic_link(&rt, &sim, handle, peer, &now_ms, &ctrl_cid, &intr_cid, &acl_cursor);
    assert(prt.input_mode == 0x3Fu); /* Reset cleanly, not leaked 0x30! */
    assert(suf_bt_runtime_send_input(&rt, &in, now_ms));
    drain_acl_with_nocp(&rt, &sim, handle, &now_ms);
    assert(acl_cursor < sim.tx_acl_count);
    assert(sim.tx_acls[acl_cursor].len == sizeof(k_ref_3f_wire));
    assert(memcmp(sim.tx_acls[acl_cursor].data, k_ref_3f_wire, sizeof(k_ref_3f_wire)) == 0);
    acl_cursor++;

    sim_emit_acl(&sim, handle, intr_cid, k_rumble_pdu, sizeof(k_rumble_pdu));
    now_ms += 5u;
    suf_bt_runtime_tick(&rt, now_ms);
    assert(hap.active && hap.raw_left == 65535u && hap.raw_right == 32767u);
    printf("[PASS] test_classic_17_step_switch_pro\n");
}

static void test_ble_hogp_xbox_session(void) {
    sim_ctrl_t sim;
    sim_init(&sim, true);
    suf_bt_transport_ops_t ops = make_ops(&sim);
    suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT];
    memset(slots, 0, sizeof(slots));
    uint8_t active_slot = 0u;
    suf_profile_runtime_t prt;
    memset(&prt, 0, sizeof(prt));
    suf_haptics_ctx_t hap;
    suf_haptics_init(&hap);
    suf_bt_runtime_t rt;

    suf_bt_runtime_init(&rt, &ops, SUF_BT_MODE_BLE, SUF_PROFILE_XINPUT, slots, &active_slot, &prt, &hap);
    assert(suf_bt_runtime_start(&rt, 0u));
    uint32_t now_ms = run_until_ready(&rt, &sim, 0u);

    /* Verify Samsung Tizen Microsoft MSD in ADV and Xbox name in scan response. */
    static const uint8_t k_tizen_msd[] = { 0x06u, 0xFFu, 0x06u, 0x00u, 0x03u, 0x00u, 0x80u };
    bool found_msd = false;
    for (size_t i = 0; i + sizeof(k_tizen_msd) <= sim.captured_adv_len; i++) {
        if (memcmp(sim.captured_adv + i, k_tizen_msd, sizeof(k_tizen_msd)) == 0) {
            found_msd = true;
            break;
        }
    }
    assert(found_msd);
    assert(sim.captured_scan_len == 2u + strlen(SUF_XBOX_BLE_NAME));
    assert(memcmp(sim.captured_scan + 2u, SUF_XBOX_BLE_NAME, strlen(SUF_XBOX_BLE_NAME)) == 0);
    assert(sim.last_adv_enable == 0x01u);

    /* LE Connection Complete (0x3E sub 0x01). */
    const uint16_t handle = 0x0010u;
    static const uint8_t peer[6] = { 0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u };
    uint8_t le_cc[19] = { 0 };
    le_cc[0] = 0x01u; le_cc[1] = 0x00u;
    suf_write_le16(le_cc + 2u, handle);
    le_cc[4] = 0x01u; /* Peripheral */
    le_cc[5] = 0x01u; /* Random addr */
    memcpy(le_cc + 6u, peer, 6u);
    sim_emit_event(&sim, 0x3Eu, le_cc, sizeof(le_cc));
    now_ms += 5u;
    suf_bt_runtime_tick(&rt, now_ms);
    assert(rt.state == SUF_BT_STATE_CONNECTING);

    size_t acl_cursor = 0u;
    uint16_t cid = 0u;
    uint8_t sdu[260];

    /* ATT Exchange MTU -> 247. */
    uint8_t mtu_req[3] = { 0x02u, 0xF7u, 0x00u };
    sim_emit_acl(&sim, handle, SUF_BLE_CID_ATT, mtu_req, sizeof(mtu_req));
    now_ms += 5u;
    suf_bt_runtime_tick(&rt, now_ms);
    drain_acl_with_nocp(&rt, &sim, handle, &now_ms);
    size_t n = pop_tx_sdu(&sim, &acl_cursor, handle, &cid, sdu, sizeof(sdu));
    assert(cid == SUF_BLE_CID_ATT && n == 3u && sdu[0] == 0x03u && suf_read_le16(sdu + 1u) == 247u);

    /* Encryption gate: reading Report Map before bonding returns INSUFF_ENCRYPTION (0x0F). */
    uint8_t map_req[3] = { 0x0Au, 0, 0 };
    suf_write_le16(map_req + 1u, SUF_BLE_HDL_HID_MAP_VAL);
    sim_emit_acl(&sim, handle, SUF_BLE_CID_ATT, map_req, sizeof(map_req));
    now_ms += 5u;
    suf_bt_runtime_tick(&rt, now_ms);
    drain_acl_with_nocp(&rt, &sim, handle, &now_ms);
    n = pop_tx_sdu(&sim, &acl_cursor, handle, &cid, sdu, sizeof(sdu));
    assert(cid == SUF_BLE_CID_ATT && n == 5u && sdu[0] == 0x01u && sdu[4] == SUF_ATT_ERR_INSUFF_ENCRYPTION);

    /* SMP Just-Works bonding. */
    uint8_t preq[7] = { SUF_SMP_PAIRING_REQ, 0x03u, 0x00u, 0x01u, 0x10u, 0x00u, 0x01u };
    sim_emit_acl(&sim, handle, SUF_BLE_CID_SMP, preq, sizeof(preq));
    now_ms += 5u;
    suf_bt_runtime_tick(&rt, now_ms);
    drain_acl_with_nocp(&rt, &sim, handle, &now_ms);
    uint8_t pres[7];
    n = pop_tx_sdu(&sim, &acl_cursor, handle, &cid, pres, sizeof(pres));
    assert(cid == SUF_BLE_CID_SMP && n == 7u && pres[0] == SUF_SMP_PAIRING_RSP);

    /* Compute initiator confirm c1(TK=0, mrand). */
    static const uint8_t mrand_le[16] = {
        0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8,
        0xB1, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8
    };
    uint8_t tk[16] = { 0 }, r_be[16], preq_be[7], pres_be[7], ia_be[6], ra_be[6], c_be[16], c_le[16];
    suf_ble_reverse_bytes(r_be, mrand_le, 16u);
    suf_ble_reverse_bytes(preq_be, preq, 7u);
    suf_ble_reverse_bytes(pres_be, pres, 7u);
    suf_ble_reverse_bytes(ia_be, peer, 6u);
    suf_ble_reverse_bytes(ra_be, sim.bd_addr, 6u);
    suf_smp_c1(tk, r_be, preq_be, pres_be, 1u, ia_be, 0u, ra_be, c_be);
    suf_ble_reverse_bytes(c_le, c_be, 16u);

    uint8_t pcfm[17]; pcfm[0] = SUF_SMP_PAIRING_CONFIRM; memcpy(pcfm + 1u, c_le, 16u);
    sim_emit_acl(&sim, handle, SUF_BLE_CID_SMP, pcfm, sizeof(pcfm));
    now_ms += 5u;
    suf_bt_runtime_tick(&rt, now_ms);
    drain_acl_with_nocp(&rt, &sim, handle, &now_ms);
    n = pop_tx_sdu(&sim, &acl_cursor, handle, &cid, sdu, sizeof(sdu));
    assert(cid == SUF_BLE_CID_SMP && n == 17u && sdu[0] == SUF_SMP_PAIRING_CONFIRM);

    uint8_t prnd[17]; prnd[0] = SUF_SMP_PAIRING_RANDOM; memcpy(prnd + 1u, mrand_le, 16u);
    sim_emit_acl(&sim, handle, SUF_BLE_CID_SMP, prnd, sizeof(prnd));
    now_ms += 5u;
    suf_bt_runtime_tick(&rt, now_ms);
    drain_acl_with_nocp(&rt, &sim, handle, &now_ms);
    n = pop_tx_sdu(&sim, &acl_cursor, handle, &cid, sdu, sizeof(sdu));
    assert(cid == SUF_BLE_CID_SMP && n == 17u && sdu[0] == SUF_SMP_PAIRING_RANDOM);

    uint8_t srand_be[16], stk_be[16], expected_stk_le[16];
    suf_ble_reverse_bytes(srand_be, sdu + 1u, 16u);
    suf_smp_s1(tk, srand_be, r_be, stk_be);
    suf_ble_reverse_bytes(expected_stk_le, stk_be, 16u);

    /* LE LTK Request (0x3E sub 0x05) -> runtime replies with STK. */
    uint8_t ltk_req[13] = { 0 };
    ltk_req[0] = 0x05u;
    suf_write_le16(ltk_req + 1u, handle);
    sim_emit_event(&sim, 0x3Eu, ltk_req, sizeof(ltk_req));
    now_ms += 5u;
    suf_bt_runtime_tick(&rt, now_ms);
    assert(sim.last_ltk_op == SUF_HCI_OP_LE_LTK_RPLY);
    assert(memcmp(sim.last_ltk_reply, expected_stk_le, 16u) == 0);

    /* Encryption Change(true) -> LTK distributed & saved to slot with addr_type=1. */
    uint8_t enc[4] = { 0x00u, 0, 0, 0x01u };
    suf_write_le16(enc + 1u, handle);
    sim_emit_event(&sim, 0x08u, enc, sizeof(enc));
    now_ms += 5u;
    suf_bt_runtime_tick(&rt, now_ms);
    drain_acl_with_nocp(&rt, &sim, handle, &now_ms);

    uint8_t enc_info[20], mid[16];
    n = pop_tx_sdu(&sim, &acl_cursor, handle, &cid, enc_info, sizeof(enc_info));
    assert(cid == SUF_BLE_CID_SMP && n == 17u && enc_info[0] == SUF_SMP_ENCRYPTION_INFO);
    n = pop_tx_sdu(&sim, &acl_cursor, handle, &cid, mid, sizeof(mid));
    assert(cid == SUF_BLE_CID_SMP && n == 11u && mid[0] == SUF_SMP_MASTER_IDENT);
    assert(slots[0].valid == 1u && slots[0].addr_type == 1u);
    assert(memcmp(slots[0].link_key, enc_info + 1u, 16u) == 0);

    uint16_t exp_ediv = 0u;
    uint8_t exp_rand[8];
    suf_ble_hogp_derive_ediv_rand(enc_info + 1u, peer, &exp_ediv, exp_rand);
    assert(suf_read_le16(mid + 1u) == exp_ediv);
    assert(memcmp(mid + 3u, exp_rand, 8u) == 0);

    /* Read Report Map via Read_Blob (MTU 247 or chunked offset walk). */
    size_t expected_map_len = 0u;
    const uint8_t *expected_map = suf_ble_hogp_report_map(SUF_PROFILE_XINPUT, &expected_map_len);
    uint8_t got_map[512];
    size_t map_off = 0u;
    /* Use Read_Blob from offset 0 with small step verification via full Read_Blob walk. */
    while (map_off < expected_map_len) {
        uint8_t blob_req[5] = { 0x0Cu, 0, 0, 0, 0 };
        suf_write_le16(blob_req + 1u, SUF_BLE_HDL_HID_MAP_VAL);
        suf_write_le16(blob_req + 3u, (uint16_t)map_off);
        sim_emit_acl(&sim, handle, SUF_BLE_CID_ATT, blob_req, sizeof(blob_req));
        now_ms += 5u;
        suf_bt_runtime_tick(&rt, now_ms);
        drain_acl_with_nocp(&rt, &sim, handle, &now_ms);
        n = pop_tx_sdu(&sim, &acl_cursor, handle, &cid, sdu, sizeof(sdu));
        assert(cid == SUF_BLE_CID_ATT && n >= 2u && sdu[0] == 0x0Du);
        size_t chunk = n - 1u;
        assert(map_off + chunk <= sizeof(got_map));
        memcpy(got_map + map_off, sdu + 1u, chunk);
        map_off += chunk;
    }
    assert(map_off == expected_map_len && memcmp(got_map, expected_map, expected_map_len) == 0);

    /* Enable HID Input CCCD & Battery CCCD -> CONNECTED. */
    uint8_t cccd_on[5] = { 0x12u, 0, 0, 0x01u, 0x00u };
    suf_write_le16(cccd_on + 1u, SUF_BLE_HDL_HID_IN_CCCD);
    sim_emit_acl(&sim, handle, SUF_BLE_CID_ATT, cccd_on, sizeof(cccd_on));
    suf_write_le16(cccd_on + 1u, SUF_BLE_HDL_BAS_LEVEL_CCCD);
    sim_emit_acl(&sim, handle, SUF_BLE_CID_ATT, cccd_on, sizeof(cccd_on));
    now_ms += 5u;
    suf_bt_runtime_tick(&rt, now_ms);
    drain_acl_with_nocp(&rt, &sim, handle, &now_ms);
    n = pop_tx_sdu(&sim, &acl_cursor, handle, &cid, sdu, sizeof(sdu));
    assert(cid == SUF_BLE_CID_ATT && n == 1u && sdu[0] == 0x13u);
    n = pop_tx_sdu(&sim, &acl_cursor, handle, &cid, sdu, sizeof(sdu));
    assert(cid == SUF_BLE_CID_ATT && n == 1u && sdu[0] == 0x13u);
    assert(rt.state == SUF_BT_STATE_CONNECTED);

    /* Input 0x1B notification matching independent 16-byte Xbox BLE vector. */
    suf_input_state_t in;
    memset(&in, 0, sizeof(in));
    in.buttons = SUF_BTN_A | SUF_BTN_MENU | SUF_BTN_DPAD_UP;
    in.lx = 32767; in.ly = -32767; in.rx = 0; in.ry = 0;
    in.lt = 65535u; in.rt = 0u;
    assert(suf_bt_runtime_send_input(&rt, &in, now_ms));
    drain_acl_with_nocp(&rt, &sim, handle, &now_ms);
    static const uint8_t k_ref_xbox_ntf[19] = {
        0x1Bu, 0x21u, 0x00u, /* ATT Handle Value NTF, handle 0x0021 */
        0xFFu, 0xFFu,        /* LX = 65535 */
        0xFFu, 0xFFu,        /* LY inverted = 65535 */
        0x00u, 0x80u,        /* RX = 32768 */
        0x00u, 0x80u,        /* RY = 32768 */
        0xFFu, 0x03u,        /* LT = 1023 */
        0x00u, 0x00u,        /* RT = 0 */
        0x01u,               /* Hat = UP (1) */
        0x01u,               /* A (bit0) */
        0x08u,               /* Menu (bit3) */
        0x00u                /* Share = 0 */
    };
    n = pop_tx_sdu(&sim, &acl_cursor, handle, &cid, sdu, sizeof(sdu));
    assert(cid == SUF_BLE_CID_ATT && n == sizeof(k_ref_xbox_ntf));
    assert(memcmp(sdu, k_ref_xbox_ntf, sizeof(k_ref_xbox_ntf)) == 0);

    /* Battery notification (73%). */
    assert(suf_bt_runtime_send_battery(&rt, 73u));
    drain_acl_with_nocp(&rt, &sim, handle, &now_ms);
    n = pop_tx_sdu(&sim, &acl_cursor, handle, &cid, sdu, sizeof(sdu));
    assert(cid == SUF_BLE_CID_ATT && n == 4u && sdu[0] == 0x1Bu &&
           suf_read_le16(sdu + 1u) == SUF_BLE_HDL_BAS_LEVEL_VAL && sdu[3] == 73u);

    /* Xbox BLE rumble Write_Cmd (0x52) -> haptics receives scaled left=80%, right=20%. */
    uint8_t rcmd[11] = { 0x52u, 0, 0, 0x0Fu, 50u, 0u, 80u, 20u, 10u, 0u, 0u };
    suf_write_le16(rcmd + 1u, SUF_BLE_HDL_HID_OUT_VAL);
    sim_emit_acl(&sim, handle, SUF_BLE_CID_ATT, rcmd, sizeof(rcmd));
    now_ms += 5u;
    suf_bt_runtime_tick(&rt, now_ms);
    assert(hap.active && hap.raw_left == (uint16_t)((80u * 65535u) / 100u));
    assert(hap.raw_right == (uint16_t)((20u * 65535u) / 100u));

    /* Disconnect -> returns to READY, stops haptics, restarts advertising. */
    sim.last_adv_enable = 0u;
    uint8_t disc[4] = { 0x00u, 0, 0, 0x13u };
    suf_write_le16(disc + 1u, handle);
    sim_emit_event(&sim, 0x05u, disc, sizeof(disc));
    now_ms += 5u;
    suf_bt_runtime_tick(&rt, now_ms);
    assert(rt.state == SUF_BT_STATE_READY && !hap.active && sim.last_adv_enable == 0x01u);

    /* Simulated reboot preserving only slots[]: verify derived (EDIV, Rand) fast reconnect & mismatches. */
    suf_bt_host_slot_t reboot_slots[SUF_BT_SLOT_COUNT];
    memcpy(reboot_slots, slots, sizeof(reboot_slots));
    sim_ctrl_t sim2;
    sim_init(&sim2, true);
    suf_bt_transport_ops_t ops2 = make_ops(&sim2);
    uint8_t active_slot2 = 0u;
    suf_profile_runtime_t prt2;
    memset(&prt2, 0, sizeof(prt2));
    suf_haptics_ctx_t hap2;
    suf_haptics_init(&hap2);
    suf_bt_runtime_t rt2;
    suf_bt_runtime_init(&rt2, &ops2, SUF_BT_MODE_BLE, SUF_PROFILE_XINPUT, reboot_slots, &active_slot2, &prt2, &hap2);
    assert(suf_bt_runtime_start(&rt2, 0u));
    uint32_t t2 = run_until_ready(&rt2, &sim2, 0u);

    uint8_t ltk_req_id[13] = { 0 };
    ltk_req_id[0] = 0x05u;
    suf_write_le16(ltk_req_id + 1u, handle);
    memcpy(ltk_req_id + 3u, exp_rand, 8u);
    suf_write_le16(ltk_req_id + 11u, exp_ediv);

    sim_emit_event(&sim2, 0x3Eu, le_cc, sizeof(le_cc));
    sim_emit_event(&sim2, 0x3Eu, ltk_req_id, sizeof(ltk_req_id));
    t2 += 5u;
    suf_bt_runtime_tick(&rt2, t2);
    assert(sim2.last_ltk_op == SUF_HCI_OP_LE_LTK_RPLY);
    assert(memcmp(sim2.last_ltk_reply, enc_info + 1u, 16u) == 0);

    /* Mismatched EDIV -> LE_LTK_Request_Negative_Reply (0x201B). */
    sim2.last_ltk_op = 0u;
    memset(sim2.last_ltk_reply, 0, 16u);
    suf_write_le16(ltk_req_id + 11u, (uint16_t)(exp_ediv ^ 1u));
    sim_emit_event(&sim2, 0x3Eu, ltk_req_id, sizeof(ltk_req_id));
    t2 += 5u;
    suf_bt_runtime_tick(&rt2, t2);
    assert(sim2.last_ltk_op == SUF_HCI_OP_LE_LTK_NEG_RPLY);

    /* Mismatched Rand -> LE_LTK_Request_Negative_Reply (0x201B). */
    sim2.last_ltk_op = 0u;
    suf_write_le16(ltk_req_id + 11u, exp_ediv);
    ltk_req_id[10] ^= 0x01u;
    sim_emit_event(&sim2, 0x3Eu, ltk_req_id, sizeof(ltk_req_id));
    t2 += 5u;
    suf_bt_runtime_tick(&rt2, t2);
    assert(sim2.last_ltk_op == SUF_HCI_OP_LE_LTK_NEG_RPLY);

    /* Zero (EDIV, Rand) on non-STK reconnect -> LE_LTK_Request_Negative_Reply (0x201B). */
    sim2.last_ltk_op = 0u;
    sim_emit_event(&sim2, 0x3Eu, ltk_req, sizeof(ltk_req));
    t2 += 5u;
    suf_bt_runtime_tick(&rt2, t2);
    assert(sim2.last_ltk_op == SUF_HCI_OP_LE_LTK_NEG_RPLY);
    printf("[PASS] test_ble_hogp_xbox_session\n");
}

static void test_slots_sleep_and_fault_recovery(void) {
    sim_ctrl_t sim;
    sim_init(&sim, false);
    suf_bt_transport_ops_t ops = make_ops(&sim);
    suf_bt_host_slot_t slots[SUF_BT_SLOT_COUNT];
    memset(slots, 0, sizeof(slots));
    uint8_t active_slot = 0u;
    suf_profile_runtime_t prt;
    memset(&prt, 0, sizeof(prt));
    suf_haptics_ctx_t hap;
    suf_haptics_init(&hap);
    suf_bt_runtime_t rt;

    static const uint8_t h0[6] = { 0x10, 0x00, 0x00, 0x00, 0x00, 0x01 };
    static const uint8_t h1[6] = { 0x10, 0x00, 0x00, 0x00, 0x00, 0x02 };
    static const uint8_t h2[6] = { 0x10, 0x00, 0x00, 0x00, 0x00, 0x03 };
    static const uint8_t key[16] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };
    assert(suf_bt_slot_save(slots, 0u, 0u, h0, key, SUF_PROFILE_SWITCH_PRO));
    assert(suf_bt_slot_save(slots, 1u, 0u, h1, key, SUF_PROFILE_SWITCH_PRO));
    assert(suf_bt_slot_save(slots, 2u, 0u, h2, key, SUF_PROFILE_UNIVERSAL_HID));

    suf_bt_runtime_init(&rt, &ops, SUF_BT_MODE_CLASSIC, SUF_PROFILE_SWITCH_PRO, slots, &active_slot, &prt, &hap);
    assert(suf_bt_runtime_slot_valid_mask(&rt) == 0x07u);
    assert(suf_bt_runtime_start(&rt, 0u));
    uint32_t now_ms = run_until_ready(&rt, &sim, 0u);

    /* Connect to slot 0 host, then switch to slot 1 -> disconnects and pages slot 1. */
    uint8_t ccmp[11] = { 0x00u, 0x0Cu, 0x00u, 0, 0, 0, 0, 0, 0, 0x01u, 0x00u };
    memcpy(ccmp + 3u, h0, 6u);
    sim_emit_event(&sim, 0x03u, ccmp, sizeof(ccmp));
    now_ms += 5u;
    suf_bt_runtime_tick(&rt, now_ms);
    assert(rt.state == SUF_BT_STATE_CONNECTING);

    assert(!suf_bt_runtime_switch_slot(&rt, 3u, now_ms)); /* Empty slot rejected. */
    assert(active_slot == 0u);
    assert(suf_bt_runtime_switch_slot(&rt, 1u, now_ms));
    assert(active_slot == 1u && sim.saw_disconnect_cmd);

    uint8_t disc[4] = { 0x00u, 0x0Cu, 0x00u, 0x13u };
    sim_emit_event(&sim, 0x05u, disc, sizeof(disc));
    now_ms += 5u;
    suf_bt_runtime_tick(&rt, now_ms);
    assert(sim.saw_create_conn && memcmp(sim.last_page_addr, h1, 6u) == 0);

    /* Prepare sleep keeps DTCM slots intact; resume restores READY. */
    suf_bt_runtime_prepare_sleep(&rt, now_ms);
    assert(rt.state == SUF_BT_STATE_SUSPENDED);
    assert(suf_bt_runtime_slot_valid_mask(&rt) == 0x07u);
    suf_bt_runtime_resume(&rt, now_ms + 100u);
    assert(rt.state == SUF_BT_STATE_READY);

    /* Clear 1 slot, then clear all. */
    assert(suf_bt_runtime_clear_slot(&rt, 1u));
    assert(suf_bt_runtime_slot_valid_mask(&rt) == 0x05u);
    suf_bt_runtime_clear_all_slots(&rt);
    assert(suf_bt_runtime_slot_valid_mask(&rt) == 0x00u);

    /* UART RX error -> FAULT latched cleanly with zero reset loop. */
    uint32_t resets_before = sim.reset_radio_calls;
    sim.inject_uart_rx_err = true;
    now_ms += 5u;
    suf_bt_runtime_tick(&rt, now_ms);
    assert(rt.state == SUF_BT_STATE_FAULT);
    assert(rt.fault_count == 1u && rt.last_error == SUF_BT_ERR_UART_RX);
    for (int i = 0; i < 20; i++) {
        now_ms += 10u;
        suf_bt_runtime_tick(&rt, now_ms);
    }
    assert(rt.state == SUF_BT_STATE_FAULT && rt.fault_count == 1u);
    assert(sim.reset_radio_calls == resets_before);
    printf("[PASS] test_slots_sleep_and_fault_recovery\n");
}

int main(void) {
    printf("sizeof(suf_bt_runtime_t) = %zu bytes\n", sizeof(suf_bt_runtime_t));
    test_missing_hcd_safe_degradation();
    test_classic_17_step_switch_pro();
    test_ble_hogp_xbox_session();
    test_slots_sleep_and_fault_recovery();
    printf("ALL BT SESSION TESTS PASSED\n");
    return 0;
}
