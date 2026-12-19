/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include "../../firmware/hardware/trng_read.h"
typedef struct { unsigned count, initial, final; } fixture;
static uint32_t read_reg(void *ctx, unsigned offset) {
    fixture *f=ctx;
    unsigned n=f->count++;
    if (!n || n==18) { assert(offset==0); return n ? f->final : f->initial; }
    assert(offset==(n==17 ? 0x40u : 0x40u+4u*(n-1)));
    return 0x04030201u;
}
int main(void) {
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
