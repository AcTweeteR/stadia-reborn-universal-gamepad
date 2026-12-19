/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../../firmware/bluetooth/l2cap_classic.h"

typedef struct {
    uint8_t frames[32][48];
    size_t sizes[32];
    unsigned count;
    bool fail;
} wire_t;

static bool transmit(void *ctx, uint16_t cid, const uint8_t *pdu, size_t len) {
    wire_t *wire = ctx;
    assert(cid == 1u && wire->count < 32 && len <= 48);
    memcpy(wire->frames[wire->count], pdu, len);
    wire->sizes[wire->count++] = len;
    return !wire->fail;
}

static void expect(wire_t *wire, size_t index, const uint8_t *data, size_t len) {
    assert(index < wire->count && wire->sizes[index] == len);
    assert(memcmp(wire->frames[index], data, len) == 0);
}

#define SIGNAL(array) suf_classic_signal(&link, array, sizeof(array), now)
#define EXPECT(index, literal) expect(&wire, index, (const uint8_t *)(literal), sizeof(literal) - 1u)

static void test_lifecycle(void) {
    suf_classic_link_t link;
    wire_t wire = {0};
    uint32_t now = 0xfffffff0u;
    suf_classic_link_init(&link, transmit, &wire);
    const uint8_t control[] = {2, 0x11, 4, 0, 0x11, 0, 0x50, 0};
    const uint8_t interrupt[] = {2, 0x12, 4, 0, 0x13, 0, 0x50, 0};
    assert(SIGNAL(control));
    EXPECT(0, "\x03\x11\x08\x00\x00\x00\x50\x00\x03\x00\x00\x00");
    assert(!suf_classic_channel(&link, 0x0011, NULL, NULL, NULL));
    suf_classic_set_hid_authorized(&link, true);
    assert(SIGNAL(control));
    EXPECT(1, "\x03\x11\x08\x00\x41\x00\x50\x00\x00\x00\x00\x00");
    EXPECT(2, "\x04\x01\x08\x00\x50\x00\x00\x00\x01\x02\xa0\x02");
    assert(SIGNAL(control));
    EXPECT(3, "\x03\x11\x08\x00\x41\x00\x50\x00\x00\x00\x00\x00");
    assert(SIGNAL(interrupt));
    EXPECT(4, "\x03\x12\x08\x00\x00\x00\x50\x00\x07\x00\x00\x00");
    const uint8_t undersized_mtu[] = {4, 0x21, 8, 0, 0x41, 0, 0, 0, 1, 2, 47, 0};
    assert(SIGNAL(undersized_mtu));
    EXPECT(5, "\x05\x21\x0a\x00\x50\x00\x00\x00\x01\x00\x01\x02\x30\x00");
    const uint8_t unknown[] = {4, 0x22, 7, 0, 0x41, 0, 0, 0, 0x20, 1, 0x99};
    assert(SIGNAL(unknown));
    EXPECT(6, "\x05\x22\x09\x00\x50\x00\x00\x00\x03\x00\x20\x01\x99");
    const uint8_t configurations[] = {
        4, 0x23, 8, 0, 0x41, 0, 0, 0, 1, 2, 64, 0,
        5, 0x02, 6, 0, 0x41, 0, 0, 0, 0, 0
    };
    assert(SIGNAL(configurations));
    EXPECT(7, "\x05\x23\x06\x00\x50\x00\x00\x00\x00\x00");
    assert(!suf_classic_channel(&link, 0x0011, NULL, NULL, NULL)); /* ID 2 was stale. */
    const uint8_t config_answer[] = {5, 1, 6, 0, 0x41, 0, 0, 0, 0, 0};
    assert(SIGNAL(config_answer));
    uint16_t local, peer, mtu;
    assert(suf_classic_channel(&link, 0x0011, &local, &peer, &mtu));
    assert(local == 0x41 && peer == 0x50 && mtu == 64);
    now = 0x00001000u;
    assert(suf_classic_tick(&link, now)); /* Open channels are not subject to opening deadline. */
    assert(suf_classic_disconnect(&link, 0x0011, now));
    EXPECT(8, "\x06\x02\x04\x00\x50\x00\x41\x00");
    assert(!suf_classic_channel(&link, 0x0011, NULL, NULL, NULL));
    const uint8_t disconnect_answer[] = {7, 2, 4, 0, 0x50, 0, 0x41, 0};
    assert(SIGNAL(disconnect_answer));
    assert(SIGNAL(control));
    assert(wire.count == 11u);
    now += 4000u;
    assert(!suf_classic_tick(&link, now));
    assert(!suf_classic_channel(&link, 0x0011, NULL, NULL, NULL));
}

static void test_discovery_and_failures(void) {
    suf_classic_link_t link;
    wire_t wire = {0};
    uint32_t now = 0;
    suf_classic_link_init(&link, transmit, &wire);
    const uint8_t truncated[] = {2, 0x31, 4, 0, 1, 0, 0x50, 0, 2};
    assert(!SIGNAL(truncated) && wire.count == 0);
    const uint8_t info_and_sdp[] = {
        0x0a, 0x30, 2, 0, 2, 0,
        2, 0x31, 4, 0, 1, 0, 0x50, 0
    };
    assert(SIGNAL(info_and_sdp));
    EXPECT(0, "\x0b\x30\x08\x00\x02\x00\x00\x00\x00\x00\x00\x00");
    EXPECT(1, "\x03\x31\x08\x00\x40\x00\x50\x00\x00\x00\x00\x00");
    EXPECT(2, "\x04\x01\x08\x00\x50\x00\x00\x00\x01\x02\xa0\x02");
    const uint8_t remote_close[] = {6, 0x33, 4, 0, 0x40, 0, 0x50, 0};
    const uint8_t wrong_peer_close[] = {6, 0x33, 4, 0, 0x40, 0, 0x51, 0};
    assert(SIGNAL(wrong_peer_close) && wire.count == 3);
    assert(SIGNAL(remote_close));
    EXPECT(3, "\x07\x33\x04\x00\x40\x00\x50\x00");
    assert(SIGNAL(remote_close));
    EXPECT(4, "\x01\x33\x06\x00\x02\x00\x40\x00\x50\x00");
    const uint8_t echo[] = {8, 0x34, 1, 0, 0xff};
    assert(SIGNAL(echo));
    EXPECT(5, "\x09\x34\x00\x00");
    wire.fail = true;
    assert(!SIGNAL(info_and_sdp) && link.fault);

    wire.fail = false;
    suf_classic_link_init(&link, transmit, &wire);
    suf_classic_set_hid_authorized(&link, true);
    const uint8_t control[] = {2, 0x11, 4, 0, 0x11, 0, 0x50, 0};
    assert(SIGNAL(control));
    suf_classic_set_hid_authorized(&link, false);
    assert(!suf_classic_tick(&link, now));
}

int main(void) {
    test_lifecycle();
    test_discovery_and_failures();
    puts("Classic L2CAP signaling tests passed");
}
