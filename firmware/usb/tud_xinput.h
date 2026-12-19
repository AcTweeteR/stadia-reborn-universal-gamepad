/* SPDX-License-Identifier: MIT */
#ifndef SUF_TUD_XINPUT_H
#define SUF_TUD_XINPUT_H

#include "tusb.h"
#include "device/usbd_pvt.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SUF_XINPUT_CLASS       0xFFu
#define SUF_XINPUT_SUBCLASS    0x5Du
#define SUF_XINPUT_PROTOCOL    0x01u
#define SUF_XINPUT_EP_BUFSIZE  32u

/* Clean MIT TinyUSB class driver for XInput (no LGPL libxsm3). */
extern const usbd_class_driver_t suf_xinput_driver;

bool tud_xinput_ready(void);
bool tud_xinput_send_report(const uint8_t *report, uint16_t len);

/* Application callback invoked on incoming XInput OUT packets (rumble/LED). */
void tud_xinput_rx_cb(const uint8_t *data, uint16_t len);

#ifdef __cplusplus
}
#endif

#endif /* SUF_TUD_XINPUT_H */
