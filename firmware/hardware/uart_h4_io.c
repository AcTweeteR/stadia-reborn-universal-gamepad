/* SPDX-License-Identifier: MIT */
#include "uart_h4_io.h"

suf_uart_result_t suf_uart_h4_receive(suf_uart_h4_io_t *io, uint8_t *buffer,
                                      size_t capacity, size_t *received) {
    if (!received) return SUF_UART_INVALID;
    *received = 0;
    if (!io || !io->status || !io->read || !buffer || !capacity) return SUF_UART_INVALID;
    if (io->fault) return SUF_UART_IO;

    size_t read = 0;
    while (read < capacity) {
        uint32_t status = io->status(io->ctx);
        if ((status & SUF_UART_LINE_ERROR) ||
            ((status & SUF_UART_READY_RX) && !io->read(io->ctx, buffer + read))) {
            io->fault = true;
            return SUF_UART_IO;
        }
        if (!(status & SUF_UART_READY_RX)) break;
        ++read;
    }

    /* Errors that arrived between data loads also invalidate this batch. */
    if (io->status(io->ctx) & SUF_UART_LINE_ERROR) {
        io->fault = true;
        return SUF_UART_IO;
    }
    *received = read;
    return SUF_UART_OK;
}

static suf_uart_result_t wait_status(suf_uart_h4_io_t *io, uint32_t flag,
                                     uint32_t start, uint32_t timeout_ms) {
    for (uint32_t poll = 0; poll < io->poll_limit; ++poll) {
        uint32_t status = io->status(io->ctx);
        if (status & SUF_UART_LINE_ERROR) return SUF_UART_IO;
        if (io->now_ms(io->ctx) - start >= timeout_ms) break;
        if (status & flag) return SUF_UART_OK;
    }
    return SUF_UART_TIMEOUT;
}

suf_uart_result_t suf_uart_h4_transmit(suf_uart_h4_io_t *io, const uint8_t *bytes,
                                       size_t len, uint32_t timeout_ms) {
    if (!io || !io->status || !io->write || !io->now_ms ||
        !bytes || !len || !timeout_ms || !io->poll_limit) return SUF_UART_INVALID;
    if (io->fault) return SUF_UART_IO;

    const uint32_t start = io->now_ms(io->ctx);
    for (size_t i = 0; i < len; ++i) {
        suf_uart_result_t result = wait_status(io, SUF_UART_READY_TX, start, timeout_ms);
        if (result != SUF_UART_OK) {
            io->fault = true;
            return result;
        }
        io->write(io->ctx, bytes[i]);
    }
    suf_uart_result_t result = wait_status(io, SUF_UART_TX_DRAINED, start, timeout_ms);
    if (result != SUF_UART_OK) io->fault = true;
    return result;
}
