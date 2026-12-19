/* SPDX-License-Identifier: MIT */
#ifndef SUF_USB_DESCRIPTORS_H
#define SUF_USB_DESCRIPTORS_H

#include "../core/suf_types.h"
#include "tusb.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SUF_ITF_GAMEPAD     0u
#define SUF_ITF_VENDOR_HID  1u
#define SUF_ITF_AUDIO_CTRL  2u
#define SUF_ITF_AUDIO_SPK   3u
#define SUF_ITF_AUDIO_MIC   4u

/* Vendor requests for MS OS 1.0 (0x20) & MS OS 2.0 (0x21). */
#define SUF_MS_OS_10_VENDOR_CODE 0x20u
#define SUF_MS_OS_20_VENDOR_CODE 0x21u

void suf_usb_desc_configure(
    suf_profile_id_t profile,
    uint16_t poll_rate_hz,
    suf_jack_state_t jack,
    bool usb_audio_enable);

bool suf_usb_desc_is_xinput(void);
bool suf_usb_desc_audio_exposed(void);

const uint8_t *suf_usb_ms_os_10_compat_id(uint16_t *len_out);
const uint8_t *suf_usb_ms_os_20_desc_set(uint16_t *len_out);

#ifdef __cplusplus
}
#endif

#endif /* SUF_USB_DESCRIPTORS_H */
