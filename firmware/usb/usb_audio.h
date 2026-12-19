/* SPDX-License-Identifier: MIT */
#ifndef SUF_USB_AUDIO_H
#define SUF_USB_AUDIO_H

#include "../audio/audio_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

/* UAC2 Audio Function descriptor length (IAD + AC + AS OUT w/ FB + AS IN). */
#define SUF_USB_AUDIO_FUNC_DESC_LEN 241u

#define SUF_AUDIO_SPK_IT_ID 0x01u
#define SUF_AUDIO_SPK_FU_ID 0x02u
#define SUF_AUDIO_SPK_OT_ID 0x03u
#define SUF_AUDIO_CLK_ID    0x04u
#define SUF_AUDIO_MIC_IT_ID 0x11u
#define SUF_AUDIO_MIC_FU_ID 0x12u
#define SUF_AUDIO_MIC_OT_ID 0x13u

void suf_usb_audio_init(suf_audio_runtime_t *audio_rt);
void suf_usb_audio_disconnect(void);
void suf_usb_audio_sof_cb(uint32_t frame_count);

/* Appends the UAC2 function descriptor at dst + off if off + len <= cap.
 * Returns off + SUF_USB_AUDIO_FUNC_DESC_LEN on success, or off on failure. */
size_t suf_usb_audio_append_uac2_desc(uint8_t *dst, size_t off, size_t cap);

#ifdef __cplusplus
}
#endif

#endif /* SUF_USB_AUDIO_H */
