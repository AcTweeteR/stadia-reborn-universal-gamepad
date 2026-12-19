/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../../firmware/hardware/uart_h4_io.h"

typedef struct {
    uint8_t input[3];
    uint8_t output[4];
    size_t read_count;
    size_t written_count;
    uint32_t clock;
    bool advance;
    bool tx_ready;
    bool drained;
    bool rx_error;
    bool bad_byte;
} fake_uart_t;

static uint32_t status(void *ctx) {
    fake_uart_t *uart = ctx;
    uint32_t flags = 0;
    if (uart->read_count < sizeof(uart->input)) flags |= SUF_UART_READY_RX;
    if (uart->tx_ready) flags |= SUF_UART_READY_TX;
    if (uart->drained) flags |= SUF_UART_TX_DRAINED;
    if (uart->rx_error && uart->read_count == 1) flags |= SUF_UART_LINE_ERROR;
    return flags;
}

static bool read_byte(void *ctx, uint8_t *out) {
    fake_uart_t *uart = ctx;
    if (uart->bad_byte) return false;
    *out = uart->input[uart->read_count++];
    return true;
}

static void write_byte(void *ctx, uint8_t byte) {
    fake_uart_t *uart = ctx;
    assert(uart->written_count < sizeof(uart->output));
    uart->output[uart->written_count++] = byte;
}

static uint32_t ticks(void *ctx) {
    fake_uart_t *uart = ctx;
    if (uart->advance) ++uart->clock;
    return uart->clock;
}

int main(void) {
    fake_uart_t uart = {.input = {4, 0x10, 0}, .tx_ready = true, .drained = true};
    suf_uart_h4_io_t io = {
        .ctx = &uart, .status = status, .read = read_byte, .write = write_byte,
        .now_ms = ticks, .poll_limit = 5
    };
    uint8_t received_bytes[4] = {0};
    size_t received = 99;
    assert(suf_uart_h4_receive(&io, received_bytes, 2, &received) == SUF_UART_OK);
    assert(received == 2 && !memcmp(received_bytes, "\x04\x10", 2));
    assert(suf_uart_h4_receive(&io, received_bytes + 2, 1, &received) == SUF_UART_OK);
    assert(received == 1 && received_bytes[2] == 0 && received_bytes[3] == 0);
    assert(suf_uart_h4_receive(&io, received_bytes, 4, &received) == SUF_UART_OK);
    assert(received == 0);
    uart.read_count = 0;
    uart.rx_error = true;
    assert(suf_uart_h4_receive(&io, received_bytes, 1, &received) == SUF_UART_IO);
    assert(received == 0 && io.fault);
    io.fault = uart.rx_error = false;
    uart.bad_byte = true;
    assert(suf_uart_h4_receive(&io, received_bytes, 4, &received) == SUF_UART_IO);
    assert(received == 0 && io.fault);

    const uint8_t reset[] = {1, 3, 0x0c, 0};
    io.fault = false;
    assert(suf_uart_h4_transmit(&io, reset, sizeof(reset), 10) == SUF_UART_OK);
    assert(uart.written_count == sizeof(reset) && !memcmp(uart.output, reset, sizeof(reset)));
    uart.drained = false;
    uart.advance = true;
    uart.clock = UINT32_MAX - 2;
    uart.written_count = 0;
    assert(suf_uart_h4_transmit(&io, reset, sizeof(reset), 6) == SUF_UART_TIMEOUT);
    assert(uart.written_count == sizeof(reset) && io.fault);
    assert(suf_uart_h4_transmit(&io, reset, sizeof(reset), 10) == SUF_UART_IO);

    io.fault = false;
    uart.advance = uart.tx_ready = false;
    uart.written_count = 0;
    assert(suf_uart_h4_transmit(&io, reset, sizeof(reset), 10) == SUF_UART_TIMEOUT);
    assert(!uart.written_count && io.fault);
    puts("UART H4 deadline, RX and error tests passed");
}
