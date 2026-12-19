/* SPDX-License-Identifier: MIT */
#include "journal.h"

#define COMMIT 0x31554653u
typedef struct {
    uint8_t data[SUF_RECORD_SIZE];
    uint32_t seq;
    bool valid;
} record_t;

static bool decode(record_t *r, suf_settings_t *s) {
    r->seq = suf_read_le32(r->data);
    return suf_read_le32(r->data + SUF_RECORD_BODY) == COMMIT &&
        suf_read_le32(r->data + SUF_RECORD_BODY - 4u) ==
        suf_settings_crc32(r->data, SUF_RECORD_BODY - 4u) &&
        suf_settings_deserialize(s, r->data + 4, SUF_SETTINGS_WIRE_SIZE);
}

/* -1 means blank, -2 means unsafe to modify. Never erase on read error. */
static int inspect(const suf_store_t *io, record_t r[2]) {
    bool blank[2] = {true, true};
    suf_settings_t temp;
    for (unsigned i = 0; i < 2; ++i) {
        if (!io || !io->read || !io->read(io->ctx, i, r[i].data)) return -2;
        r[i].valid = decode(&r[i], &temp);
        if (!r[i].valid &&
            suf_read_le32(r[i].data + SUF_RECORD_BODY) == COMMIT &&
            suf_read_le32(r[i].data + SUF_RECORD_BODY - 4u) ==
                suf_settings_crc32(r[i].data, SUF_RECORD_BODY - 4u) &&
            suf_read_le32(r[i].data + 4u) == SUF_SETTINGS_MAGIC &&
            suf_read_le16(r[i].data + 8u) > SUF_SETTINGS_VERSION) return -2;

        for (size_t j = 0; j < SUF_RECORD_SIZE; ++j)
            if (r[i].data[j] != 0xff) blank[i] = false;
    }
    if (!r[0].valid && !r[1].valid) {
        /* Recover a first save interrupted before commit. Unknown committed
         * formats and damage to both slots require explicit maintenance. */
        for (unsigned i = 0; i < 2; ++i)
            if (suf_read_le32(r[i].data + SUF_RECORD_BODY) == COMMIT) return -2;
        return blank[0] || blank[1] ? -1 : -2;
    }
    if (!r[0].valid) return 1;
    if (!r[1].valid) return 0;
    uint32_t delta = r[1].seq - r[0].seq;
    if (delta == 0 || delta == 0x80000000u) return -2;
    return delta < 0x80000000u ? 1 : 0;
}

bool suf_store_load(const suf_store_t *io, suf_settings_t *s) {
    record_t r[2];
    int i = inspect(io, r);
    if (!s) return false;
    if (i >= 0) return decode(&r[i], s);
    suf_settings_defaults(s);
    return false;
}

static bool equal_bytes(const uint8_t *a, const uint8_t *b, size_t n) {
    for (size_t j = 0; j < n; ++j) if (a[j] != b[j]) return false;
    return true;
}

bool suf_store_save(const suf_store_t *io, const suf_settings_t *s) {
    record_t r[2];
    uint8_t next[SUF_RECORD_SIZE];
    suf_settings_t temp;
    if (!io || !io->erase || !io->program || !s ||
        s->length != SUF_SETTINGS_WIRE_SIZE ||
        !suf_settings_serialize(s, next + 4, SUF_SETTINGS_WIRE_SIZE) ||
        !suf_settings_deserialize(&temp, next + 4, SUF_SETTINGS_WIRE_SIZE)) return false;
    int i = inspect(io, r);
    if (i == -2) return false;
    if (i >= 0 && equal_bytes(r[i].data + 4, next + 4, SUF_SETTINGS_WIRE_SIZE)) return true;
    unsigned dest = i == 0 ? 1 : 0;
    suf_write_le32(next, i < 0 ? 0u : r[i].seq + 1u);
    suf_write_le32(next + SUF_RECORD_BODY - 4, suf_settings_crc32(next, SUF_RECORD_BODY - 4));
    suf_write_le32(next + SUF_RECORD_BODY, COMMIT);
    uint8_t *check = r[dest].data;
    if (!io->erase(io->ctx, dest) || !io->read(io->ctx, dest, check)) return false;
    for (size_t j = 0; j < SUF_RECORD_SIZE; ++j) if (check[j] != 0xff) return false;
    return io->program(io->ctx, dest, 0, next, SUF_RECORD_BODY) &&
        io->read(io->ctx, dest, check) && equal_bytes(next, check, SUF_RECORD_BODY) &&
        io->program(io->ctx, dest, SUF_RECORD_BODY, next + SUF_RECORD_BODY, 4) &&
        io->read(io->ctx, dest, check) && equal_bytes(next, check, SUF_RECORD_SIZE);
}
