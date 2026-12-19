/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include "../../firmware/hardware/trng_init.h"
typedef struct { unsigned count, initial, final; } fixture;
static uint32_t read_reg(void *ctx, unsigned offset) {
    fixture *f=ctx;
    unsigned n=f->count++;
    if (!n || n==18) { assert(offset==0); return n ? f->final : f->initial; }
    assert(offset==(n==17 ? 0x40u : 0x40u+4u*(n-1)));
    return 0x04030201u;
}
static unsigned regs[41], writes;
static bool reject;
static uint32_t load(void *ctx, unsigned offset) {
    (void)ctx;
    return regs[offset/4];
}
static void store(void *ctx, unsigned offset, uint32_t word) {
    (void)ctx;
    assert(offset < 0x3c && !(offset%4));
    writes++;
    if (!reject) regs[offset/4] = offset ? word : word & ~0x1040u;
}
int main(void) {
    regs[40]=2;
    assert(!suf_trng_configure(load, store, NULL) && writes == 0);
    regs[40]=0;
    reject=true;
    assert(!suf_trng_configure(load, store, NULL) && writes == 1);
    reject=false;
    assert(suf_trng_configure(load, store, NULL));
    const unsigned oracle[]={1,0x10020,0x23a,0x640,0xc800200,0x3f,0x640,0x7530,
        0x7a013d,0x50006b,0x37003e,0x270027,0x1a001a,0x120012,0x110011};
    for (unsigned i=0; i<15; ++i) assert(regs[i]==oracle[i]);
    uint8_t data[65]={0};
    fixture f={0,0x400,0};
    assert(suf_trng_take(read_reg,&f,data,17) && f.count==19);
    for(unsigned i=0;i<17;i++) assert(data[i]==1+i%4);
    f=(fixture){0,0x400,0x1000};
    assert(!suf_trng_take(read_reg,&f,data,17));
    for(unsigned i=0;i<17;i++) assert(!data[i]);
    unsigned bad[]={0,0x10400,0x1400,0xc00,0x500};
    for(unsigned i=0;i<sizeof bad/sizeof *bad;i++) {
        f=(fixture){0,bad[i],0};
        assert(!suf_trng_take(read_reg,&f,data,16) && f.count==1);
    }
    assert(!suf_trng_take(read_reg,&f,data,65));
    puts("TRNG register simulation passed");
}
