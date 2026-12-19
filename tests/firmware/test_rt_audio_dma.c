/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include "../../firmware/hardware/rt_audio_dma.h"

int main(void) {
    uint32_t mux[32]={0}, err=0, erq=0;
    uint8_t disable=255,enable=255,cdne=255;
    suf_rt_tcd_t tcd[32]={0};
    suf_rt_dma_io_t io={mux,&err,&erq,&disable,&enable,&cdne,tcd};
    suf_rt_lane_t tx={0},rx={0};
    suf_rt_block_t done;
    assert(!suf_rt_lane_start(&tx,&io,32,false));
    erq = 4;
    assert(!suf_rt_lane_start(&tx,&io,2,false));
    erq = 0;
    assert(suf_rt_lane_start(&tx,&io,2,false));
    assert(!suf_rt_lane_start(&rx,&io,2,true));
    assert(suf_rt_lane_start(&rx,&io,3,true));
    assert(mux[2]==0x80000014 && mux[3]==0x80000013);
    assert(!suf_rt_lane_submit(&tx,&io,0,0x20000000,48,1));
    assert(!suf_rt_lane_submit(&tx,&io,0,0x2021ffe0,48,1));
    assert(!suf_rt_lane_submit(&tx,&io,0,0x20200001,48,1));
    assert(suf_rt_lane_submit(&tx,&io,0,0x20200000,48,1));
    assert(tcd[2].src==0x20200000 && tcd[2].dst==0x40384020 && tcd[2].citer==96);
    assert(tcd[2].soff==2 && !tcd[2].doff && tcd[2].nbytes==2 && tcd[2].attr==0x101);
    assert(!suf_rt_lane_submit(&tx,&io,0,0x20200100,48,1));
    assert(!suf_rt_lane_submit(&tx,&io,1,0x20200020,48,1));
    assert(suf_rt_lane_submit(&tx,&io,1,0x20200100,48,1));
    assert(!suf_rt_lane_submit(&tx,&io,0,0x20200200,48,1));
    assert(!suf_rt_lane_poll(&tx,&io,1,&done));
    tcd[2].csr|=128;
    assert(suf_rt_lane_poll(&tx,&io,2,&done)==1 && done.slot==0 && done.frames==48);
    assert(tcd[2].src==0x20200100 && enable==2);
    assert(suf_rt_lane_submit(&rx,&io,1,0x20200200,48,UINT32_MAX-1));
    assert(tcd[3].src==0x403840a0 && tcd[3].dst==0x20200200 && tcd[3].citer==48);
    assert(!tcd[3].soff && tcd[3].doff==2 && tcd[3].biter==48);
    assert(!suf_rt_lane_poll(&rx,&io,1,&done));
    assert(suf_rt_lane_poll(&rx,&io,6,&done)<0);
    assert(suf_rt_lane_stop(&rx,&io) && !mux[3] && disable==3);
    err = 4;
    assert(suf_rt_lane_poll(&tx,&io,3,&done)<0);
    tcd[2].csr=64;
    assert(!suf_rt_lane_stop(&tx,&io) && disable==2 && !mux[2]);
    assert(!suf_rt_lane_start(&tx,&io,2,false));
    puts("RT1061 DMA register model: TCD, queue, collisions, timeout, errors passed");
}
