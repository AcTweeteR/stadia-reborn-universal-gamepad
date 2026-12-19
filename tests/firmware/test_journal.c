/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <string.h>
#include "../../firmware/settings/journal.h"
#include "../../firmware/profiles/profile.h"
#include "../../firmware/bluetooth/bt_protocol.h"

static unsigned budget, erases;
static uint8_t nor[2][SUF_RECORD_SIZE];
static bool read_slot(void *ctx, unsigned slot, uint8_t *dst) {
    if (ctx) return false;
    memcpy(dst, nor[slot], SUF_RECORD_SIZE);
    return true;
}
static bool erase(void *ctx, unsigned slot) {
    (void)ctx;
    ++erases;
    for (unsigned j=0; j<SUF_RECORD_SIZE; ++j) {
        if (!budget) return false;
        --budget;
        nor[slot][j]=255;
    }
    return true;
}
static bool program(void *ctx, unsigned slot, size_t off, const uint8_t *src, size_t n) {
    (void)ctx;
    assert(off+n <= SUF_RECORD_SIZE);
    for (size_t j=0;j<n;++j) {
        if (!budget) return false;
        --budget;
        nor[slot][off+j] &= src[j];
    }
    return true;
}
int main(void) {
    suf_store_t io={NULL,read_slot,erase,program};
    suf_settings_t s,t;
    memset(nor,255,sizeof nor);
    for (unsigned cut=0; cut<2*SUF_RECORD_SIZE; ++cut) {
        memset(nor,255,sizeof nor);
        assert(!suf_store_load(&io,&s));
        budget=cut;
        assert(!suf_store_save(&io,&s));
        budget=10000;
        assert(suf_store_save(&io,&s));
        assert(suf_store_load(&io,&t) && t.poll_rate_hz==1000);
    }
    memset(nor,255,sizeof nor);
    erases=0;
    assert(!suf_store_load(&io,&s));
    budget=10000;
    assert(suf_store_save(&io,&s));
    assert(suf_store_save(&io,&s) && erases==1);
    s.poll_rate_hz=500;
    assert(suf_store_save(&io,&s));
    uint8_t snapshot[sizeof nor];
    memcpy(snapshot,nor,sizeof nor);
    s.poll_rate_hz=125;
    io.ctx=&s;
    assert(!suf_store_save(&io,&s) && erases==2);
    io.ctx=NULL;
    for (unsigned cut=0; cut<=2*SUF_RECORD_SIZE; ++cut) {
        memcpy(nor,snapshot,sizeof nor);
        budget=cut;
        bool ok=suf_store_save(&io,&s);
        assert(ok==(cut==2*SUF_RECORD_SIZE));
        assert(suf_store_load(&io,&t) && t.poll_rate_hz==(ok?125:500));
    }
    for (unsigned j=0;j<SUF_RECORD_SIZE;++j) {
        nor[0][j]^=1;
        assert(suf_store_load(&io,&t) && t.poll_rate_hz==500);
        nor[0][j]^=1;
    }
    /* Refuse to erase a committed record from a newer firmware. */
    uint8_t legacy_snapshot[sizeof nor];
    memcpy(legacy_snapshot, nor, sizeof nor);
    suf_write_le16(nor[0]+8, SUF_SETTINGS_VERSION+1);
    suf_write_le32(nor[0]+SUF_RECORD_BODY-4, suf_settings_crc32(nor[0], SUF_RECORD_BODY-4));
    unsigned previous_erases=erases;
    budget=10000;
    assert(!suf_store_save(&io,&s) && erases==previous_erases);
    memcpy(nor, legacy_snapshot, sizeof nor);
    uint32_t seed=42;
    for (unsigned i=0;i<50000;++i) {
        uint8_t req[66],resp[64];
        for (size_t j=0;j<sizeof req;++j) {
            seed=1664525u*seed+1013904223u;
            req[j]=(uint8_t)(seed>>24);
        }
        size_t len=i%67;
        suf_hcd_iter_t it;
        suf_hcd_cmd_t cmd;
        suf_hcd_iter_init(&it,req,len);
        while (suf_hcd_iter_next(&it,&cmd)==1) assert(it.offset<=len);
        req[0]=0xf0+(i%8);
        req[1]=(i/8)%4;
        suf_vendor_ctx_t v={.settings=&s};
        t=s;
        size_t n=suf_vendor_handle_packet(&v,req,len,resp,sizeof resp);
        if (!n || resp[1]) assert(!memcmp(&s,&t,sizeof s));
    }
}
