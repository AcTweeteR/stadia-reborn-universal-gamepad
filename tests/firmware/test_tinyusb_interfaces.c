/* SPDX-License-Identifier: MIT */
/* Include the actual private TinyUSB resolver, with no public test hooks. */
#include <assert.h>
#include <stdio.h>
#include "tusb_config.h"
#undef CFG_TUD_MEM_SECTION
#define CFG_TUD_MEM_SECTION
#include "class/audio/audio_device.c"
#include "usb_descriptors.h"
#include "usb_audio.h"
int main(void) {
    uint8_t bytes[CFG_TUD_AUDIO_FUNC_1_DESC_LEN];
    size_t n = suf_usb_audio_append_uac2_desc(bytes, 0, sizeof bytes);
    assert(n == sizeof bytes && bytes[1] == TUSB_DESC_INTERFACE_ASSOCIATION);
    uint8_t id = 255;
    assert(!audiod_verify_itf_exists(2, &id));
    _audiod_fct[0].p_desc = bytes + TUD_AUDIO_DESC_IAD_LEN;
    _audiod_fct[0].desc_length = n;
    for (unsigned i = 0; i <= 255; ++i) {
        id = 255;
        bool found = audiod_verify_itf_exists(i, &id);
        assert(found == (i >= 2 && i <= 4));
        assert(id == (found ? 0 : 255));
    }
    puts("UAC2 interface lookup: 256 IDs passed");
}
