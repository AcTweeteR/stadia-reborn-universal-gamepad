/* SPDX-License-Identifier: MIT */
#pragma once

#include "bt_protocol.h"
#include "hci_h4.h"

typedef enum {
    SUF_HCI_BOOT_IDLE,
    SUF_HCI_BOOT_RESET_ROM,
    SUF_HCI_BOOT_MINIDRIVER,
    SUF_HCI_BOOT_DOWNLOAD,
    SUF_HCI_BOOT_SETTLE,
    SUF_HCI_BOOT_RESET_PATCHED,
    SUF_HCI_BOOT_READY,
    SUF_HCI_BOOT_FAILED
} suf_hci_boot_state_t;

typedef enum {
    SUF_HCI_ERROR_NONE,
    SUF_HCI_ERROR_HCD,
    SUF_HCI_ERROR_TX,
    SUF_HCI_ERROR_FRAME,
    SUF_HCI_ERROR_RESPONSE,
    SUF_HCI_ERROR_CONTROLLER,
    SUF_HCI_ERROR_TIMEOUT,
    SUF_HCI_ERROR_UART
} suf_hci_error_t;

typedef struct {
    suf_h4_t rx;
    suf_hcd_iter_t image;
    suf_bt_uart_tx_fn tx;
    void *tx_ctx;
    suf_hci_boot_state_t state;
    suf_hci_error_t error;
    uint32_t since_ms;
    uint32_t last_rx_ms;
    uint32_t now_ms;
    uint16_t pending_opcode;
    uint8_t credits;
    uint8_t status;
    bool awaiting;
} suf_hci_boot_t;

/* The caller supplies immutable locally authorized HCD bytes and puts the
 * controller in ROM HCI mode before begin. TX must queue/copy the complete
 * frame and return zero, or return nonzero on failure. Single foreground
 * owner, no callbacks into this object from TX/interrupt context. */
bool suf_hci_boot_begin(suf_hci_boot_t *, suf_bt_uart_tx_fn, void *,
                        const uint8_t *, size_t, uint32_t now_ms);
void suf_hci_boot_tick(suf_hci_boot_t *, uint32_t now_ms);
void suf_hci_boot_receive(suf_hci_boot_t *, const uint8_t *, size_t, uint32_t now_ms);
void suf_hci_boot_uart_fault(suf_hci_boot_t *);
