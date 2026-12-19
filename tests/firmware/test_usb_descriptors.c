/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include "usb_descriptors.h"

/* Independent short-item parser. Index by main item type and report ID. */
static unsigned bits[12][256];
static unsigned buttons[32], media[8], nbuttons, nmedia;
static void parse(const uint8_t *p, size_t n) {
    unsigned size=0, count=0, id=0, depth=0;
    unsigned page=0;
    nbuttons=nmedia=0;
    memset(bits, 0, sizeof(bits));
    while (n) {
        unsigned key=*p++, len=key&3;
        if (len==3) len=4;
        assert(key!=0xfe && --n>=len);
        unsigned value=0;
        for (unsigned i=0; i<len; ++i) value |= (unsigned)p[i]<<(8*i);
        p+=len;
        n-=len;
        switch (key&0xfc) {
        case 0x04: page=value; break;
        case 0x08:
            if (id==3 && page==9) { assert(nbuttons<32); buttons[nbuttons++]=value; }
            if (id==3 && page==12) { assert(nmedia<8); media[nmedia++]=value; }
            break;
        case 0xa0: ++depth; break;
        case 0xc0: assert(depth); --depth; break;
        case 0x74: size=value; break;
        case 0x94: count=value; break;
        case 0x84: assert(value && value<256); id=value; break;
        case 0x80: case 0x90: case 0xb0:
            assert(depth && id && size && count);
            bits[key>>4][id]+=size*count;
            assert(bits[key>>4][id]<=504);
            break;
        }
    }
    assert(!depth);
}
static void check(unsigned profile, unsigned hz, unsigned jack) {
    bool x=profile==SUF_PROFILE_XINPUT;
    suf_usb_desc_configure(profile,hz,jack,true);
    const uint8_t *dev=tud_descriptor_device_cb(), *cfg=tud_descriptor_configuration_cb(0);
    assert(dev[0]==18 && !dev[16] && !tud_descriptor_string_cb(3,0));
    assert((tud_descriptor_string_cb(0xee,0)!=NULL)==x);
    assert(!tud_descriptor_bos_cb() && !tud_descriptor_configuration_cb(1));
    assert(!suf_usb_desc_audio_exposed() && !CFG_TUD_AUDIO && cfg[4]==2);
    unsigned total=cfg[2]+256u*cfg[3], itfs=0, hid=0, eps=0;
    assert(total==(x?80u:73u));
    bool seen[256]={0};
    for (unsigned i=9; i<total; i+=cfg[i]) {
        const uint8_t *d=cfg+i;
        assert(i+2<=total && d[0]>=2 && i+d[0]<=total);
        if (d[1]==4) {
            assert(d[0]==9 && d[2]==itfs && d[4]==2);
            assert(d[5]==((x && !itfs)?255:3));
            ++itfs;
        } else if (d[1]==5) {
            assert(d[0]==7 && !seen[d[2]] && d[3]==3 && !d[5]);
            seen[d[2]]=true;
            ++eps;
            if (d[2]==0x81) assert(d[6]*hz==1000 && d[4]==(x?32:64));
        } else if (d[1]==0x21 && d[0]==9) {
            parse(tud_hid_descriptor_report_cb(hid++),d[7]+256u*d[8]);
            if (itfs==2) {
                for (int id=240; id<=247; ++id) assert(bits[8][id]==504 && bits[9][id]==504);
                assert(bits[11][240]==504);
            } else if (profile==SUF_PROFILE_STADIA) {
                const unsigned order[]={18,17,20,19,13,12,11,15,14,8,7,5,4,2,1};
                assert(nbuttons==15 && !memcmp(buttons,order,sizeof(order)));
                assert(nmedia==3 && media[0]==233 && media[1]==234 && media[2]==205);
                assert(bits[8][3]==80 && bits[8][4]==8 && bits[9][5]==32);
            } else if (profile==SUF_PROFILE_DS4) {
                assert(bits[8][1]==504 && bits[9][5]==248 && bits[11][2]==0 && bits[11][0x12]==0 && bits[11][0xf2]==0 && bits[11][0xa3]==384);
            } else if (profile==SUF_PROFILE_SWITCH_PRO) {
                assert(bits[8][0x30]==504 && bits[8][0x21]==504 && bits[8][0x81]==504);
                assert(bits[9][0x80]==504 && bits[9][1]==504 && bits[9][0x10]==504);
            } else assert(bits[8][1]==120 && bits[9][2]==32);
        }
    }
    assert(itfs==2 && hid==(x?1u:2u) && !tud_hid_descriptor_report_cb(hid));
    assert(eps==4 && seen[1] && seen[129] && seen[3] && seen[131]);
}
int main(void) {
    unsigned cases=0;
    for (unsigned p=0; p<SUF_PROFILE_COUNT; ++p)
        for (unsigned hz=125; hz<=1000; hz*=2)
            for (unsigned j=0; j<=SUF_JACK_HEADSET_4POLE; ++j) {
                check(p,hz,j);
                ++cases;
            }
    printf("USB descriptor matrix: %u cases passed\n",cases);
}
