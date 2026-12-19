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

/* Full-Speed (1 ms frame) matches 250/500/1000 Hz bInterval = 4/2/1 cleanly. */
#define CFG_TUSB_RHPORT0_MODE     (OPT_MODE_DEVICE | OPT_MODE_FULL_SPEED)
#define CFG_TUD_MAX_SPEED         OPT_MODE_FULL_SPEED

/* Place all TinyUSB DMA buffers & QHD/dTD descriptors in OCRAM (0x20200000). */
#define CFG_TUSB_MEM_SECTION      __attribute__((section(".ocram_dma")))
#define CFG_TUD_MEM_SECTION       __attribute__((section(".ocram_dma")))
#define CFG_TUSB_MEM_ALIGN        __attribute__((aligned(32)))

#define CFG_TUD_ENABLED           1
#define CFG_TUD_ENDPOINT0_SIZE    64

/* -------- USB Device Classes -------- */
/* HID 0 = Gamepad (non-XInput profiles), HID 1 = SUF Vendor Config (0xF0..0xF7). */
#define CFG_TUD_HID               2
#define CFG_TUD_HID_EP_BUFSIZE    64

#define CFG_TUD_CDC               0
#define CFG_TUD_MSC               0
#define CFG_TUD_MIDI              0
#define CFG_TUD_VENDOR            0

/*
 * UAC2 Headset Audio (48 kHz, 16-bit: Speaker stereo ISO OUT EP 0x02,
 * Mic mono ISO IN EP 0x87 — isolated on EP7 per NXP i.MX RT1061 ERR050101).
 * NOTE: TinyUSB 0.17.0 audio_device.c strictly requires AUDIO_INT_PROTOCOL_CODE_V2 (0x20).
 */
#define CFG_TUD_AUDIO             1
#define TUD_AUDIO_PREFER_RING_BUFFER 0

#define SUF_USB_EP_GAMEPAD_OUT    0x01u
#define SUF_USB_EP_GAMEPAD_IN     0x81u
#define SUF_USB_EP_AUDIO_OUT      0x02u /* Speaker ISO OUT */
#define SUF_USB_EP_VENDOR_OUT     0x03u /* SUF Vendor Config HID OUT */
#define SUF_USB_EP_VENDOR_IN      0x83u /* SUF Vendor Config HID IN */
#define SUF_USB_EP_AUDIO_IN       0x87u /* Mic ISO IN (ERR050101 mitigation) */

/* Exact byte length of UAC2 headset descriptor (IAD + AC + Speaker AS + Mic AS). */
#define SUF_UAC2_AC_ENTITIES_LEN  (8u + 17u + 18u + 12u + 17u + 14u + 12u) /* 98 */
#define SUF_UAC2_AS_FUNC_LEN      (9u + 9u + 16u + 6u + 7u + 8u)           /* 55 */
#define SUF_UAC2_HEADSET_DESC_LEN (8u + 9u + 9u + SUF_UAC2_AC_ENTITIES_LEN + (2u * SUF_UAC2_AS_FUNC_LEN)) /* 234 */

#define CFG_TUD_AUDIO_FUNC_1_DESC_LEN         SUF_UAC2_HEADSET_DESC_LEN
#define CFG_TUD_AUDIO_FUNC_1_N_AS_INT         2
#define CFG_TUD_AUDIO_FUNC_1_CTRL_BUF_SZ      64

#define CFG_TUD_AUDIO_ENABLE_EP_OUT           1
#define CFG_TUD_AUDIO_ENABLE_EP_IN            1
#define CFG_TUD_AUDIO_EP_IN_FLOW_CONTROL      0

/* 48 kHz * 2 B * 2 ch / 1000 = 192 B/ms (+1 sample headroom = 196 B). */
#define CFG_TUD_AUDIO_FUNC_1_EP_OUT_SZ_MAX    196
#define CFG_TUD_AUDIO_FUNC_1_EP_OUT_SW_BUF_SZ 512

/* 48 kHz * 2 B * 1 ch / 1000 = 96 B/ms (+1 sample headroom = 98 B). */
#define CFG_TUD_AUDIO_FUNC_1_EP_IN_SZ_MAX     98
#define CFG_TUD_AUDIO_FUNC_1_EP_IN_SW_BUF_SZ  256

#ifdef __cplusplus
}
#endif

#endif /* SUF_TUSB_CONFIG_H */
