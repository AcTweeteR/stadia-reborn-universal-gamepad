/* SPDX-License-Identifier: MIT */
#include "nor_store.h"

static bool same_geometry(const suf_nor_geometry_t *a, const suf_nor_geometry_t *b) {
    return a->jedec_id == b->jedec_id && a->capacity == b->capacity &&
        a->erase_size == b->erase_size && a->page_size == b->page_size &&
        a->program_unit == b->program_unit && a->programs_per_page == b->programs_per_page;
}

static bool valid_range(suf_nor_range_t r, uint32_t capacity) {
    return r.length && r.offset < capacity && r.length <= capacity - r.offset;
}

static bool overlap(suf_nor_range_t a, suf_nor_range_t b) {
    return a.offset < b.offset + b.length && b.offset < a.offset + a.length;
}

static bool identity_matches(suf_nor_store_t *nor) {
    suf_nor_geometry_t current;
    return nor->ops.identify(nor->ops.ctx, &current) &&
           same_geometry(&nor->geometry, &current);
}

static bool read_record(void *ctx, unsigned slot, uint8_t *data) {
    suf_nor_store_t *nor = ctx;
    return slot < 2 && data && identity_matches(nor) &&
        nor->ops.read(nor->ops.ctx, nor->slots[slot], data, SUF_RECORD_SIZE);
}

static bool erase_record(void *ctx, unsigned slot) {
    suf_nor_store_t *nor = ctx;
    return slot < 2 && identity_matches(nor) &&
        nor->ops.erase_sector(nor->ops.ctx, nor->slots[slot]);
}

static bool program_record(void *ctx, unsigned slot, size_t offset, const uint8_t *data, size_t length) {
    suf_nor_store_t *nor = ctx;
    if (slot >= 2 || !data || !length || offset >= SUF_RECORD_SIZE ||
        length > SUF_RECORD_SIZE - offset || offset % nor->geometry.program_unit ||
        length % nor->geometry.program_unit) return false;
    uint32_t address = nor->slots[slot] + (uint32_t)offset;
    while (length) {
        size_t chunk = nor->geometry.page_size - address % nor->geometry.page_size;
        if (chunk > length) chunk = length;
        if (!identity_matches(nor) || !nor->ops.program_page(nor->ops.ctx, address, data, chunk)) return false;
        address += (uint32_t)chunk;
        data += chunk;
        length -= chunk;
    }
    return true;
}

bool suf_nor_store_open(suf_nor_store_t *nor, const suf_nor_ops_t *ops, const suf_nor_policy_t *policy) {
    if (!nor) return false;
    suf_memset(nor, 0, sizeof(*nor));
    if (!policy || !ops || !ops->identify || !ops->read || !ops->erase_sector ||
        !ops->program_page || !policy->protected_ranges || !policy->protected_count) return false;
    suf_nor_geometry_t geometry;
    if (!ops->identify(ops->ctx, &geometry) || !geometry.jedec_id ||
        (geometry.jedec_id & 0xFFFFFFu) == 0xFFFFFFu ||
        !same_geometry(&geometry, &policy->expected) ||
        geometry.erase_size < SUF_RECORD_SIZE || !geometry.page_size ||
        !geometry.program_unit || !geometry.programs_per_page ||
        (SUF_RECORD_BODY % geometry.page_size && geometry.programs_per_page < 2u) ||
        geometry.capacity % geometry.erase_size ||
        geometry.erase_size % geometry.page_size || geometry.page_size % geometry.program_unit ||
        SUF_RECORD_BODY % geometry.program_unit || 4u % geometry.program_unit ||
        !valid_range(policy->reserved, geometry.capacity) ||
        policy->slots[0] == policy->slots[1]) return false;

    for (unsigned i = 0; i < 2; ++i) {
        suf_nor_range_t sector = {policy->slots[i], geometry.erase_size};
        if (!valid_range(sector, geometry.capacity) || sector.offset % geometry.erase_size ||
            sector.offset < policy->reserved.offset ||
            sector.offset + sector.length > policy->reserved.offset + policy->reserved.length) return false;
        for (size_t j = 0; j < policy->protected_count; ++j) {
            suf_nor_range_t r = policy->protected_ranges[j];
            if (!valid_range(r, geometry.capacity) || overlap(sector, r)) return false;
        }
    }

    nor->ops = *ops;
    nor->geometry = geometry;
    nor->slots[0] = policy->slots[0];
    nor->slots[1] = policy->slots[1];
    nor->store = (suf_store_t){nor, read_record, erase_record, program_record};
    return true;
}
