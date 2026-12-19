/* SPDX-License-Identifier: MIT */
#pragma once

#include "../core/suf_types.h"

#define SUF_UART_READY_RX  (1u << 0)
#define SUF_UART_READY_TX  (1u << 1)
#define SUF_UART_TX_DRAINED (1u << 2)
#define SUF_UART_LINE_ERROR (1u << 3)

typedef enum {
    SUF_UART_OK = 0,
    SUF_UART_INVALID = -1,
    SUF_UART_IO = -2,
    SUF_UART_TIMEOUT = -3
} suf_uart_result_t;

typedef struct {
    void *ctx;
    uint32_t (*status)(void *);
    bool (*read)(void *, uint8_t *);
    void (*write)(void *, uint8_t);
    uint32_t (*now_ms)(void *);
    uint32_t poll_limit;
    bool fault;
} suf_uart_h4_io_t;

/* Both operations require a single foreground owner. A line fault or an
 * incomplete transmit latches fault until the owner resets the UART. */
suf_uart_result_t suf_uart_h4_receive(suf_uart_h4_io_t *, uint8_t *, size_t capacity,
                                      size_t *received);
suf_uart_result_t suf_uart_h4_transmit(suf_uart_h4_io_t *, const uint8_t *, size_t,
                                       uint32_t timeout_ms);
