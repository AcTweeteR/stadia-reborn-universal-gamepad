/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../../firmware/hardware/rt_clock.h"
#include "../../firmware/hardware/rt_pwm.h"

#define LOCK (1u << 31)
static bool on[2];
static void gate(unsigned i, bool enabled) { assert(i < 2); on[i]=enabled; }

int main(void) {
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
