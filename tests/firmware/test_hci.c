/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../../firmware/bluetooth/hci_boot.h"
#include "../../firmware/bluetooth/hci_acl.h"

static const uint8_t hcd[] = {
    0x4c, 0xfc, 5, 0, 0, 0x22, 0, 0xa5,
    0x4e, 0xfc, 4, 0xff, 0xff, 0xff, 0xff
};
static const uint8_t expected_frames[][9] = {
    {1, 3, 0x0c, 0},
    {1, 0x2e, 0xfc, 0},
    {1, 0x4c, 0xfc, 5, 0, 0, 0x22, 0, 0xa5},
    {1, 0x4e, 0xfc, 4, 0xff, 0xff, 0xff, 0xff},
    {1, 3, 0x0c, 0}
};

typedef struct { size_t writes; bool io_error; } radio_t;

static int tx(void *ctx, const uint8_t *frame, size_t len) {
    radio_t *radio = ctx;
    if (radio->io_error) return -1;
    assert(radio->writes < sizeof(expected_frames) / sizeof(expected_frames[0]));
    const uint8_t *expect = expected_frames[radio->writes++];
    assert(len == 4u + expect[3] && !memcmp(frame, expect, len));
    return 0;
}

static void reply(suf_hci_boot_t *boot, uint16_t op, uint8_t credits,
                  uint8_t status, uint32_t now, size_t split) {
    uint8_t event[] = {4, 0x0e, 4, credits, (uint8_t)op, (uint8_t)(op >> 8), status};
    suf_hci_boot_receive(boot, event, split, now);
    suf_hci_boot_receive(boot, event + split, sizeof(event) - split, now + 1);
}

static void test_bootstrap(void) {
    for (size_t split = 0; split <= 7; ++split) {
        radio_t radio = {0};
        suf_hci_boot_t boot;
        assert(suf_hci_boot_begin(&boot, tx, &radio, hcd, sizeof(hcd), 0));
        suf_hci_boot_tick(&boot, 0);
        reply(&boot, 0x0c03, 0, 0, 1, split);
        suf_hci_boot_tick(&boot, 3);
        assert(radio.writes == 1);
        const uint8_t grant[] = {4, 0x0e, 3, 1, 0, 0};
        suf_hci_boot_receive(&boot, grant, sizeof(grant), 4);
        suf_hci_boot_tick(&boot, 4);
        assert(radio.writes == 2);
        reply(&boot, 0xfc2e, 1, 0, 5, split);
        suf_hci_boot_tick(&boot, 54);
        assert(radio.writes == 2);
        suf_hci_boot_tick(&boot, 56);
        assert(radio.writes == 3);
        reply(&boot, 0xfc4c, 1, 0, 57, split);
        suf_hci_boot_tick(&boot, 60);
        assert(radio.writes == 4);
        reply(&boot, 0xfc4e, 1, 0, 61, split);
        suf_hci_boot_tick(&boot, 310);
        assert(radio.writes == 4);
        suf_hci_boot_tick(&boot, 312);
        assert(radio.writes == 5);
        reply(&boot, 0x0c03, 1, 0, 313, split);
        assert(boot.state == SUF_HCI_BOOT_READY && boot.error == SUF_HCI_ERROR_NONE);
    }
}

static void test_failures(void) {
    suf_hci_boot_t boot;
    radio_t radio = {0};
    for (size_t i = 0; i < sizeof(hcd); ++i) {
        assert(!suf_hci_boot_begin(&boot, tx, &radio, hcd, i, 0));
        suf_hci_boot_tick(&boot, 0);
        assert(boot.error == SUF_HCI_ERROR_HCD && radio.writes == 0);
    }
    assert(suf_hci_boot_begin(&boot, tx, &radio, hcd, sizeof(hcd), 0));
    suf_hci_boot_tick(&boot, 0);
    reply(&boot, 0x0c01, 1, 0, 10, 7);
    assert(boot.error == SUF_HCI_ERROR_RESPONSE);
    radio.writes = 0;
    assert(suf_hci_boot_begin(&boot, tx, &radio, hcd, sizeof(hcd), 0));
    suf_hci_boot_tick(&boot, 0);
    reply(&boot, 0x0c03, 1, 0x0c, 10, 7);
    assert(boot.error == SUF_HCI_ERROR_CONTROLLER && boot.status == 0x0c);
    radio.writes = 0;
    assert(suf_hci_boot_begin(&boot, tx, &radio, hcd, sizeof(hcd), 0xfffffff0u));
    suf_hci_boot_tick(&boot, 0xfffffff0u);
    const uint8_t status[] = {4, 0x0f, 4, 0, 1, 3, 0x0c};
    suf_hci_boot_receive(&boot, status, sizeof(status), 100);
    assert(boot.state == SUF_HCI_BOOT_RESET_ROM);
    suf_hci_boot_tick(&boot, 1000);
    assert(boot.error == SUF_HCI_ERROR_TIMEOUT);
    radio.writes = 0;
    assert(suf_hci_boot_begin(&boot, tx, &radio, hcd, sizeof(hcd), 0));
    suf_hci_boot_tick(&boot, 0);
    const uint8_t partial[] = {4, 0x0e, 4, 1, 3};
    suf_hci_boot_receive(&boot, partial, sizeof(partial), 10);
    suf_hci_boot_tick(&boot, 210);
    assert(boot.error == SUF_HCI_ERROR_FRAME);
    radio.writes = 0;
    assert(suf_hci_boot_begin(&boot, tx, &radio, hcd, sizeof(hcd), 0));
    suf_hci_boot_uart_fault(&boot);
    suf_hci_boot_tick(&boot, 0);
    assert(boot.error == SUF_HCI_ERROR_UART && radio.writes == 0);
    radio.io_error = true;
    assert(suf_hci_boot_begin(&boot, tx, &radio, hcd, sizeof(hcd), 0));
    suf_hci_boot_tick(&boot, 0);
    assert(boot.error == SUF_HCI_ERROR_TX);
}

static void test_reset_response_validation(void) {
    radio_t radio = {0};
    suf_hci_boot_t boot;
    const uint8_t extra_reset_byte[] = {4, 0x0e, 5, 1, 3, 0x0c, 0, 0x55};
    assert(suf_hci_boot_begin(&boot, tx, &radio, hcd, sizeof(hcd), 0));
    suf_hci_boot_tick(&boot, 0);
    suf_hci_boot_receive(&boot, extra_reset_byte, sizeof extra_reset_byte, 1);
    assert(boot.state == SUF_HCI_BOOT_FAILED && boot.error == SUF_HCI_ERROR_RESPONSE);
    suf_hci_boot_tick(&boot, 1000);
    assert(radio.writes == 1);

    const uint8_t final_batch[] = {4, 0x0e, 4, 1, 3, 0x0c, 0,
                                  4, 0x10, 1, 0x42};
    for (size_t split = 0; split < 7; ++split) {
        radio = (radio_t){0};
        assert(suf_hci_boot_begin(&boot, tx, &radio, hcd, sizeof(hcd), 0));
        /* Drive the complete synthetic bootstrap up to its final Reset. */
        suf_hci_boot_tick(&boot, 0);
        reply(&boot, 0x0c03, 1, 0, 1, 0);
        suf_hci_boot_tick(&boot, 2);
        reply(&boot, 0xfc2e, 1, 0, 3, 0);
        suf_hci_boot_tick(&boot, 54);
        reply(&boot, 0xfc4c, 1, 0, 55, 0);
        suf_hci_boot_tick(&boot, 56);
        reply(&boot, 0xfc4e, 1, 0, 57, 0);
        suf_hci_boot_tick(&boot, 308);
        assert(boot.state == SUF_HCI_BOOT_RESET_PATCHED && radio.writes == 5);
        suf_hci_boot_receive(&boot, final_batch, split, 309);
        suf_hci_boot_receive(&boot, final_batch + split, sizeof final_batch - split, 310);
        assert(boot.state == SUF_HCI_BOOT_FAILED);
        assert(boot.error == SUF_HCI_ERROR_CONTROLLER && boot.status == 0x42);
    }
}

static void on_packet(void *ctx, uint8_t type, const uint8_t *p, size_t len) {
    unsigned *count = ctx;
    switch ((*count)++) {
    case 0:
        assert(type == 2 && len == 9 && !memcmp(p, "\x42\x20\x05\x00\x01\x00\x40\x00\xa1", 9));
        break;
    case 1:
        assert(type == 4 && len == 6 && !memcmp(p, "\x05\x04\x00\x42\x00\x13", 6));
        break;
    default:
        assert(false);
    }
}

static void test_framing(void) {
    static const uint8_t input[] = {
        2, 0x42, 0x20, 5, 0, 1, 0, 0x40, 0, 0xa1,
        4, 5, 4, 0, 0x42, 0, 0x13
    };
    for (size_t split = 0; split <= sizeof(input); ++split) {
        suf_h4_t rx;
        unsigned count = 0;
        suf_h4_reset(&rx);
        assert(suf_h4_feed(&rx, input, split, on_packet, &count));
        assert(suf_h4_feed(&rx, input + split, sizeof(input) - split, on_packet, &count));
        assert(count == 2 && !rx.type);
    }
    suf_h4_t rx;
    suf_h4_reset(&rx);
    const uint8_t oversized[] = {2, 0x42, 0x20, 1, 4};
    assert(!suf_h4_feed(&rx, oversized, sizeof(oversized), NULL, NULL));
    assert(!suf_h4_feed(&rx, input, sizeof(input), NULL, NULL));
    suf_h4_reset(&rx);
    const uint8_t wrong_type[] = {1, 4, 5, 0};
    assert(!suf_h4_feed(&rx, wrong_type, sizeof(wrong_type), NULL, NULL));
}

static void on_sdu(void *ctx, uint16_t cid, const uint8_t *payload, size_t len) {
    unsigned *count = ctx;
    assert(cid == 0x0040u && len == 5u);
    assert(memcmp(payload, "\xa1\x30\x61\x21\x81", len) == 0);
    ++*count;
}

static void test_acl(void) {
    const uint8_t first[] = {0x42, 0x20, 6, 0, 5, 0, 0x40, 0, 0xa1, 0x30};
    const uint8_t tail[] = {0x42, 0x10, 3, 0, 0x61, 0x21, 0x81};
    const uint8_t other_link[] = {0x43, 0x10, 3, 0, 0x61, 0x21, 0x81};
    const uint8_t oversized[] = {0x42, 0x10, 4, 0, 0x61, 0x21, 0x81, 0xff};
    const uint8_t unsplit[] = {0x42, 0x20, 9, 0, 5, 0, 0x40, 0, 0xa1, 0x30, 0x61, 0x21, 0x81};
    suf_hci_acl_t rx;
    unsigned count = 0;
    suf_hci_acl_link(&rx, true, 0x42);
    assert(suf_hci_acl_receive(&rx, first, sizeof(first), on_sdu, &count) == SUF_HCI_ACL_PENDING);
    assert(suf_hci_acl_receive(&rx, other_link, sizeof(other_link), on_sdu, &count) == SUF_HCI_ACL_IGNORED);
    assert(suf_hci_acl_receive(&rx, tail, sizeof(tail), on_sdu, &count) == SUF_HCI_ACL_DELIVERED);
    assert(count == 1u);
    assert(suf_hci_acl_receive(&rx, first, sizeof(first), on_sdu, &count) == SUF_HCI_ACL_PENDING);
    assert(suf_hci_acl_receive(&rx, oversized, sizeof(oversized), on_sdu, &count) == SUF_HCI_ACL_MALFORMED);
    assert(suf_hci_acl_receive(&rx, tail, sizeof(tail), on_sdu, &count) == SUF_HCI_ACL_MALFORMED);
    assert(suf_hci_acl_receive(&rx, first, sizeof(first), on_sdu, &count) == SUF_HCI_ACL_PENDING);
    suf_hci_acl_link(&rx, false, 0x42);
    assert(suf_hci_acl_receive(&rx, tail, sizeof(tail), on_sdu, &count) == SUF_HCI_ACL_IGNORED);
    suf_hci_acl_link(&rx, true, 0x42);
    assert(suf_hci_acl_receive(&rx, tail, sizeof(tail), on_sdu, &count) == SUF_HCI_ACL_MALFORMED);
    assert(suf_hci_acl_receive(&rx, unsplit, sizeof(unsplit) - 1u, on_sdu, &count) == SUF_HCI_ACL_MALFORMED);
    assert(suf_hci_acl_receive(&rx, unsplit, sizeof(unsplit), on_sdu, &count) == SUF_HCI_ACL_DELIVERED);
    assert(count == 2u);
}

int main(void) {
    test_bootstrap();
    test_failures();
    test_reset_response_validation();
    test_framing();
    test_acl();
    puts("Synthetic H4, PatchRAM and ACL tests passed");
}
