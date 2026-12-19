/* SPDX-License-Identifier: MIT */
#pragma once
#include "journal.h"

typedef struct {
    uint32_t jedec_id, capacity, erase_size, page_size, program_unit;
    uint32_t programs_per_page; /* Guaranteed partial programs per erase. */
} suf_nor_geometry_t;

typedef struct {
    uint32_t offset, length;
} suf_nor_range_t;

typedef struct {
    void *ctx;
    bool (*identify)(void *, suf_nor_geometry_t *);
    bool (*read)(void *, uint32_t, uint8_t *, size_t);
    bool (*erase_sector)(void *, uint32_t);
    bool (*program_page)(void *, uint32_t, const uint8_t *, size_t);
} suf_nor_ops_t;

/* Offsets are relative to flash. This policy must come from the trusted board
 * manifest, with an explicit settings reservation and all protected ranges. */
typedef struct {
    suf_nor_geometry_t expected;
    suf_nor_range_t reserved;
    uint32_t slots[2];
    const suf_nor_range_t *protected_ranges;
    size_t protected_count;
} suf_nor_policy_t;

typedef struct {
    suf_store_t store;
    suf_nor_ops_t ops;
    suf_nor_geometry_t geometry;
    uint32_t slots[2];
} suf_nor_store_t;

/* Backend operations are synchronous. Calls must be serialized by the owner. */
bool suf_nor_store_open(suf_nor_store_t *, const suf_nor_ops_t *, const suf_nor_policy_t *);
