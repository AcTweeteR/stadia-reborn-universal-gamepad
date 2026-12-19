/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../../firmware/hardware/rt_clock.h"
#include "../../firmware/hardware/rt_pwm.h"

#define LOCK (1u << 31)
static bool on[2];
static void gate(unsigned i, bool enabled) { assert(i < 2); on[i]=enabled; }

#include "../../firmware/hardware/rt_sai_clock.h"
static uint32_t pll;
static bool can_lock;
static void wait_pll(void) { if (can_lock) pll |= LOCK; }

static void audio_pll(void) {
    uint32_t n=1,d=2,m=0x808001,mux=0x10000,div=0x80000,gpr=0x80,cg=0x20;
    suf_sai_clock_io_t io={ &pll,&n,&d,&m,&mux,&div,&gpr,&cg,wait_pll };
    pll = 0x1000;
    assert(!suf_sai_clock_prepare(&io));
    assert(n==1 && d==2 && pll==0x1000 && m==0x808001 && cg==0x20);
    can_lock=true;
    pll=LOCK|0x2020;
    assert(!suf_sai_clock_prepare(&io) && n==1 && d==2);
    pll=0x1000;
    assert(suf_sai_clock_prepare(&io) && suf_sai_clock_valid(&io));
    assert(n==96 && d==125 && m==1 && gpr==0x80080);
    assert(mux==0x10800 && div==0x801c7 && cg==0xc0020);
    uint64_t root=24000000ull*((pll&127u)*d+n)/d;
    assert(root/8/8==12288000 && root/8/8/256==48000);
    assert(suf_sai_clock_prepare(&io));
    pll &= ~LOCK;
    assert(!suf_sai_clock_valid(&io));
    puts("SAI PLL timeout rollback, source conflict, 48 kHz and lock loss passed");
}

int main(void) {
    audio_pll();
    suf_rt_clock_regs_t r = {.sys=LOCK|1u, .cbcdr=3u << 8};
    suf_rt_clocks_t c;
    assert(suf_rt_clock_decode(&r,&c) && c.core==528000000 && c.ipg==132000000);
    r.cbcmr = 1u << 18;
    r.pfd = 24u << 16;
    assert(suf_rt_clock_decode(&r,&c) && c.core==396000000);
    r.pfd |= 128u << 16;
    assert(!suf_rt_clock_decode(&r,&c) && !c.core);
    r.cbcmr = 2u << 18;
    assert(!suf_rt_clock_decode(&r,&c));
    r.pfd=24;
    r.num=1;
    assert(!suf_rt_clock_decode(&r,&c));
    r.denom=2;
    assert(suf_rt_clock_decode(&r,&c) && c.core==405000000);
    r.cbcmr = 3u << 18;
    r.arm = LOCK | 100u;
    r.cacrr = 1u;
    assert(suf_rt_clock_decode(&r,&c) && c.core==600000000 && c.ipg==150000000);
    r.arm &= ~LOCK;
    assert(!suf_rt_clock_decode(&r,&c));
    r.cbcdr=1u<<25;
    r.cbcmr=1u<<12;
    assert(suf_rt_clock_decode(&r,&c) && c.core==24000000);
    r.cbcmr=0;
    r.usb=LOCK;
    assert(suf_rt_clock_decode(&r,&c) && c.core==480000000);
    r.usb=0x14000;
    assert(!suf_rt_clock_decode(&r,&c));
    r.cbcmr=3u<<12;
    assert(!suf_rt_clock_decode(&r,&c));

    uint16_t regs[256]={0};
    suf_pwm_t p={0};
    regs[0x180/2]=0x100;
    regs[0x188/2]=0x100;
    regs[(0xc0+0x2e)/2]=0xabcd;
    assert(suf_pwm_init(&p,regs,gate,132000000));
    assert(!on[0] && !on[1] && p.period==550);
    assert(regs[(0xc0+0x2e)/2]==0xabcd);
    assert(suf_pwm_apply(&p,1000,0,20));
    assert(on[0] && !on[1] && regs[0x180/2]==0x500);
    assert(regs[(0xc0+0x16)/2]==495);
    assert(suf_pwm_apply(&p,0,500,UINT32_MAX-19));
    assert(!on[0] && on[1] && regs[0x180/2]==0x900);
    suf_pwm_watchdog(&p,29);
    assert(on[1]);
    suf_pwm_watchdog(&p,30);
    assert(p.failed && !on[1] && regs[0x180/2]==0x100 && regs[0x188/2]==0x100);
    assert(!suf_pwm_apply(&p,10,20,30));
    for (unsigned i=0; i<6; i++) {
        memset(regs,0,sizeof(regs));
        p = (suf_pwm_t){0};
        if (i==0) regs[0x180/2]=0x40;
        if (i==1) regs[0x182/2]=0x400;
        if (i==2) regs[0x18e/2]=1;
        if (i<=2) {
            assert(!suf_pwm_init(&p,regs,gate,132000000));
            assert(!on[0] && !on[1]);
            continue;
        }
        assert(suf_pwm_init(&p,regs,gate,132000000));
        assert(suf_pwm_apply(&p,500,500,10));
        if (i==3) {
            regs[0x18e/2]=0x100;
            suf_pwm_watchdog(&p,11);
            assert(regs[0x18e/2]==0x100);
        } else if (i==4) {
            regs[(0xc0+0x2c)/2]=0;
            assert(!suf_pwm_apply(&p,1,1,11));
        } else assert(!suf_pwm_apply(&p,1001,1,11));
        assert(p.failed && !on[0] && !on[1]);
    }
    puts("RT1061 clock selection, PWM ownership, duty, faults and watchdog passed");
}
