/* SPDX-License-Identifier: MIT */
#ifndef SUF_USB_DEVICE_H
#define SUF_USB_DEVICE_H

#include "../core/suf_types.h"
#include "../settings/settings.h"
#include "../profiles/profile.h"
#include "../haptics/haptics.h"
#include "../audio/audio_manager.h"
#include "../audio/audio_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    suf_settings_t *settings;
    suf_profile_runtime_t *profile_rt;
    suf_vendor_ctx_t *vendor;
    suf_haptics_ctx_t *haptics;
    suf_audio_manager_t *audio;
    suf_audio_runtime_t *audio_rt;
    suf_led_cue_t last_led_cue;
    uint32_t now_ms;
    uint32_t last_input_ms;
    uint32_t last_bat_report_ms;
    uint8_t last_vendor_resp[SUF_VENDOR_PACKET_SIZE];
    uint8_t switch_resp[64];
    bool switch_pending;
    bool change_pending;
    bool vendor_resp_pending;
    bool reenum_pending;
    uint32_t reenum_until_ms;
} suf_usb_ctx_t;

void suf_usb_init(
    suf_usb_ctx_t *ctx,
    suf_settings_t *settings,
    suf_profile_runtime_t *profile_rt,
    suf_vendor_ctx_t *vendor,
    suf_haptics_ctx_t *haptics,
    suf_audio_manager_t *audio);

void suf_usb_attach_audio_runtime(suf_usb_ctx_t *ctx, suf_audio_runtime_t *audio_rt);
void suf_usb_request_reenum(suf_usb_ctx_t *ctx, uint32_t now_ms);
void suf_usb_task(suf_usb_ctx_t *ctx, uint32_t now_ms);
void suf_usb_send_input(suf_usb_ctx_t *ctx, const suf_input_state_t *state, uint32_t now_ms);

#ifdef __cplusplus
}
#endif

#endif /* SUF_USB_DEVICE_H */
