/* SPDX-License-Identifier: MIT */
#ifndef SUF_TUSB_CONFIG_H
#define SUF_TUSB_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

/* -------- Core MCU / OS configuration -------- */
#define CFG_TUSB_MCU              OPT_MCU_MIMXRT1XXX
#define CFG_TUSB_OS               OPT_OS_NONE
#define CFG_TUSB_DEBUG            0

/* Full-Speed (1 ms frame) matches 125/250/500/1000 Hz bInterval = 8/4/2/1 cleanly. */
#define CFG_TUSB_RHPORT0_MODE     (OPT_MODE_DEVICE | OPT_MODE_FULL_SPEED)
#define CFG_TUD_MAX_SPEED         OPT_MODE_FULL_SPEED

/* Place all TinyUSB DMA buffers & QHD/dTD descriptors in OCRAM (0x20200000). */
#define CFG_TUSB_MEM_SECTION      __attribute__((section(".ocram_dma")))
#define CFG_TUD_MEM_SECTION       __attribute__((section(".ocram_dma")))
#define CFG_TUSB_MEM_ALIGN        __attribute__((aligned(32)))

#define CFG_TUD_ENABLED           1
#define CFG_TUD_ENDPOINT0_SIZE    64

/* -------- USB Device Classes -------- */
/* HID 0 = Gamepad (non-XInput profiles), HID 1 (0 in XInput) = SUF Vendor Config (0xF0..0xF7). */
#define CFG_TUD_HID               2
#define CFG_TUD_HID_EP_BUFSIZE    64

#define CFG_TUD_CDC               0
#define CFG_TUD_MSC               0
#define CFG_TUD_MIDI              0
#define CFG_TUD_VENDOR            0

/* No PCM source/sink or validated codec setup. Keep endpoints absent. */
#define CFG_TUD_AUDIO             0

#define SUF_USB_EP_GAMEPAD_OUT    0x01u
#define SUF_USB_EP_GAMEPAD_IN     0x81u
#define SUF_USB_EP_VENDOR_OUT     0x03u
#define SUF_USB_EP_VENDOR_IN      0x83u

#ifdef __cplusplus
}
#endif

#endif /* SUF_TUSB_CONFIG_H */
