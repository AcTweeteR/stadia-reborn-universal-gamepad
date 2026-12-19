/* SPDX-License-Identifier: MIT */
#include "hci_boot.h"

#define HCI_OP_RESET 0x0c03u
#define HCI_EVT_COMPLETE 0x0eu
#define HCI_EVT_STATUS 0x0fu
#define HCI_EVT_HARDWARE_ERROR 0x10u
#define HCI_TIMEOUT_MS 1000u
#define H4_GAP_TIMEOUT_MS 200u
#define MINIDRIVER_SETTLE_MS 50u
#define PATCH_SETTLE_MS 250u

static void fail(suf_hci_boot_t *boot, suf_hci_error_t error) {
    if (boot->state == SUF_HCI_BOOT_FAILED) return;
    boot->state = SUF_HCI_BOOT_FAILED;
    boot->error = error;
    boot->awaiting = false;
}

bool suf_hci_boot_begin(suf_hci_boot_t *boot, suf_bt_uart_tx_fn tx, void *tx_ctx,
                        const uint8_t *blob, size_t size, uint32_t now_ms) {
    if (!boot) return false;
    suf_memset(boot, 0, sizeof(*boot));
    if (!blob || !size) {
        fail(boot, SUF_HCI_ERROR_HCD);
        return false;
    }
    suf_hcd_iter_init(&boot->image, blob, size);
    suf_hcd_iter_t check = boot->image;
    suf_hcd_cmd_t cmd;
    int result;
    do {
        result = suf_hcd_iter_next(&check, &cmd);
    } while (result == 1);
    if (result != 0) {
        fail(boot, SUF_HCI_ERROR_HCD);
        return false;
    }
    if (!tx) {
        fail(boot, SUF_HCI_ERROR_TX);
        return false;
    }
    boot->state = SUF_HCI_BOOT_RESET_ROM;
    boot->tx = tx;
    boot->tx_ctx = tx_ctx;
    boot->credits = 1u;
    boot->since_ms = now_ms;
    return true;
}

static void send(suf_hci_boot_t *boot, uint16_t opcode,
                 const uint8_t *params, uint8_t len, uint32_t now_ms) {
    if (suf_bt_send_hci_cmd(boot->tx, boot->tx_ctx, opcode, params, len) != 0) {
        fail(boot, SUF_HCI_ERROR_TX);
        return;
    }
    --boot->credits;
    boot->awaiting = true;
    boot->pending_opcode = opcode;
    boot->since_ms = now_ms;
}

static bool check_timeout(suf_hci_boot_t *boot, uint32_t now_ms) {
    if (boot->rx.type && now_ms - boot->last_rx_ms >= H4_GAP_TIMEOUT_MS)
        fail(boot, SUF_HCI_ERROR_FRAME);
    if ((boot->awaiting || !boot->credits) && now_ms - boot->since_ms >= HCI_TIMEOUT_MS)
        fail(boot, SUF_HCI_ERROR_TIMEOUT);
    return boot->state != SUF_HCI_BOOT_FAILED;
}

void suf_hci_boot_tick(suf_hci_boot_t *boot, uint32_t now_ms) {
    if (!boot || boot->state == SUF_HCI_BOOT_IDLE ||
        boot->state >= SUF_HCI_BOOT_READY || !check_timeout(boot, now_ms) ||
        boot->awaiting || !boot->credits) return;

    suf_hcd_cmd_t cmd;
    switch (boot->state) {
    case SUF_HCI_BOOT_SETTLE:
        if (now_ms - boot->since_ms < PATCH_SETTLE_MS) return;
        boot->state = SUF_HCI_BOOT_RESET_PATCHED;
        /* Fall through. */
    case SUF_HCI_BOOT_RESET_ROM:
    case SUF_HCI_BOOT_RESET_PATCHED:
        send(boot, HCI_OP_RESET, NULL, 0u, now_ms);
        break;
    case SUF_HCI_BOOT_MINIDRIVER:
        send(boot, SUF_HCI_OP_DOWNLOAD_MINIDRIVER, NULL, 0u, now_ms);
        break;
    case SUF_HCI_BOOT_DOWNLOAD:
        if (boot->image.offset == 0u && now_ms - boot->since_ms < MINIDRIVER_SETTLE_MS)
            return;
        if (suf_hcd_iter_next(&boot->image, &cmd) != 1) {
            fail(boot, SUF_HCI_ERROR_HCD);
            return;
        }
        send(boot, cmd.opcode, cmd.params, cmd.param_len, now_ms);
        break;
    default:
        break;
    }
}

static void complete(suf_hci_boot_t *boot) {
    boot->awaiting = false;
    boot->since_ms = boot->now_ms;
    switch (boot->state) {
    case SUF_HCI_BOOT_RESET_ROM: boot->state = SUF_HCI_BOOT_MINIDRIVER; break;
    case SUF_HCI_BOOT_MINIDRIVER: boot->state = SUF_HCI_BOOT_DOWNLOAD; break;
    case SUF_HCI_BOOT_DOWNLOAD:
        if (boot->pending_opcode == SUF_HCI_OP_LAUNCH_RAM)
            boot->state = SUF_HCI_BOOT_SETTLE;
        break;
    case SUF_HCI_BOOT_RESET_PATCHED: boot->state = SUF_HCI_BOOT_READY; break;
    default: break;
    }
}

static void receive_packet(void *arg, uint8_t type, const uint8_t *event, size_t len) {
    suf_hci_boot_t *boot = arg;
    if (type != SUF_H4_EVENT || boot->state == SUF_HCI_BOOT_FAILED) return;
    if (event[0] == HCI_EVT_HARDWARE_ERROR) {
        if (len == 3u) boot->status = event[2];
        fail(boot, len == 3u ? SUF_HCI_ERROR_CONTROLLER : SUF_HCI_ERROR_RESPONSE);
        return;
    }
    if (boot->state == SUF_HCI_BOOT_READY ||
        (event[0] != HCI_EVT_COMPLETE && event[0] != HCI_EVT_STATUS)) return;

    bool is_complete = event[0] == HCI_EVT_COMPLETE;
    if ((is_complete && len < 5u) || (!is_complete && len != 6u)) {
        fail(boot, SUF_HCI_ERROR_RESPONSE);
        return;
    }
    uint8_t credits = event[is_complete ? 2u : 3u];
    uint16_t opcode = suf_read_le16(event + (is_complete ? 3u : 4u));
    if (!opcode) {
        if (!is_complete && event[2] != 0) {
            fail(boot, SUF_HCI_ERROR_RESPONSE);
            return;
        }
        boot->credits = credits;
        return;
    }
    if (!boot->awaiting || opcode != boot->pending_opcode) {
        fail(boot, SUF_HCI_ERROR_RESPONSE);
        return;
    }
    /* Core HCI_Reset returns one octet of Status. Vendor commands can
     * have extra return parameters, but must at least return Status. */
    if (is_complete && (len < 6u || (opcode == HCI_OP_RESET && len != 6u))) {
        fail(boot, SUF_HCI_ERROR_RESPONSE);
        return;
    }
    boot->credits = credits;
    boot->status = event[is_complete ? 5u : 2u];
    if (boot->status != 0) {
        fail(boot, SUF_HCI_ERROR_CONTROLLER);
        return;
    }
    /* These commands use Command Complete. Status alone cannot advance. */
    if (is_complete) complete(boot);
}

/* After this call returns READY, the runtime then owns boot->rx, including
 * any partial H4 frame at the end of the batch. Do not reset the parser or
 * keep using this bootstrap entry point. Complete non-error packets in the
 * last bootstrap batch are ignored; start runtime HCI traffic only after
 * taking ownership. A complete Hardware Error still invalidates READY. */
void suf_hci_boot_receive(suf_hci_boot_t *boot, const uint8_t *data,
                          size_t size, uint32_t now_ms) {
    if (!boot || boot->state == SUF_HCI_BOOT_IDLE ||
        boot->state >= SUF_HCI_BOOT_READY || !check_timeout(boot, now_ms)) return;
    boot->now_ms = now_ms;
    if (size) boot->last_rx_ms = now_ms;
    if (!suf_h4_feed(&boot->rx, data, size, receive_packet, boot))
        fail(boot, SUF_HCI_ERROR_FRAME);
}

void suf_hci_boot_uart_fault(suf_hci_boot_t *boot) {
    if (boot && boot->state != SUF_HCI_BOOT_IDLE) fail(boot, SUF_HCI_ERROR_UART);
}
