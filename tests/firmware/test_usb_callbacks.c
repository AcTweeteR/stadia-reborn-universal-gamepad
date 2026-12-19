/* SPDX-License-Identifier: MIT */
/* Reuse the codec and DMA simulator. Replace only TinyUSB's endpoint FIFOs. */
#define main standalone_audio_tests
#include "test_audio_integration.c"
#undef main
#include "usb_descriptors.h"
#include "usb_audio.h"
static uint8_t speaker[192], mic[98];
static uint16_t pending, sent;
static bool sof;
bool tud_inited(void) { return true; }
void tud_sof_cb_enable(bool enable) { sof = enable; }
uint16_t tud_audio_n_available(uint8_t id) { assert(id == 0); return pending; }
uint16_t tud_audio_n_read(uint8_t id, void *p, uint16_t n) {
    assert(!id && n == pending);
    memcpy(p, speaker, n);
    pending = 0;
    return n;
}
uint16_t tud_audio_n_write(uint8_t id, const void *p, uint16_t n) {
    assert(!id && n <= sizeof mic);
    memcpy(mic, p, n);
    return sent = n;
}
bool tud_audio_n_clear_ep_out_ff(uint8_t id) { assert(!id); pending = 0; return true; }
bool tud_audio_n_clear_ep_in_ff(uint8_t id) { assert(!id); sent = 0; return true; }
int main(void) {
    harness_t h;
    harness_setup(&h, true);
    uint32_t now = 10;
    plug_jack(&h, SUF_TS3A227E_BIT_DET | SUF_TS3A227E_BIT_MIC, &now);
    suf_audio_runtime_set_volume(&h.rt, 63);
    suf_usb_audio_init(&h.rt);
    tusb_control_request_t req = {.wIndex=3, .wValue=1};
    assert(tud_audio_set_itf_cb(0, &req) && sof);
    req.wIndex = 4;
    assert(tud_audio_set_itf_cb(0, &req));
    assert(tud_audio_tx_done_pre_load_cb(0,0,0x87,1) && sent == 0);
    for (unsigned i=0; i<sizeof speaker; ++i) speaker[i]=(uint8_t)(i+5);
    pending = sizeof speaker;
    assert(tud_audio_rx_done_post_read_cb(0,pending,0,2,1) && !pending);
    suf_audio_runtime_pump_playback(&h.rt,48);
    assert(memcmp(speaker,h.dma_state.last_tx,sizeof speaker)==0);
    assert(suf_audio_runtime_set_mic_muted(&h.rt,false));
    memcpy(h.dma_state.rx_slot_ptr[0],speaker,96);
    suf_audio_runtime_on_dma_rx_done(&h.rt,0,48);
    assert(tud_audio_tx_done_pre_load_cb(0,0,0x87,1));
    assert(sent==96 && memcmp(mic,speaker,96)==0);
    suf_usb_audio_disconnect();
    assert(!sof && !h.rt.dma.rx_running && !h.rt.dma.tx_running);
    assert(tud_audio_tx_done_pre_load_cb(0,0,0x87,1) && !sent);
    h.dma_ops.submit_rx = NULL;
    assert(!suf_sai_edma_start(&h.rt.dma,false,true));
    puts("UAC2 callbacks: playback, mute, capture and disconnect passed");
}
