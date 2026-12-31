/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../../firmware/bluetooth/ble_crypto.h"
#include "../../firmware/core/runtime.h"

/* Minimal valid BCM43458F HCD blob: Write_RAM + Launch_RAM. */
static const uint8_t k_test_hcd[] = {
    0x4Cu, 0xFCu, 0x06u, 0x00u, 0x00u, 0x20u, 0x00u, 0xDEu, 0xADu,
    0x4Eu, 0xFCu, 0x04u, 0x00u, 0x00u, 0x20u, 0x00u
};

/* ---------------- Simulated NOR Flash (3 x 4 KiB sectors; sector 0 protected) ---------------- */
#define SIM_NOR_SECTORS  3u
#define SIM_NOR_ERASE_SZ 4096u
#define SIM_NOR_PAGE_SZ  256u
#define SIM_NOR_CAP      (SIM_NOR_SECTORS * SIM_NOR_ERASE_SZ)
#define SIM_NOR_SLOT0    SIM_NOR_ERASE_SZ
#define SIM_NOR_SLOT1    (2u * SIM_NOR_ERASE_SZ)

typedef struct {
    uint8_t mem[SIM_NOR_CAP];
    uint32_t erase_calls;
    uint32_t program_calls;
    bool fail_program;
} sim_nor_t;

static void sim_nor_init(sim_nor_t *n) {
    memset(n, 0, sizeof(*n));
    memset(n->mem, 0xFF, sizeof(n->mem));
}

static bool sim_nor_identify(void *ctx, suf_nor_geometry_t *g) {
    (void)ctx;
    *g = (suf_nor_geometry_t){
        .jedec_id = 0xEF4017u,
        .capacity = SIM_NOR_CAP,
        .erase_size = SIM_NOR_ERASE_SZ,
        .page_size = SIM_NOR_PAGE_SZ,
        .program_unit = 1u,
        .programs_per_page = 16u
    };
    return true;
}

static bool sim_nor_read(void *ctx, uint32_t off, uint8_t *dst, size_t len) {
    sim_nor_t *n = (sim_nor_t *)ctx;
    if (off > SIM_NOR_CAP || len > SIM_NOR_CAP - off) return false;
    memcpy(dst, n->mem + off, len);
    return true;
}

static bool sim_nor_erase(void *ctx, uint32_t off) {
    sim_nor_t *n = (sim_nor_t *)ctx;
    if ((off % SIM_NOR_ERASE_SZ) != 0u || off >= SIM_NOR_CAP) return false;
    memset(n->mem + off, 0xFF, SIM_NOR_ERASE_SZ);
    n->erase_calls++;
    return true;
}

static bool sim_nor_program(void *ctx, uint32_t off, const uint8_t *src, size_t len) {
    sim_nor_t *n = (sim_nor_t *)ctx;
    if (n->fail_program || off > SIM_NOR_CAP || len > SIM_NOR_CAP - off) return false;
    for (size_t i = 0u; i < len; ++i) {
        n->mem[off + i] &= src[i];
    }
    n->program_calls++;
    return true;
}

static const suf_nor_range_t k_sim_nor_protected[] = {
    { 0u, SIM_NOR_ERASE_SZ } /* Bootloader / protected region outside slots. */
};

static const suf_nor_policy_t k_sim_nor_policy = {
    .expected = {
        .jedec_id = 0xEF4017u,
        .capacity = SIM_NOR_CAP,
        .erase_size = SIM_NOR_ERASE_SZ,
        .page_size = SIM_NOR_PAGE_SZ,
        .program_unit = 1u,
        .programs_per_page = 16u
    },
    .reserved = { SIM_NOR_SLOT0, 2u * SIM_NOR_ERASE_SZ },
    .slots = { SIM_NOR_SLOT0, SIM_NOR_SLOT1 },
    .protected_ranges = k_sim_nor_protected,
    .protected_count = 1u
};

/* ---------------- Simulated BCM43458F UART H4 Radio ---------------- */
#define SIM_RX_CAP   8192u
#define SIM_MAX_PKTS 256u
#define SIM_PKT_CAP  768u

typedef struct {
    uint8_t data[SIM_PKT_CAP];
    size_t len;
} sim_pkt_t;

typedef struct {
    bool hcd_present;
    bool inject_uart_rx_err;
    uint32_t rx_delay_ticks;
    uint32_t rx_delay_rem;
    uint32_t uart_init_calls;
    uint32_t reset_radio_calls;
    uint32_t power_off_calls;
    uint8_t entropy_seed;

    uint8_t rx_buf[SIM_RX_CAP];
    size_t rx_head;
    size_t rx_tail;
    size_t rx_len;

    sim_pkt_t tx_acls[SIM_MAX_PKTS];
    size_t tx_acl_head;
    size_t tx_acl_count;

    bool record_acls;
    bool ble_mode;
    uint8_t bd_addr[6];
    uint16_t classic_mtu;
    uint16_t classic_credits;
    uint16_t le_mtu;
    uint16_t le_credits;
    bool saw_link_policy_0005;
    char captured_name[32];
    uint8_t captured_adv[32];
    uint8_t captured_adv_len;
    uint16_t last_ltk_op;
    uint8_t last_ltk_reply[16];
    bool saw_disconnect_cmd;
    bool saw_create_conn;
    uint8_t last_scan_enable;
    uint8_t last_adv_enable;
    uint32_t tx_acl_total;
} sim_radio_t;

static void sim_radio_init(sim_radio_t *s, bool ble_mode) {
    memset(s, 0, sizeof(*s));
    s->hcd_present = true;
    s->ble_mode = ble_mode;
    s->record_acls = true;
    s->bd_addr[0] = 0x11u; s->bd_addr[1] = 0x22u; s->bd_addr[2] = 0x33u;
    s->bd_addr[3] = 0x44u; s->bd_addr[4] = 0x55u; s->bd_addr[5] = 0x66u;
    s->classic_mtu = 251u;
    s->classic_credits = 4u;
    s->le_mtu = 27u;
    s->le_credits = 4u;
    s->entropy_seed = 0x10u;
}

static void sim_push_rx(sim_radio_t *s, const uint8_t *data, size_t len) {
    assert(s->rx_len + len <= SIM_RX_CAP);
    for (size_t i = 0u; i < len; ++i) {
        s->rx_buf[s->rx_tail] = data[i];
        s->rx_tail = (s->rx_tail + 1u) % SIM_RX_CAP;
    }
    s->rx_len += len;
}

static void sim_emit_event(sim_radio_t *s, uint8_t code, const uint8_t *params, uint8_t plen) {
    uint8_t hdr[3] = { SUF_H4_EVENT, code, plen };
    sim_push_rx(s, hdr, 3u);
    if (plen > 0u) sim_push_rx(s, params, plen);
}

static void sim_emit_cmd_complete(
    sim_radio_t *s, uint16_t op, uint8_t status, const uint8_t *extra, uint8_t elen) {
    uint8_t p[64];
    p[0] = 1u;
    suf_write_le16(p + 1u, op);
    p[3] = status;
    if (elen > 0u) memcpy(p + 4u, extra, elen);
    sim_emit_event(s, 0x0Eu, p, (uint8_t)(4u + elen));
}

static void sim_emit_cmd_status(sim_radio_t *s, uint16_t op, uint8_t status) {
    uint8_t p[4] = { status, 1u, 0u, 0u };
    suf_write_le16(p + 2u, op);
    sim_emit_event(s, 0x0Fu, p, 4u);
}

static void sim_emit_nocp(sim_radio_t *s, uint16_t handle, uint16_t completed) {
    uint8_t p[5] = { 1u, 0u, 0u, 0u, 0u };
    suf_write_le16(p + 1u, handle);
    suf_write_le16(p + 3u, completed);
    sim_emit_event(s, 0x13u, p, 5u);
}

static void sim_emit_acl(sim_radio_t *s, uint16_t handle, uint16_t cid, const uint8_t *sdu, size_t len) {
    uint8_t hdr[9];
    hdr[0] = SUF_H4_ACL;
    suf_write_le16(hdr + 1u, (uint16_t)(handle | 0x2000u));
    suf_write_le16(hdr + 3u, (uint16_t)(len + 4u));
    suf_write_le16(hdr + 5u, (uint16_t)len);
    suf_write_le16(hdr + 7u, cid);
    sim_push_rx(s, hdr, 9u);
    if (len > 0u) sim_push_rx(s, sdu, len);
}

static void sim_handle_cmd(sim_radio_t *s, const uint8_t *buf, size_t len) {
    assert(len >= 4u && buf[0] == 0x01u);
    uint16_t op = suf_read_le16(buf + 1u);
    uint8_t plen = buf[3];
    const uint8_t *p = buf + 4u;
    assert(len == (size_t)(4u + plen));
    switch (op) {
    case SUF_HCI_OP_RESET:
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
        if (plen == 2u && suf_read_le16(p) == SUF_SWITCH2_LINK_POLICY) s->saw_link_policy_0005 = true;
        sim_emit_cmd_complete(s, op, 0u, NULL, 0u);
        break;
    case SUF_HCI_OP_WRITE_LOCAL_NAME:
        memset(s->captured_name, 0, sizeof(s->captured_name));
        for (size_t i = 0u; i < 31u && i < plen && p[i] != 0u; ++i) s->captured_name[i] = (char)p[i];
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
        uint8_t extra[7] = { 0 };
        suf_write_le16(extra, s->classic_mtu);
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
        uint8_t extra[3] = { 0 };
        suf_write_le16(extra, s->le_mtu);
        extra[2] = (uint8_t)s->le_credits;
        sim_emit_cmd_complete(s, op, 0u, extra, 3u);
        break;
    }
    case SUF_HCI_OP_ACCEPT_CONN_REQ:
    case SUF_HCI_OP_DISCONNECT:
        if (op == SUF_HCI_OP_DISCONNECT) s->saw_disconnect_cmd = true;
        sim_emit_cmd_status(s, op, 0u);
        break;
    case SUF_HCI_OP_CREATE_CONN:
        s->saw_create_conn = true;
        sim_emit_cmd_status(s, op, 0u);
        break;
    case SUF_HCI_OP_LE_LTK_RPLY:
        s->last_ltk_op = op;
        memcpy(s->last_ltk_reply, p + 2u, 16u);
        sim_emit_cmd_complete(s, op, 0u, p, 2u);
        break;
    case SUF_HCI_OP_LE_LTK_NEG_RPLY:
        s->last_ltk_op = op;
        sim_emit_cmd_complete(s, op, 0u, p, 2u);
        break;
    default:
        assert(false && "Unexpected HCI opcode");
    }
}

/* ---------------- Simulated Complete Board ---------------- */
typedef struct {
    uint32_t now_ms;
    uint32_t gpio_active_low;
    uint16_t stick_adc[4];
    uint16_t trig_adc[2];
    bool fail_adc;

    /* I2C devices: BQ2742X (0x55), BQ25601 (0x6B), WM8904 (0x1A), TS3A227E (0x3B), LP5562 (0x30). */
    uint16_t bq_volt_mv;
    uint16_t bq_flags;
    int16_t bq_curr_ma;
    uint16_t bq_soc;
    uint8_t bq_chg_status;
    uint16_t wm_regs[256];
    uint8_t ts_reg_0b;
    uint8_t lp_regs[256];
    uint32_t lp_writes;
    bool fail_wm_probe;

    /* SAI/eDMA sim. */
    bool sai_tx_active;
    bool sai_rx_active;
    int16_t *rx_slot_ptr[SUF_SAI_PING_PONG];
    uint32_t dma_tx_submits;
    uint32_t dma_rx_submits;
    uint32_t last_tx_buf;
    uint32_t last_rx_buf;

    /* Haptics PWM capture. */
    uint16_t last_pwm_left;
    uint16_t last_pwm_right;
    uint32_t pwm_calls;

    /* USB sim capture. */
    uint32_t usb_task_calls;
    uint32_t usb_input_calls;
    uint32_t usb_reenum_calls;
    uint32_t reboot_calls;
    uint32_t sleep_calls;
    suf_input_state_t last_usb_input;

    sim_radio_t radio;
    sim_nor_t nor;
    suf_i2c_bus_t i2c1;
    suf_i2c_bus_t i2c2;
    suf_sai_dma_ops_t sai_ops;
    suf_nor_ops_t nor_ops;
    suf_board_ops_t ops;
} sim_board_t;

static int sb_i2c1_write(void *ctx, uint8_t addr, uint8_t reg, const uint8_t *data, size_t len) {
    sim_board_t *b = (sim_board_t *)ctx;
    if (addr == SUF_WM8904_I2C_ADDR && len == 2u) {
        if (b->fail_wm_probe) return -1;
        if (reg == 0x6fu && suf_read_be16(data)==0x100u) b->wm_regs[0x70] = 22u << 4;
        b->wm_regs[reg] = (reg == SUF_WM8904_REG_SW_RESET)
                              ? SUF_WM8904_CHIP_ID
                              : suf_read_be16(data);
        return 0;
    }
    return -1;
}

static int sb_i2c1_read(void *ctx, uint8_t addr, uint8_t reg, uint8_t *data, size_t len) {
    sim_board_t *b = (sim_board_t *)ctx;
    if (addr == SUF_BQ2742X_I2C_ADDR && len == 2u) {
        uint16_t v = 0u;
        if (reg == SUF_BQ2742X_REG_VOLT) v = b->bq_volt_mv;
        else if (reg == SUF_BQ2742X_REG_FLAGS) v = b->bq_flags;
        else if (reg == SUF_BQ2742X_REG_AVG_CUR) v = (uint16_t)b->bq_curr_ma;
        else if (reg == SUF_BQ2742X_REG_SOC) v = b->bq_soc;
        suf_write_le16(data, v);
        return 0;
    }
    if (addr == SUF_BQ25601_I2C_ADDR && reg == SUF_BQ25601_REG_STATUS && len == 1u) {
        data[0] = b->bq_chg_status;
        return 0;
    }
    if (addr == SUF_WM8904_I2C_ADDR && len == 2u) {
        if (b->fail_wm_probe) return -1;
        suf_write_be16(data, b->wm_regs[reg]);
        return 0;
    }
    if (addr == SUF_TS3A227E_I2C_ADDR && reg == SUF_TS3A227E_REG_ACCESSORY && len == 1u) {
        data[0] = b->ts_reg_0b;
        return 0;
    }
    return -1;
}

static int sb_i2c2_write(void *ctx, uint8_t addr, uint8_t reg, const uint8_t *data, size_t len) {
    sim_board_t *b = (sim_board_t *)ctx;
    if (addr == SUF_LP5562_I2C_ADDR && len == 1u) {
        /* Hardware invariant: Stadia PCB has NO Blue LED populated (reg 0x02 == 0). */
        if (reg == SUF_LP5562_REG_B_PWM) assert(data[0] == 0u);
        b->lp_regs[reg] = data[0];
        b->lp_writes++;
        return 0;
    }
    return -1;
}

static int sb_i2c2_read(void *ctx, uint8_t addr, uint8_t reg, uint8_t *data, size_t len) {
    sim_board_t *b = (sim_board_t *)ctx;
    if (addr == SUF_LP5562_I2C_ADDR && len == 1u) {
        data[0] = b->lp_regs[reg];
        return 0;
    }
    return -1;
}

static bool sb_sai_start(void *ctx, bool tx, bool rx) {
    sim_board_t *b = (sim_board_t *)ctx;
    if (tx) b->sai_tx_active = true;
    if (rx) b->sai_rx_active = true;
    return true;
}

static bool sb_sai_stop(void *ctx, bool tx, bool rx) {
    sim_board_t *b = (sim_board_t *)ctx;
    if (tx) b->sai_tx_active = false;
    if (rx) b->sai_rx_active = false;
    return true;
}

static void sb_sai_clean(void *ctx, const void *addr, size_t len) {
    (void)ctx;
    assert(((uintptr_t)addr % 32u) == 0u && len > 0u);
}

static void sb_sai_invalidate(void *ctx, void *addr, size_t len) {
    (void)ctx;
    assert(((uintptr_t)addr % 32u) == 0u && (len % 32u) == 0u);
}

static bool sb_sai_submit_tx(void *ctx, uint8_t idx, const int16_t *stereo, size_t frames) {
    sim_board_t *b = (sim_board_t *)ctx;
    (void)stereo;
    (void)frames;
    b->last_tx_buf = idx;
    b->dma_tx_submits++;
    return true;
}

static bool sb_sai_submit_rx(void *ctx, uint8_t idx, int16_t *mono, size_t frames) {
    sim_board_t *b = (sim_board_t *)ctx;
    (void)frames;
    b->last_rx_buf = idx;
    b->rx_slot_ptr[idx] = mono;
    b->dma_rx_submits++;
    return true;
}

static bool sb_uart_init(void *ctx, uint32_t baud) {
    sim_radio_t *r = (sim_radio_t *)ctx;
    assert(baud == 115200u);
    r->uart_init_calls++;
    return true;
}

static int sb_uart_rx(void *ctx, uint8_t *buf, size_t cap, size_t *got) {
    sim_radio_t *r = (sim_radio_t *)ctx;
    if (r->inject_uart_rx_err) {
        *got = 0u;
        return -1;
    }
    if (r->rx_delay_rem > 0u) {
        r->rx_delay_rem--;
        *got = 0u;
        return 0;
    }
    if (r->rx_delay_ticks > 0u && r->rx_len > 0u) {
        r->rx_delay_rem = r->rx_delay_ticks;
    }
    size_t n = (r->rx_len < cap) ? r->rx_len : cap;
    for (size_t i = 0u; i < n; ++i) {
        buf[i] = r->rx_buf[r->rx_head];
        r->rx_head = (r->rx_head + 1u) % SIM_RX_CAP;
    }
    r->rx_len -= n;
    *got = n;
    return 0;
}

static int sb_uart_tx(void *ctx, const uint8_t *buf, size_t len) {
    sim_radio_t *r = (sim_radio_t *)ctx;
    if (buf[0] == 0x01u) {
        sim_handle_cmd(r, buf, len);
    } else if (buf[0] == SUF_H4_ACL) {
        r->tx_acl_total++;
        if (r->record_acls && r->tx_acl_count < SIM_MAX_PKTS && len <= SIM_PKT_CAP) {
            size_t slot = (r->tx_acl_head + r->tx_acl_count++) % SIM_MAX_PKTS;
            memcpy(r->tx_acls[slot].data, buf, len);
            r->tx_acls[slot].len = len;
        }
    }
    return 0;
}

static bool sb_reset_radio(void *ctx) {
    ((sim_radio_t *)ctx)->reset_radio_calls++;
    return true;
}

static void sb_power_off_radio(void *ctx) {
    ((sim_radio_t *)ctx)->power_off_calls++;
}

static bool sb_get_hcd(void *ctx, const uint8_t **blob_out, size_t *size_out) {
    sim_radio_t *r = (sim_radio_t *)ctx;
    if (!r->hcd_present) return false;
    *blob_out = k_test_hcd;
    *size_out = sizeof(k_test_hcd);
    return true;
}

static bool sb_get_entropy(void *ctx, uint8_t *out, size_t len) {
    sim_radio_t *r = (sim_radio_t *)ctx;
    for (size_t i = 0u; i < len; ++i) out[i] = (uint8_t)(r->entropy_seed + (uint8_t)i);
    r->entropy_seed = (uint8_t)(r->entropy_seed + 0x23u);
    return true;
}

static uint32_t sb_millis(void *ctx) { return ((sim_board_t *)ctx)->now_ms; }
static uint32_t sb_read_buttons(void *ctx) { return ((sim_board_t *)ctx)->gpio_active_low; }

static bool sb_read_adc(void *ctx, suf_raw_input_t *raw) {
    sim_board_t *b = (sim_board_t *)ctx;
    if (b->fail_adc) return false;
    raw->gpio_active_low = b->gpio_active_low;
    for (size_t i = 0u; i < 4u; ++i) raw->stick_adc[i] = b->stick_adc[i];
    for (size_t i = 0u; i < 2u; ++i) raw->trig_adc[i] = b->trig_adc[i];
    return true;
}

static bool test_clock_ok(void *ctx) { return ctx != NULL; }

static bool sb_set_haptics_pwm(void *ctx, uint16_t l, uint16_t r) {
    sim_board_t *b = (sim_board_t *)ctx;
    b->last_pwm_left = l;
    b->last_pwm_right = r;
    b->pwm_calls++;
    return true;
}

static void sb_usb_task(void *ctx, suf_usb_ctx_t *usb, uint32_t now_ms) {
    (void)usb;
    (void)now_ms;
    ((sim_board_t *)ctx)->usb_task_calls++;
}

static void sb_usb_send_input(void *ctx, suf_usb_ctx_t *usb, const suf_input_state_t *st, uint32_t now_ms) {
    sim_board_t *b = (sim_board_t *)ctx;
    (void)usb;
    (void)now_ms;
    b->usb_input_calls++;
    b->last_usb_input = *st;
}

static void sb_usb_reenum(void *ctx, suf_usb_ctx_t *usb, uint32_t now_ms) {
    (void)usb;
    (void)now_ms;
    ((sim_board_t *)ctx)->usb_reenum_calls++;
}

static void sb_enter_stop_sleep(void *ctx) { ((sim_board_t *)ctx)->sleep_calls++; }
static void sb_reboot_normal(void *ctx) { ((sim_board_t *)ctx)->reboot_calls++; }

static void sim_board_init(sim_board_t *b, bool ble_mode, bool use_nor) {
    memset(b, 0, sizeof(*b));
    b->gpio_active_low = SUF_BTN_ALL_MASK;
    for (size_t i = 0u; i < 4u; ++i) b->stick_adc[i] = 2048u;
    b->trig_adc[0] = 1740u;
    b->trig_adc[1] = 1740u;
    b->bq_volt_mv = 4050u;
    b->bq_flags = SUF_BQ2742X_FLAG_BAT_DET;
    b->bq_curr_ma = 350;
    b->bq_soc = 73u;
    b->bq_chg_status = 0x14u; /* Fast charging + PG_STAT (usb_power=1). */
    b->wm_regs[SUF_WM8904_REG_SW_RESET] = SUF_WM8904_CHIP_ID;
    b->ts_reg_0b = 0x00u;

    sim_radio_init(&b->radio, ble_mode);
    sim_nor_init(&b->nor);

    b->i2c1 = (suf_i2c_bus_t){ b, sb_i2c1_write, sb_i2c1_read };
    b->i2c2 = (suf_i2c_bus_t){ b, sb_i2c2_write, sb_i2c2_read };
    b->sai_ops = (suf_sai_dma_ops_t){
        b, sb_sai_start, sb_sai_stop, sb_sai_clean, sb_sai_invalidate, sb_sai_submit_tx, sb_sai_submit_rx
    };
    b->nor_ops = (suf_nor_ops_t){
        &b->nor, sim_nor_identify, sim_nor_read, sim_nor_erase, sim_nor_program
    };
    b->ops = (suf_board_ops_t){
        .ctx = b,
        .millis = sb_millis,
        .read_buttons = sb_read_buttons,
        .read_adc = sb_read_adc,
        .i2c1 = &b->i2c1,
        .i2c2 = &b->i2c2,
        .bt_ops = {
            .ctx = &b->radio,
            .uart_init = sb_uart_init,
            .uart_rx = sb_uart_rx,
            .uart_tx = sb_uart_tx,
            .reset_radio = sb_reset_radio,
            .power_off_radio = sb_power_off_radio,
            .get_hcd = sb_get_hcd,
            .get_entropy = sb_get_entropy
        },
        .sai_ops = &b->sai_ops,
        .nor_ops = use_nor ? &b->nor_ops : NULL,
        .nor_policy = use_nor ? &k_sim_nor_policy : NULL,
        .prepare_audio_clock = test_clock_ok,
        .set_haptics_pwm = sb_set_haptics_pwm,
        .usb_task = sb_usb_task,
        .usb_send_input = sb_usb_send_input,
        .usb_reenum = sb_usb_reenum,
        .enter_stop_sleep = sb_enter_stop_sleep,
        .reboot_normal = sb_reboot_normal,
        .audio_hw_verified = false,
        .haptics_hw_verified = false,
        .bt_enabled = true,
        .bt_default_mode = ble_mode ? SUF_BT_MODE_BLE : SUF_BT_MODE_CLASSIC
    };
}

static void step_ms(suf_runtime_t *rt, sim_board_t *b, uint32_t ms) {
    for (uint32_t i = 0u; i < ms; ++i) {
        b->now_ms++;
        suf_runtime_tick(rt);
    }
}

static void drain_tx_nocp(suf_runtime_t *rt, sim_board_t *b, uint16_t handle) {
    for (int i = 0; i < 8; ++i) {
        if (rt->bt_rt.acl_tx.outstanding > 0u) {
            sim_emit_nocp(&b->radio, handle, rt->bt_rt.acl_tx.outstanding);
        }
        step_ms(rt, b, 1u);
        if (rt->bt_rt.acl_tx.count == 0u && rt->bt_rt.acl_tx.outstanding == 0u) break;
    }
}

static void clear_tx_acls(sim_radio_t *r) {
    r->tx_acl_head = 0u;
    r->tx_acl_count = 0u;
}

static size_t pop_tx_sdu(sim_radio_t *r, uint16_t handle, uint16_t *cid_out, uint8_t *out, size_t cap) {
    size_t got = 0u, expected = 0u;
    while (r->tx_acl_count > 0u) {
        const sim_pkt_t *p = &r->tx_acls[r->tx_acl_head];
        r->tx_acl_head = (r->tx_acl_head + 1u) % SIM_MAX_PKTS;
        r->tx_acl_count--;
        uint16_t flags = suf_read_le16(p->data + 1u);
        assert((flags & 0x0FFFu) == handle);
        uint8_t pb = (uint8_t)((flags >> 12) & 0x03u);
        uint16_t acl_len = suf_read_le16(p->data + 3u);
        if (pb == 2u) {
            expected = suf_read_le16(p->data + 5u);
            *cid_out = suf_read_le16(p->data + 7u);
            size_t chunk = acl_len - 4u;
            assert(chunk <= cap);
            memcpy(out, p->data + 9u, chunk);
            got = chunk;
        } else {
            assert(pb == 1u && expected > 0u && got + acl_len <= cap);
            memcpy(out + got, p->data + 5u, acl_len);
            got += acl_len;
        }
        if (got == expected) return got;
    }
    return 0u;
}

static void wait_bt_ready(suf_runtime_t *rt, sim_board_t *b) {
    for (int i = 0; i < 1000 && rt->bt_rt.state != SUF_BT_STATE_READY; ++i) {
        step_ms(rt, b, 1u);
        assert(rt->bt_rt.state != SUF_BT_STATE_FAULT);
    }
    assert(rt->bt_rt.state == SUF_BT_STATE_READY);
}

static void open_classic_chan(
    suf_runtime_t *rt, sim_board_t *b, uint16_t handle, uint16_t psm, uint16_t peer_cid, uint8_t req_id) {
    clear_tx_acls(&b->radio);
    uint8_t conn_req[8] = { 0x02u, req_id, 0x04u, 0x00u, 0, 0, 0, 0 };
    suf_write_le16(conn_req + 4u, psm);
    suf_write_le16(conn_req + 6u, peer_cid);
    sim_emit_acl(&b->radio, handle, SUF_CLASSIC_SIGNAL_CID, conn_req, sizeof(conn_req));
    step_ms(rt, b, 1u);
    drain_tx_nocp(rt, b, handle);

    uint16_t cid = 0u;
    uint8_t sdu[64];
    size_t n = pop_tx_sdu(&b->radio, handle, &cid, sdu, sizeof(sdu));
    assert(cid == SUF_CLASSIC_SIGNAL_CID && n == 12u && sdu[0] == 0x03u);
    uint16_t local_cid = suf_read_le16(sdu + 4u);

    /* Device sends config req; reply success. */
    n = pop_tx_sdu(&b->radio, handle, &cid, sdu, sizeof(sdu));
    assert(cid == SUF_CLASSIC_SIGNAL_CID && sdu[0] == 0x04u);
    uint8_t cfg_rsp[10] = { 0x05u, sdu[1], 0x06u, 0x00u, 0, 0, 0, 0, 0, 0 };
    suf_write_le16(cfg_rsp + 4u, local_cid);
    sim_emit_acl(&b->radio, handle, SUF_CLASSIC_SIGNAL_CID, cfg_rsp, sizeof(cfg_rsp));

    /* Host sends config req. */
    uint8_t host_cfg[12] = { 0x04u, (uint8_t)(req_id + 1u), 0x08u, 0x00u, 0, 0, 0, 0, 0x01u, 0x02u, 0xA0u, 0x02u };
    suf_write_le16(host_cfg + 4u, local_cid);
    sim_emit_acl(&b->radio, handle, SUF_CLASSIC_SIGNAL_CID, host_cfg, sizeof(host_cfg));
    step_ms(rt, b, 1u);
    drain_tx_nocp(rt, b, handle);
    clear_tx_acls(&b->radio);
}

static void connect_classic_hid(suf_runtime_t *rt, sim_board_t *b, uint16_t handle, const uint8_t peer[6]) {
    uint8_t creq[10];
    memcpy(creq, peer, 6u);
    creq[6] = 0x04u; creq[7] = 0x05u; creq[8] = 0x00u; creq[9] = 0x01u;
    sim_emit_event(&b->radio, 0x04u, creq, sizeof(creq));
    step_ms(rt, b, 1u);
    uint8_t ccmp[11] = { 0 };
    suf_write_le16(ccmp + 1u, handle);
    memcpy(ccmp + 3u, peer, 6u);
    ccmp[9] = 0x01u;
    sim_emit_event(&b->radio, 0x03u, ccmp, sizeof(ccmp));
    uint8_t auth[3] = { 0 };
    suf_write_le16(auth + 1u, handle);
    sim_emit_event(&b->radio, 0x06u, auth, sizeof(auth));
    uint8_t enc[4] = { 0u, 0u, 0u, 0x01u };
    suf_write_le16(enc + 1u, handle);
    sim_emit_event(&b->radio, 0x08u, enc, sizeof(enc));
    step_ms(rt, b, 1u);
    open_classic_chan(rt, b, handle, SUF_CLASSIC_HID_CONTROL_PSM, 0x0051u, 0x10u);
    open_classic_chan(rt, b, handle, SUF_CLASSIC_HID_INTERRUPT_PSM, 0x0052u, 0x20u);
    assert(rt->bt_rt.state == SUF_BT_STATE_CONNECTED);
}

static void connect_le(suf_runtime_t *rt, sim_board_t *b, uint16_t handle, const uint8_t peer[6]) {
    uint8_t meta[19] = { 0 };
    meta[0] = 0x01u; /* LE Connection Complete */
    suf_write_le16(meta + 2u, handle);
    meta[4] = 0x01u; /* Slave */
    meta[5] = 0x01u; /* Random address */
    memcpy(meta + 6u, peer, 6u);
    sim_emit_event(&b->radio, 0x3Eu, meta, sizeof(meta));
    step_ms(rt, b, 1u);
    assert(rt->bt_rt.state == SUF_BT_STATE_CONNECTING);
}

static void emit_disconnect(suf_runtime_t *rt, sim_board_t *b, uint16_t handle) {
    uint8_t d[4] = { 0x00u, 0u, 0u, 0x13u };
    suf_write_le16(d + 1u, handle);
    sim_emit_event(&b->radio, 0x05u, d, sizeof(d));
    step_ms(rt, b, 2u);
}

static void write_cccd(suf_runtime_t *rt, sim_board_t *b, uint16_t handle, uint16_t cccd_hdl, uint16_t val) {
    uint8_t req[5] = { 0x12u, 0, 0, 0, 0 };
    suf_write_le16(req + 1u, cccd_hdl);
    suf_write_le16(req + 3u, val);
    sim_emit_acl(&b->radio, handle, SUF_BLE_CID_ATT, req, sizeof(req));
    step_ms(rt, b, 1u);
    drain_tx_nocp(rt, b, handle);
}

static void save_profile_to_nor(sim_board_t *b, suf_profile_id_t prof, bool usb_audio) {
    suf_nor_store_t st;
    assert(suf_nor_store_open(&st, &b->nor_ops, &k_sim_nor_policy));
    suf_settings_t cfg;
    suf_settings_defaults(&cfg);
    cfg.active_profile = (uint8_t)prof;
    cfg.usb_audio_enable = usb_audio ? 1u : 0u;
    suf_settings_refresh_crc(&cfg);
    assert(suf_store_save(&st.store, &cfg));
}

/* ---------------- Scenario A: USB HID + controls + battery + LP5562 ---------------- */
static void test_scenario_a_usb_controls_battery_led(void) {
    sim_board_t b;
    sim_board_init(&b, false, false);
    b.radio.hcd_present = false;
    suf_runtime_t rt;
    assert(suf_runtime_init(&rt, &b.ops));

    b.gpio_active_low = SUF_BTN_ALL_MASK & ~SUF_BTN_A;
    b.stick_adc[0] = 3200u;
    b.trig_adc[0] = 600u;
    step_ms(&rt, &b, 260u);

    assert(b.usb_input_calls == 260u);
    assert((b.last_usb_input.buttons & SUF_BTN_A) != 0u);
    assert(b.last_usb_input.lx > 20000);
    assert(b.last_usb_input.lt > 50000u);
    assert(b.lp_writes > 0u);
    assert(b.lp_regs[SUF_LP5562_REG_B_PWM] == 0u);
    assert(rt.fault_mask == 0u);

    uint8_t req[2] = { SUF_VENDOR_INFO_TELEMETRY, 0x00u }, resp[64];
    assert(suf_vendor_handle_packet(&rt.vendor, req, 2u, resp, sizeof(resp)) == 64u);
    assert(resp[1] == 0u && resp[2] == SUF_FW_VERSION_MAJOR && resp[3] == SUF_FW_VERSION_MINOR && resp[8] == 73u);
    assert(resp[40] == SUF_BT_STATE_NO_HCD && resp[46] == 0u && resp[47] == 0u);
    printf("[PASS] Scenario A: USB HID + controls + battery + LP5562\n");
}

/* ---------------- Scenario B: BT Classic Switch Pro + HD rumble ---------------- */
static void test_scenario_b_classic_switch_pro(void) {
    sim_board_t b;
    sim_board_init(&b, false, true);
    b.ops.haptics_hw_verified = true;
    save_profile_to_nor(&b, SUF_PROFILE_SWITCH_PRO, false);

    suf_runtime_t rt;
    assert(suf_runtime_init(&rt, &b.ops));
    wait_bt_ready(&rt, &b);
    assert(b.radio.saw_link_policy_0005);

    static const uint8_t peer[6] = { 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0x01 };
    connect_classic_hid(&rt, &b, 0x0040u, peer);

    /* Switch to full report mode (0x03 0x30) and enable rumble (0x48 0x01). */
    /* Wire format: [0xA2, report_id, timer, 8B HD rumble, subcmd, arg]. */
    uint8_t set_mode[13] = { 0xA2u, 0x01u, 0x00u, 0x00, 0x01, 0x40, 0x40, 0x00, 0x01, 0x40, 0x40, 0x03u, 0x30u };
    sim_emit_acl(&b.radio, 0x0040u, 0x0042u, set_mode, sizeof(set_mode));
    step_ms(&rt, &b, 1u);
    drain_tx_nocp(&rt, &b, 0x0040u);
    uint8_t en_rumble[13] = { 0xA2u, 0x01u, 0x01u, 0x00, 0x01, 0x40, 0x40, 0x00, 0x01, 0x40, 0x40, 0x48u, 0x01u };
    sim_emit_acl(&b.radio, 0x0040u, 0x0042u, en_rumble, sizeof(en_rumble));
    step_ms(&rt, &b, 1u);
    drain_tx_nocp(&rt, &b, 0x0040u);

    /* Press A and run >= 12 ms to verify 0xA1 0x30 input sent + HD rumble PWM output. */
    clear_tx_acls(&b.radio);
    b.gpio_active_low = SUF_BTN_ALL_MASK & ~SUF_BTN_A;
    uint8_t hd[11] = { 0xA2u, 0x10u, 0x02u, 0x60u, 0xC8u, 0x60u, 0x60u, 0x60u, 0xC8u, 0x60u, 0x60u };
    sim_emit_acl(&b.radio, 0x0040u, 0x0042u, hd, sizeof(hd));
    step_ms(&rt, &b, 12u);
    drain_tx_nocp(&rt, &b, 0x0040u);

    bool saw_input_30 = false;
    uint16_t cid = 0u;
    uint8_t sdu[128];
    size_t n;
    while ((n = pop_tx_sdu(&b.radio, 0x0040u, &cid, sdu, sizeof(sdu))) > 0u) {
        if (cid == 0x0052u && n >= 4u && sdu[0] == 0xA1u && sdu[1] == 0x30u) saw_input_30 = true;
    }
    assert(saw_input_30);
    assert(b.pwm_calls > 0u && (b.last_pwm_left > 0u || b.last_pwm_right > 0u));
    assert(rt.bt_profile.rumble_enabled && !rt.profile_rt.rumble_enabled);
    assert(rt.bt_haptics.active && !rt.haptics.active);
    suf_haptics_init(&rt.haptics); /* USB task lost its host */
    step_ms(&rt, &b, 10u);
    assert(b.last_pwm_left || b.last_pwm_right);
    printf("[PASS] Scenario B: BT Classic Switch Pro + HD rumble\n");
}

/* ---------------- Scenario C: BLE HOGP Xbox Series + bond + reconnect ---------------- */
static void test_scenario_c_ble_xbox_bond_reconnect(void) {
    sim_board_t b;
    sim_board_init(&b, true, true);
    save_profile_to_nor(&b, SUF_PROFILE_XINPUT, false);

    suf_runtime_t rt;
    assert(suf_runtime_init(&rt, &b.ops));
    wait_bt_ready(&rt, &b);
    assert(b.radio.captured_adv_len > 0u);

    static const uint8_t peer[6] = { 0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC };
    const uint16_t handle = 0x0041u;
    connect_le(&rt, &b, handle, peer);
    clear_tx_acls(&b.radio);

    /* SMP Just-Works bonding. */
    uint8_t preq[7] = { SUF_SMP_PAIRING_REQ, 0x03u, 0x00u, 0x01u, 0x10u, 0x00u, 0x01u };
    sim_emit_acl(&b.radio, handle, SUF_BLE_CID_SMP, preq, sizeof(preq));
    step_ms(&rt, &b, 1u);
    drain_tx_nocp(&rt, &b, handle);
    uint16_t cid = 0u;
    uint8_t pres[7], sdu[64];
    assert(pop_tx_sdu(&b.radio, handle, &cid, pres, sizeof(pres)) == 7u && pres[0] == SUF_SMP_PAIRING_RSP);

    static const uint8_t mrand_le[16] = {
        0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8,
        0xB1, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8
    };
    uint8_t tk[16] = { 0 }, r_be[16], preq_be[7], pres_be[7], ia_be[6], ra_be[6], c_be[16], c_le[16];
    suf_ble_reverse_bytes(r_be, mrand_le, 16u);
    suf_ble_reverse_bytes(preq_be, preq, 7u);
    suf_ble_reverse_bytes(pres_be, pres, 7u);
    suf_ble_reverse_bytes(ia_be, peer, 6u);
    suf_ble_reverse_bytes(ra_be, b.radio.bd_addr, 6u);
    suf_smp_c1(tk, r_be, preq_be, pres_be, 1u, ia_be, 0u, ra_be, c_be);
    suf_ble_reverse_bytes(c_le, c_be, 16u);

    uint8_t pcfm[17]; pcfm[0] = SUF_SMP_PAIRING_CONFIRM; memcpy(pcfm + 1u, c_le, 16u);
    sim_emit_acl(&b.radio, handle, SUF_BLE_CID_SMP, pcfm, sizeof(pcfm));
    step_ms(&rt, &b, 1u);
    drain_tx_nocp(&rt, &b, handle);
    assert(pop_tx_sdu(&b.radio, handle, &cid, sdu, sizeof(sdu)) == 17u && sdu[0] == SUF_SMP_PAIRING_CONFIRM);

    uint8_t prnd[17]; prnd[0] = SUF_SMP_PAIRING_RANDOM; memcpy(prnd + 1u, mrand_le, 16u);
    sim_emit_acl(&b.radio, handle, SUF_BLE_CID_SMP, prnd, sizeof(prnd));
    step_ms(&rt, &b, 1u);
    drain_tx_nocp(&rt, &b, handle);
    assert(pop_tx_sdu(&b.radio, handle, &cid, sdu, sizeof(sdu)) == 17u && sdu[0] == SUF_SMP_PAIRING_RANDOM);

    uint8_t ltk_req[13] = { 0x05u };
    suf_write_le16(ltk_req + 1u, handle);
    sim_emit_event(&b.radio, 0x3Eu, ltk_req, sizeof(ltk_req));
    step_ms(&rt, &b, 1u);
    assert(b.radio.last_ltk_op == SUF_HCI_OP_LE_LTK_RPLY);

    uint8_t enc[4] = { 0u, 0u, 0u, 0x01u };
    suf_write_le16(enc + 1u, handle);
    sim_emit_event(&b.radio, 0x08u, enc, sizeof(enc));
    step_ms(&rt, &b, 1u);
    drain_tx_nocp(&rt, &b, handle);
    clear_tx_acls(&b.radio);

    assert(rt.settings.bt_slots[0].valid == 1u && rt.settings.bt_slots[0].addr_type == 1u);
    uint8_t saved_ltk[16];
    memcpy(saved_ltk, rt.settings.bt_slots[0].link_key, 16u);

    /* Subscribe HID input & battery CCCDs -> connected, send input + battery notify on change. */
    write_cccd(&rt, &b, handle, SUF_BLE_HDL_HID_IN_CCCD, 1u);
    write_cccd(&rt, &b, handle, SUF_BLE_HDL_BAS_LEVEL_CCCD, 1u);
    assert(rt.bt_rt.state == SUF_BT_STATE_CONNECTED);
    clear_tx_acls(&b.radio);

    b.gpio_active_low = SUF_BTN_ALL_MASK & ~SUF_BTN_B;
    b.bq_soc = 58u;
    step_ms(&rt, &b, 260u);
    drain_tx_nocp(&rt, &b, handle);

    bool saw_in = false, saw_bat = false;
    size_t n;
    while ((n = pop_tx_sdu(&b.radio, handle, &cid, sdu, sizeof(sdu))) > 0u) {
        if (cid == SUF_BLE_CID_ATT && n >= 4u && sdu[0] == 0x1Bu) {
            uint16_t h = suf_read_le16(sdu + 1u);
            if (h == SUF_BLE_HDL_HID_IN_VAL) saw_in = true;
            if (h == SUF_BLE_HDL_BAS_LEVEL_VAL && sdu[3] == 58u) saw_bat = true;
        }
    }
    assert(saw_in && saw_bat);

    /* Disconnect and reconnect using bonded LTK with derived (EDIV, Rand). */
    emit_disconnect(&rt, &b, handle);
    assert(rt.bt_rt.state == SUF_BT_STATE_READY);
    b.radio.last_ltk_op = 0u;
    memset(b.radio.last_ltk_reply, 0, 16u);
    connect_le(&rt, &b, handle, peer);
    uint16_t bond_ediv = 0u;
    uint8_t bond_rand[8] = {0};
    suf_ble_hogp_derive_ediv_rand(saved_ltk, peer, &bond_ediv, bond_rand);
    uint8_t bond_ltk_req[13] = { 0x05u };
    suf_write_le16(bond_ltk_req + 1u, handle);
    memcpy(bond_ltk_req + 3u, bond_rand, 8u);
    suf_write_le16(bond_ltk_req + 11u, bond_ediv);
    sim_emit_event(&b.radio, 0x3Eu, bond_ltk_req, sizeof(bond_ltk_req));
    step_ms(&rt, &b, 1u);
    assert(b.radio.last_ltk_op == SUF_HCI_OP_LE_LTK_RPLY);
    assert(memcmp(b.radio.last_ltk_reply, saved_ltk, 16u) == 0);
    sim_emit_event(&b.radio, 0x08u, enc, sizeof(enc));
    step_ms(&rt, &b, 1u);
    write_cccd(&rt, &b, handle, SUF_BLE_HDL_HID_IN_CCCD, 1u);
    assert(rt.bt_rt.state == SUF_BT_STATE_CONNECTED);
    printf("[PASS] Scenario C: BLE HOGP Xbox Series + bond + reconnect\n");
}

/* ---------------- Scenario D: USB HID + audio playback + authorized 4-pole mic ---------------- */
static bool fail_audio_poll(void *ctx, suf_audio_runtime_t *audio, uint32_t now_ms) {
    (void)ctx;
    (void)audio;
    (void)now_ms;
    return false;
}

static void test_scenario_d_usb_hid_plus_audio(void) {
    sim_board_t b;
    sim_board_init(&b, false, true);
    b.radio.hcd_present = false;
    b.ops.audio_hw_verified = true;
    save_profile_to_nor(&b, SUF_PROFILE_UNIVERSAL_HID, false);

    suf_runtime_t rt;
    assert(suf_runtime_init(&rt, &b.ops));
    /* Enable UAC audio in RAM for verified-board sim (settings.c keeps persisted flag 0). */
    rt.settings.usb_audio_enable = 1u;
    rt.settings.assistant_short_action = SUF_SPECIAL_MIC_MUTE;
    assert(suf_audio_runtime_init(&rt.audio_rt, b.ops.i2c1, b.ops.sai_ops, true, true, true));

    /* Plug in 4-pole headset and wait past debounce (250 ms poll). */
    b.ts_reg_0b = SUF_TS3A227E_BIT_DET | SUF_TS3A227E_BIT_MIC;
    step_ms(&rt, &b, 510u);
    assert(b.usb_reenum_calls >= 1u);
    assert(rt.audio_rt.rt_state == SUF_AUDIO_STATE_HEADSET_4POLE_MUTED);

    uint8_t mic_pkt[128];
    assert(suf_audio_runtime_usb_in(&rt.audio_rt, 1u, mic_pkt, sizeof(mic_pkt)) == 0u);
    assert(suf_audio_runtime_set_alt(&rt.audio_rt, false, 1u));
    assert(suf_audio_runtime_set_alt(&rt.audio_rt, true, 1u));

    /* Short press + release Assistant button to grant mic consent via runtime. */
    b.gpio_active_low = SUF_BTN_ALL_MASK & ~SUF_BTN_ASSISTANT;
    step_ms(&rt, &b, 50u);
    b.gpio_active_low = SUF_BTN_ALL_MASK;
    step_ms(&rt, &b, 1u);
    assert(rt.audio_rt.rt_state == SUF_AUDIO_STATE_CAPTURE_AUTHORIZED);

    uint32_t hid_before = b.usb_input_calls;
    uint8_t spk_pkt[48u * 4u];
    memset(spk_pkt, 0x11, sizeof(spk_pkt));
    size_t mic_bytes = 0u;
    for (uint32_t sof = 1u; sof <= 135u; ++sof) {
        suf_audio_runtime_on_sof(&rt.audio_rt, sof);
        assert(suf_audio_runtime_usb_out(&rt.audio_rt, spk_pkt, sizeof(spk_pkt)) == sizeof(spk_pkt));
        suf_audio_runtime_pump_playback(&rt.audio_rt, 48u);
        suf_audio_runtime_on_dma_tx_done(&rt.audio_rt, (uint8_t)b.last_tx_buf, 48u);
        if (b.rx_slot_ptr[b.last_rx_buf] != NULL) {
            for (size_t k = 0u; k < 48u; ++k) b.rx_slot_ptr[b.last_rx_buf][k] = 0x0400;
            suf_audio_runtime_on_dma_rx_done(&rt.audio_rt, (uint8_t)b.last_rx_buf, 48u);
        }
        mic_bytes += suf_audio_runtime_usb_in(&rt.audio_rt, sof, mic_pkt, sizeof(mic_pkt));
        step_ms(&rt, &b, 1u);
    }
    assert(b.usb_input_calls - hid_before == 135u); /* Zero dropped HID reports. */
    assert(b.dma_tx_submits == 135u && mic_bytes > 0u);
    assert(b.dma_rx_submits == 2u + 135u); /* Both slots primed, every completion rearmed. */
    assert(rt.audio_rt.dma.completed_rx_frames == 135u * 48u);

    uint8_t req[2] = { SUF_VENDOR_BT_AUDIO_DIAG, 0x00u }, resp[64];
    assert(suf_vendor_handle_packet(&rt.vendor, req, 2u, resp, sizeof(resp)) == 64u);
    assert(resp[28] == SUF_AUDIO_STATE_CAPTURE_AUTHORIZED);
    assert(suf_read_le32(resp + 44u) != 0u);
    b.ops.poll_audio = fail_audio_poll;
    unsigned before_fault = b.usb_input_calls;
    step_ms(&rt, &b, 3u);
    assert(rt.audio_rt.rt_state == SUF_AUDIO_STATE_FAULT);
    assert(!rt.audio_rt.user_capture_consent && rt.audio_rt.fault_count == 1u);
    assert(!rt.audio_rt.dma.tx_running && !rt.audio_rt.dma.rx_running);
    assert(b.usb_input_calls == before_fault + 3u);
    printf("[PASS] Scenario D: USB HID + audio playback + authorized 4-pole mic\n");
}

/* ---------------- Scenario E: USB active during non-blocking BT HCD boot ---------------- */
static void test_scenario_e_nonblocking_bt_boot(void) {
    sim_board_t b;
    sim_board_init(&b, false, false);
    b.radio.rx_delay_ticks = 3u;
    suf_runtime_t rt;
    assert(suf_runtime_init(&rt, &b.ops));
    assert(rt.bt_rt.state == SUF_BT_STATE_BOOTING);

    uint32_t during_boot = 0u;
    for (int i = 0; i < 40; ++i) {
        if (rt.bt_rt.state == SUF_BT_STATE_BOOTING || rt.bt_rt.state == SUF_BT_STATE_CONFIGURING) {
            during_boot++;
        }
        step_ms(&rt, &b, 1u);
    }
    assert(during_boot > 0u && b.usb_input_calls == 40u);
    wait_bt_ready(&rt, &b);
    printf("[PASS] Scenario E: Non-blocking BT HCD boot with USB active\n");
}

/* ---------------- Scenario F: BT hardware fault -> FAULT, USB stays up ---------------- */
static void test_scenario_f_bt_fault_isolation(void) {
    sim_board_t b;
    sim_board_init(&b, false, false);
    suf_runtime_t rt;
    assert(suf_runtime_init(&rt, &b.ops));
    wait_bt_ready(&rt, &b);
    uint32_t resets = b.radio.reset_radio_calls;

    b.radio.inject_uart_rx_err = true;
    uint32_t hid_before = b.usb_input_calls;
    step_ms(&rt, &b, 100u);

    assert(rt.bt_rt.state == SUF_BT_STATE_FAULT);
    assert((rt.fault_mask & SUF_FAULT_BT) != 0u);
    assert(b.radio.reset_radio_calls == resets); /* Zero reset loop. */
    assert(b.usb_input_calls - hid_before == 100u);
    printf("[PASS] Scenario F: BT fault isolated, USB operational\n");
}

/* ---------------- Scenario G: Audio I2C fault -> FAULT, USB/BT stay up ---------------- */
static void test_scenario_g_audio_fault_isolation(void) {
    sim_board_t b;
    sim_board_init(&b, false, false);
    b.ops.audio_hw_verified = true;
    b.fail_wm_probe = true;
    suf_runtime_t rt;
    assert(suf_runtime_init(&rt, &b.ops));
    wait_bt_ready(&rt, &b);

    assert(rt.audio_rt.rt_state == SUF_AUDIO_STATE_FAULT);
    assert((rt.fault_mask & SUF_FAULT_AUDIO) != 0u);
    assert(rt.audio_rt.mgr.state.mic_muted);

    static const uint8_t peer[6] = { 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0x02 };
    connect_classic_hid(&rt, &b, 0x0040u, peer);
    uint32_t hid_before = b.usb_input_calls;
    uint32_t acl_before = b.radio.tx_acl_total;
    step_ms(&rt, &b, 20u);
    assert(b.usb_input_calls - hid_before == 20u);
    assert(b.radio.tx_acl_total > acl_before);
    printf("[PASS] Scenario G: Audio I2C fault isolated, USB/BT operational\n");
}

/* ---------------- Scenario H: NO_HCD + Vendor 0xF0/0xF8 redaction ---------------- */
static void test_scenario_h_no_hcd_and_vendor_redaction(void) {
    sim_board_t b;
    sim_board_init(&b, false, false);
    b.radio.hcd_present = false;
    suf_runtime_t rt;
    assert(suf_runtime_init(&rt, &b.ops));
    assert(rt.bt_rt.state == SUF_BT_STATE_NO_HCD);
    assert(b.radio.reset_radio_calls == 0u && b.radio.power_off_calls == 0u);

    static const uint8_t secret[16] = {
        0xA5, 0x5A, 0xDE, 0xAD, 0xBE, 0xEF, 0x13, 0x37,
        0x99, 0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22
    };
    for (uint8_t i = 0u; i < SUF_BT_SLOT_COUNT; ++i) {
        rt.settings.bt_slots[i].valid = 1u;
        rt.settings.bt_slots[i].addr_type = (i & 1u);
        rt.settings.bt_slots[i].profile = (uint8_t)(SUF_PROFILE_XINPUT + i);
        rt.settings.bt_slots[i].bd_addr[4] = (uint8_t)(0xE0u + i);
        rt.settings.bt_slots[i].bd_addr[5] = (uint8_t)(0xF0u + i);
        memcpy(rt.settings.bt_slots[i].link_key, secret, 16u);
    }
    suf_runtime_sync_vendor(&rt);

    uint8_t req[4] = { SUF_VENDOR_BT_AUDIO_DIAG, 0x00u, 0u, 0u }, resp[64];
    assert(suf_vendor_handle_packet(&rt.vendor, req, 2u, resp, sizeof(resp)) == 64u);
    assert(resp[1] == 0u && resp[2] == SUF_BT_STATE_NO_HCD && resp[5] == 0x0Fu);
    for (size_t i = 0u; i < SUF_BT_SLOT_COUNT; ++i) {
        const uint8_t *s = resp + 8u + i * 5u;
        assert(s[0] == 1u && s[1] == (i & 1u) && s[2] == (SUF_PROFILE_XINPUT + i));
        assert(s[3] == (uint8_t)(0xE0u + i) && s[4] == (uint8_t)(0xF0u + i));
    }
    /* Ensure no 4-byte contiguous slice of link_key leaks into 0xF8. */
    for (size_t off = 0u; off <= sizeof(resp) - 4u; ++off) {
        for (size_t k = 0u; k <= sizeof(secret) - 4u; ++k) {
            assert(memcmp(resp + off, secret + k, 4u) != 0);
        }
    }

    /* Exercise 0xF8 SET ops: switch slot, clear slot, clear all, disconnect/reconnect. */
    req[1] = 0x01u; req[2] = 2u;
    assert(suf_vendor_handle_packet(&rt.vendor, req, 3u, resp, sizeof(resp)) == 64u && resp[1] == 0u);
    step_ms(&rt, &b, 1u);
    assert(rt.settings.active_bt_slot == 2u);

    req[1] = 0x02u; req[2] = 1u;
    assert(suf_vendor_handle_packet(&rt.vendor, req, 3u, resp, sizeof(resp)) == 64u && resp[1] == 0u);
    step_ms(&rt, &b, 1u);
    assert(rt.settings.bt_slots[1].valid == 0u);

    req[1] = 0x03u;
    assert(suf_vendor_handle_packet(&rt.vendor, req, 2u, resp, sizeof(resp)) == 64u && resp[1] == 0u);
    step_ms(&rt, &b, 1u);
    assert(rt.vendor.bt_slot_valid_mask == 0u);

    req[1] = 0x04u; req[2] = 0u;
    assert(suf_vendor_handle_packet(&rt.vendor, req, 3u, resp, sizeof(resp)) == 64u && resp[1] == 0u);
    step_ms(&rt, &b, 1u);
    req[1] = 0x04u; req[2] = 1u;
    assert(suf_vendor_handle_packet(&rt.vendor, req, 3u, resp, sizeof(resp)) == 64u && resp[1] == 0u);
    step_ms(&rt, &b, 1u);
    printf("[PASS] Scenario H: NO_HCD + Vendor 0xF0/0xF8 redacted diagnostics\n");
}

/* ---------------- Scenario I: 25x Classic + BLE + USB reconnect cycles ---------------- */
static void test_scenario_i_reconnect_cycles(void) {
    static const uint8_t peer[6] = { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06 };
    /* Classic 25 cycles */
    sim_board_t bc;
    sim_board_init(&bc, false, false);
    suf_runtime_t rtc;
    assert(suf_runtime_init(&rtc, &bc.ops));
    wait_bt_ready(&rtc, &bc);
    for (int i = 0; i < 25; ++i) {
        connect_classic_hid(&rtc, &bc, 0x0040u, peer);
        step_ms(&rtc, &bc, 10u);
        drain_tx_nocp(&rtc, &bc, 0x0040u);
        emit_disconnect(&rtc, &bc, 0x0040u);
        assert(rtc.bt_rt.acl_tx.count == 0u && rtc.bt_rt.acl_tx.outstanding == 0u);
        assert(!rtc.bt_haptics.active && rtc.bt_rt.state == SUF_BT_STATE_READY);
    }
    assert(rtc.bt_rt.fault_count == 0u && rtc.fault_mask == 0u);

    /* BLE 25 cycles + USB re-enum 25 cycles */
    sim_board_t bb;
    sim_board_init(&bb, true, false);
    suf_runtime_t rtb;
    assert(suf_runtime_init(&rtb, &bb.ops));
    wait_bt_ready(&rtb, &bb);
    for (int i = 0; i < 25; ++i) {
        connect_le(&rtb, &bb, 0x0041u, peer);
        uint8_t enc[4] = { 0u, 0u, 0u, 0x01u };
        suf_write_le16(enc + 1u, 0x0041u);
        sim_emit_event(&bb.radio, 0x08u, enc, sizeof(enc));
        step_ms(&rtb, &bb, 1u);
        write_cccd(&rtb, &bb, 0x0041u, SUF_BLE_HDL_HID_IN_CCCD, 1u);
        assert(rtb.bt_rt.state == SUF_BT_STATE_CONNECTED);
        step_ms(&rtb, &bb, 10u);
        drain_tx_nocp(&rtb, &bb, 0x0041u);
        emit_disconnect(&rtb, &bb, 0x0041u);
        assert(rtb.bt_rt.acl_tx.count == 0u && rtb.bt_rt.acl_tx.outstanding == 0u);
        rtb.vendor.factory_reset_requested = true;
        step_ms(&rtb, &bb, 1u);
    }
    assert(rtb.bt_rt.fault_count == 0u && bb.usb_reenum_calls == 25u);
    printf("[PASS] Scenario I: 25x Classic + BLE + USB reconnect cycles\n");
}

/* ---------------- Scenario J: Corrupted NOR journal + invalid Vendor packets ---------------- */
static void test_scenario_j_corrupt_nor_and_invalid_vendor(void) {
    sim_board_t b;
    sim_board_init(&b, false, true);
    b.radio.hcd_present = false;

    /* Save DS4 (slot 0), then Stadia (slot 1), corrupt slot 1 -> fallback to DS4. */
    save_profile_to_nor(&b, SUF_PROFILE_DS4, false);
    suf_nor_store_t st;
    assert(suf_nor_store_open(&st, &b.nor_ops, &k_sim_nor_policy));
    suf_settings_t cfg2;
    suf_settings_defaults(&cfg2);
    cfg2.active_profile = SUF_PROFILE_STADIA;
    suf_settings_refresh_crc(&cfg2);
    assert(suf_store_save(&st.store, &cfg2));
    b.nor.mem[SIM_NOR_SLOT1 + 20u] ^= 0x55u;

    suf_runtime_t rt;
    assert(suf_runtime_init(&rt, &b.ops));
    assert(rt.nor_active && rt.settings.active_profile == SUF_PROFILE_DS4);
    assert((rt.fault_mask & SUF_FAULT_NOR) == 0u);

    /* Corrupt both slots -> fallback to defaults + SUF_FAULT_NOR. */
    b.nor.mem[SIM_NOR_SLOT0 + 20u] ^= 0xAAu;
    assert(suf_runtime_init(&rt, &b.ops));
    assert(rt.nor_active && rt.settings.active_profile == SUF_PROFILE_XINPUT);
    assert((rt.fault_mask & SUF_FAULT_NOR) != 0u);

    /* Verify invalid Vendor packets return error and preserve settings CRC. */
    uint32_t good_crc = rt.settings.crc32;
    uint8_t resp[64];
    const uint8_t bad_f1[5] = { SUF_VENDOR_PROFILE_RATE, 1u, 99u, 0xE8u, 0x03u };
    const uint8_t bad_f4[12] = { SUF_VENDOR_HW_OPTIONS, 1u, 50u, 0u, 0u, 50u, 5u, 0u, 0u, 0u, 1u, 0u };
    const uint8_t bad_f6[4] = { SUF_VENDOR_PERSIST, 2u, 0x00u, 0x00u };
    const uint8_t bad_f7[2] = { SUF_VENDOR_REBOOT, SUF_REBOOT_SLOT_B_WIFI };
    const uint8_t bad_f8_slot[3] = { SUF_VENDOR_BT_AUDIO_DIAG, 1u, 4u };
    const uint8_t bad_f8_op[2] = { SUF_VENDOR_BT_AUDIO_DIAG, 5u };
    assert(suf_vendor_handle_packet(&rt.vendor, bad_f1, sizeof(bad_f1), resp, 64u) == 64u && resp[1] != 0u);
    assert(suf_vendor_handle_packet(&rt.vendor, bad_f4, sizeof(bad_f4), resp, 64u) == 64u && resp[1] != 0u);
    assert(suf_vendor_handle_packet(&rt.vendor, bad_f6, sizeof(bad_f6), resp, 64u) == 64u && resp[1] != 0u);
    assert(suf_vendor_handle_packet(&rt.vendor, bad_f7, sizeof(bad_f7), resp, 64u) == 64u && resp[1] != 0u);
    assert(suf_vendor_handle_packet(&rt.vendor, bad_f8_slot, sizeof(bad_f8_slot), resp, 64u) == 64u && resp[1] != 0u);
    assert(suf_vendor_handle_packet(&rt.vendor, bad_f8_op, sizeof(bad_f8_op), resp, 64u) == 64u && resp[1] != 0u);
    assert(rt.settings.crc32 == good_crc && suf_settings_validate(&rt.settings));

    /* Double-corrupt journal refuses unsafe overwrite (journal.c inspect() == -2). */
    const uint8_t save_f6[2] = { SUF_VENDOR_PERSIST, 1u };
    assert(suf_vendor_handle_packet(&rt.vendor, save_f6, sizeof(save_f6), resp, 64u) == 64u && resp[1] == 0u);
    step_ms(&rt, &b, 1u);
    assert((rt.fault_mask & SUF_FAULT_NOR) != 0u);

    /* Fresh blank NOR accepts 0xF6 save and clears SUF_FAULT_NOR. */
    sim_nor_init(&b.nor);
    rt.settings.active_profile = SUF_PROFILE_UNIVERSAL_HID;
    suf_settings_refresh_crc(&rt.settings);
    assert(suf_vendor_handle_packet(&rt.vendor, save_f6, sizeof(save_f6), resp, 64u) == 64u && resp[1] == 0u);
    step_ms(&rt, &b, 1u);
    assert((rt.fault_mask & SUF_FAULT_NOR) == 0u);
    printf("[PASS] Scenario J: Corrupt NOR fallback + invalid Vendor rejection\n");
}

/* ---------------- 10,000-tick multi-subsystem soak test ---------------- */
static void test_soak_10000_ticks(void) {
    sim_board_t b;
    sim_board_init(&b, false, true);
    b.ops.audio_hw_verified = true;
    save_profile_to_nor(&b, SUF_PROFILE_SWITCH_PRO, false);

    suf_runtime_t rt;
    assert(suf_runtime_init(&rt, &b.ops));
    rt.settings.usb_audio_enable = 1u;
    assert(suf_audio_runtime_init(&rt.audio_rt, b.ops.i2c1, b.ops.sai_ops, true, true, true));
    wait_bt_ready(&rt, &b);
    static const uint8_t peer[6] = { 0xDE, 0xAD, 0xBE, 0xEF, 0x00, 0x01 };
    connect_classic_hid(&rt, &b, 0x0040u, peer);
    b.radio.record_acls = false;

    b.ts_reg_0b = SUF_TS3A227E_BIT_DET | SUF_TS3A227E_BIT_MIC;
    step_ms(&rt, &b, 510u);
    assert(suf_audio_runtime_set_alt(&rt.audio_rt, false, 1u));
    assert(suf_audio_runtime_set_alt(&rt.audio_rt, true, 1u));
    assert(suf_audio_runtime_set_mic_muted(&rt.audio_rt, false));

    uint32_t hid_start = b.usb_input_calls;
    uint32_t acl_start = b.radio.tx_acl_total;
    uint8_t spk_pkt[48u * 4u];
    memset(spk_pkt, 0x05, sizeof(spk_pkt));
    uint8_t mic_pkt[128];

    for (uint32_t t = 1u; t <= 10000u; ++t) {
        b.gpio_active_low = SUF_BTN_ALL_MASK ^ ((t & 0x10u) ? SUF_BTN_A : SUF_BTN_B);
        b.stick_adc[0] = (uint16_t)(1600u + (t % 900u));
        if ((t % 500u) == 0u) b.bq_soc = (uint16_t)(30u + ((t / 500u) % 70u));

        suf_audio_runtime_on_sof(&rt.audio_rt, t);
        (void)suf_audio_runtime_usb_out(&rt.audio_rt, spk_pkt, sizeof(spk_pkt));
        suf_audio_runtime_pump_playback(&rt.audio_rt, 48u);
        suf_audio_runtime_on_dma_tx_done(&rt.audio_rt, (uint8_t)b.last_tx_buf, 48u);
        if (b.rx_slot_ptr[b.last_rx_buf] != NULL) {
            for (size_t k = 0u; k < 48u; ++k) b.rx_slot_ptr[b.last_rx_buf][k] = (int16_t)(k * 16u);
            suf_audio_runtime_on_dma_rx_done(&rt.audio_rt, (uint8_t)b.last_rx_buf, 48u);
        }
        (void)suf_audio_runtime_usb_in(&rt.audio_rt, t, mic_pkt, sizeof(mic_pkt));

        if (rt.bt_rt.acl_tx.outstanding > 0u) {
            sim_emit_nocp(&b.radio, 0x0040u, rt.bt_rt.acl_tx.outstanding);
        }
        step_ms(&rt, &b, 1u);
    }

    assert(b.usb_input_calls - hid_start == 10000u);
    assert(b.radio.tx_acl_total > acl_start + 500u);
    assert(b.lp_regs[SUF_LP5562_REG_B_PWM] == 0u);
    assert(rt.fault_mask == 0u);
    assert(rt.bt_rt.fault_count == 0u && rt.audio_rt.fault_count == 0u);
    printf("[PASS] Soak: 10,000 cooperative ticks clean (HID=%u, ACL=%u)\n",
           b.usb_input_calls - hid_start, b.radio.tx_acl_total - acl_start);
}

static bool reject_motor(void *ctx, uint16_t l, uint16_t r) {
    sb_set_haptics_pwm(ctx,l,r);
    return false;
}

static void test_sleep_and_timing(void) {
    sim_board_t b;
    sim_board_init(&b,false,false);
    b.ops.bt_enabled = false;
    b.ops.haptics_hw_verified = true;
    b.bq_chg_status = 0u;
    suf_runtime_t rt;
    assert(suf_runtime_init(&rt,&b.ops));
    rt.settings.auto_sleep_min = 1;
    step_ms(&rt,&b,1);
    uint32_t seq=rt.vendor.raw_sequence, calls=b.usb_task_calls;
    for (int i=0; i<100; i++) suf_runtime_tick(&rt);
    assert(rt.vendor.raw_sequence == seq && b.usb_task_calls == calls+100);
    b.now_ms += 60000;
    b.stick_adc[0]=3400;
    step_ms(&rt,&b,1);
    assert(!b.sleep_calls);
    b.stick_adc[0]=rt.settings.stick_center[0];
    step_ms(&rt,&b,100);
    b.now_ms += 61000;
    suf_haptics_set_test_override(&rt.haptics,65535,65535,300,b.now_ms);
    step_ms(&rt,&b,1);
    assert(b.sleep_calls==1 && !b.last_pwm_left && !b.last_pwm_right && !rt.haptics.test_override);
    b.ops.set_haptics_pwm=reject_motor;
    step_ms(&rt,&b,10);
    assert(rt.fault_mask & SUF_FAULT_MOTOR);
    b.ops.set_haptics_pwm=sb_set_haptics_pwm;
    suf_haptics_set_test_override(&rt.haptics,65535,65535,300,b.now_ms);
    step_ms(&rt,&b,10);
    assert(!b.last_pwm_left && !b.last_pwm_right);
    puts("[PASS] Clock cadence, analog activity, sleep shutdown and motor fault isolation");
}

int main(void) {
    test_sleep_and_timing();
    test_scenario_a_usb_controls_battery_led();
    test_scenario_b_classic_switch_pro();
    test_scenario_c_ble_xbox_bond_reconnect();
    test_scenario_d_usb_hid_plus_audio();
    test_scenario_e_nonblocking_bt_boot();
    test_scenario_f_bt_fault_isolation();
    test_scenario_g_audio_fault_isolation();
    test_scenario_h_no_hcd_and_vendor_redaction();
    test_scenario_i_reconnect_cycles();
    test_scenario_j_corrupt_nor_and_invalid_vendor();
    test_soak_10000_ticks();
    printf("ALL runtime integration scenarios A-J + 10k soak PASSED\n");
    return 0;
}
