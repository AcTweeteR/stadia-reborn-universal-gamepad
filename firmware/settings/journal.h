/* SPDX-License-Identifier: MIT */
#pragma once
#include "settings.h"

/* Two independent erase units, supplied by a future verified board backend.
 * Sequence, settings, CRC, then commit marker in a separate program operation. */
#define SUF_RECORD_BODY (SUF_SETTINGS_WIRE_SIZE + 8u)
#define SUF_RECORD_SIZE (SUF_RECORD_BODY + 4u)
typedef struct {
    void *ctx;
    bool (*read)(void *, unsigned slot, uint8_t record[SUF_RECORD_SIZE]);
    bool (*erase)(void *, unsigned slot);
    bool (*program)(void *, unsigned slot, size_t offset, const uint8_t *, size_t);
} suf_store_t;

bool suf_store_load(const suf_store_t *, suf_settings_t *);
bool suf_store_save(const suf_store_t *, const suf_settings_t *);
