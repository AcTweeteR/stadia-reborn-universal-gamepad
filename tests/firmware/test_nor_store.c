/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <string.h>
#include "../../firmware/settings/nor_store.h"
#include "../../firmware/input/input_pipeline.h"

static suf_nor_geometry_t chip = {0xef4018, 4096, 1024, 64, 4, 2};
static uint8_t flash[4096];
static unsigned writes, change_id_after;
static bool identify(void *ctx, suf_nor_geometry_t *out) {
    (void)ctx;
    *out = chip;
    return true;
}
static bool read_bytes(void *ctx, uint32_t address, uint8_t *out, size_t length) {
    (void)ctx;
    assert(address + length <= sizeof(flash));
    memcpy(out, flash + address, length);
    return true;
}
static bool erase(void *ctx, uint32_t address) {
    (void)ctx;
    assert(address == 1024 || address == 2048);
    memset(flash+address, 255, 1024);
    return true;
}
static bool program(void *ctx, uint32_t address, const uint8_t *data, size_t length) {
    (void)ctx;
    assert(address >= 1024 && address + length <= 3072 && address % 4 == 0);
    assert(length % 4 == 0 && address / 64 == (address + length - 1) / 64);
    if (++writes == change_id_after) ++chip.jedec_id;
    for (size_t i = 0; i < length; ++i) flash[address+i] &= data[i];
    return true;
}
int main(void) {
    const suf_nor_ops_t ops = {NULL, identify, read_bytes, erase, program};
    const suf_nor_range_t protected_ranges[] = {{0, 1024}, {3072, 1024}};
    suf_nor_policy_t policy = {chip, {0, 3072}, {0, 2048}, protected_ranges, 2};
    suf_nor_store_t nor;
    memset(flash, 255, sizeof(flash));
    assert(!suf_nor_store_open(&nor, &ops, &policy)); /* protected sector */
    policy.reserved = (suf_nor_range_t){1024, 2048};
    policy.slots[0] = 1028;
    assert(!suf_nor_store_open(&nor, &ops, &policy)); /* misaligned */
    policy.slots[0] = 1024;
    policy.expected.page_size = 128;
    assert(!suf_nor_store_open(&nor, &ops, &policy)); /* wrong geometry */
    chip.programs_per_page = 1;
    policy.expected = chip;
    assert(!suf_nor_store_open(&nor, &ops, &policy));
    chip.programs_per_page = 2;
    policy.expected = chip;
    assert(suf_nor_store_open(&nor, &ops, &policy));
    suf_settings_t s, loaded;
    suf_settings_defaults(&s);
    uint8_t legacy[SUF_SETTINGS_WIRE_SIZE];
    assert(suf_settings_serialize(&s, legacy, sizeof(legacy)) == sizeof(legacy));
    suf_write_le16(legacy+4, 1);
    suf_write_le32(legacy+sizeof(legacy)-4, suf_settings_crc32(legacy, sizeof(legacy)-4));
    assert(suf_settings_deserialize(&loaded, legacy, sizeof(legacy)));
    assert(loaded.axis_invert_mask == 0 && loaded.version == 2);
    legacy[191]=1;
    suf_write_le32(legacy+sizeof(legacy)-4, suf_settings_crc32(legacy, sizeof(legacy)-4));
    assert(!suf_settings_deserialize(&loaded, legacy, sizeof(legacy)));
    suf_raw_input_t raw = {.stick_adc={3648,448,3648,448}, .trig_adc={1740,1740},
                           .gpio_active_low=SUF_BTN_ALL_MASK};
    suf_input_state_t state;
    suf_input_ctx_t input;
    suf_input_init(&input);
    s.stick_dz_mode = SUF_DZ_NONE;
    s.axis_invert_mask = 6;
    suf_input_process(&input, &raw, &s, 0, &state);
    assert(state.lx == 32767 && state.ly == 32767 && state.rx == -32767 && state.ry == -32767);
    s.axis_invert_mask = 10;
    assert(suf_store_save(&nor.store, &s));
    assert(writes == 5); /* Four body pages, separate commit operation. */
    assert(suf_store_load(&nor.store, &loaded) && loaded.axis_invert_mask == 10);
    ++chip.jedec_id;
    s.axis_invert_mask = 3;
    assert(!suf_store_save(&nor.store, &s) && writes == 5);
    --chip.jedec_id;
    assert(suf_store_load(&nor.store, &loaded) && loaded.axis_invert_mask == 10);
    change_id_after = writes + 1u;
    assert(!suf_store_save(&nor.store, &s) && writes == change_id_after);
    --chip.jedec_id;
    assert(suf_store_load(&nor.store, &loaded) && loaded.axis_invert_mask == 10);
    chip.jedec_id = 0xffffffu;
    policy.expected = chip;
    assert(!suf_nor_store_open(&nor, &ops, &policy));
    for (size_t n = 0; n < 1024; ++n)
        assert(flash[n] == 255 && flash[3072+n] == 255);
}
