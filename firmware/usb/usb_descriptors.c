/* SPDX-License-Identifier: MIT */
#include "usb_descriptors.h"
#include "tud_xinput.h"
#if CFG_TUD_AUDIO
#include "usb_audio.h"
#endif

/* Experimental IDs only. Allocation and redistribution rights unverified. */
static const struct {
    uint16_t vid;
    uint16_t pid;
    const char *product;
} k_profile_usb[SUF_PROFILE_COUNT] = {
    [SUF_PROFILE_XINPUT]        = { 0x045Eu, 0x02F0u, "Xbox Controller" },
    [SUF_PROFILE_UNIVERSAL_HID] = { 0x1209u, 0x945Fu, "SUF Universal Gamepad" },
    [SUF_PROFILE_STADIA]        = { 0x18D1u, 0x9400u, "Stadia Controller rev. A" },
    [SUF_PROFILE_SWITCH_PRO]    = { 0x057Eu, 0x2009u, "Pro Controller" },
    [SUF_PROFILE_DS4]           = { 0x054Cu, 0x09CCu, "Wireless Controller" },
};

/* -------- HID Report Descriptors -------- */
static const uint8_t k_rdesc_universal_hid[] = {
    0x05, 0x01, 0x09, 0x05, 0xA1, 0x01,
    0x85, 0x01, /* Report ID 1: Input (16 bytes total) */
    0x05, 0x09, 0x19, 0x01, 0x29, 0x11, 0x15, 0x00, 0x25, 0x01,
    0x75, 0x01, 0x95, 0x11, 0x81, 0x02, /* 17 buttons */
    0x75, 0x07, 0x95, 0x01, 0x81, 0x03, /* 7 pad bits */
    0x05, 0x01, 0x09, 0x39, 0x15, 0x00, 0x25, 0x07, 0x46, 0x3B, 0x01,
    0x75, 0x08, 0x95, 0x01, 0x81, 0x42, /* Hat */
    0x09, 0x30, 0x09, 0x31, 0x09, 0x32, 0x09, 0x35,
    0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x04, 0x81, 0x02, /* LX,LY,RX,RY */
    0x05, 0x02, 0x09, 0xC5, 0x09, 0xC4,
    0x15, 0x00, 0x27, 0xFF, 0xFF, 0x00, 0x00, 0x75, 0x10, 0x95, 0x02, 0x81, 0x02, /* LT,RT u16 */
    0x06, 0x00, 0xFF, 0x09, 0x20, 0x09, 0x21, 0x09, 0x22,
    0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x03, 0x81, 0x02, /* Battery/BT/Reserved */
    0x85, 0x02, /* Report ID 2: Rumble Output (5 bytes total) */
    0x09, 0x23, 0x15, 0x00, 0x27, 0xFF, 0xFF, 0x00, 0x00,
    0x75, 0x10, 0x95, 0x02, 0x91, 0x02,
    0xC0
};

static const uint8_t k_rdesc_stadia[] = {
    0x05, 0x01, 0x09, 0x05, 0xA1, 0x01,
    /* Report 3 follows the USB gamepad's wire order. Button usages are sparse. */
    0x85, 0x03, 0x09, 0x39, 0x15, 0, 0x25, 7, 0x46, 0x3B, 1, 0x65, 0x14,
    0x75, 4, 0x95, 1, 0x81, 0x42, 0x45, 0, 0x65, 0, 0x81, 0x03,
    0x05, 9, 0x25, 1, 0x75, 1, 0x95, 15,
    0x09, 18, 0x09, 17, 0x09, 20, 0x09, 19, 0x09, 13, 0x09, 12, 0x09, 11,
    0x09, 15, 0x09, 14, 0x09, 8, 0x09, 7, 0x09, 5, 0x09, 4, 0x09, 2, 0x09, 1,
    0x81, 2, 0x95, 1, 0x81, 3,
    0x05, 1, 0x15, 1, 0x26, 0xFF, 0, 0x75, 8, 0x95, 2,
    0x09, 1, 0xA1, 0, 0x09, 0x30, 0x09, 0x31, 0x81, 2, 0xC0,
    0x09, 1, 0xA1, 0, 0x09, 0x32, 0x09, 0x35, 0x81, 2, 0xC0,
    0x05, 2, 0x15, 0, 0x09, 0xC5, 0x09, 0xC4, 0x81, 2,
    0x05, 0x0C, 0x25, 1, 0x75, 1, 0x95, 3, 0x09, 0xE9, 0x09, 0xEA, 0x09, 0xCD,
    0x81, 2, 0x95, 5, 0x81, 3, 0x26, 0xFF, 0,
    0x85, 0x04, /* Report ID 4: Battery (2 bytes total) */
    0x06, 0x00, 0xFF, 0x09, 0x01, 0x75, 0x08, 0x95, 0x01, 0x81, 0x02,
    0x85, 0x05, /* Report ID 5: hid-google-stadiaff Rumble Output (5 bytes total) */
    0x06, 0x00, 0xFF, 0x09, 0x02, 0x15, 0x00, 0x27, 0xFF, 0xFF, 0x00, 0x00,
    0x75, 0x10, 0x95, 0x02, 0x91, 0x02,
    0xC0
};

/* Lengths exclude the report ID. Switch payloads require a profile-aware host. */
static const uint8_t k_rdesc_switch[] = {
    0x05, 0x01, 0x09, 0x05, 0xA1, 0x01, 0x06, 0x00, 0xFF,
    0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x3F,
    0x85, 0x30, 0x09, 0x30, 0x81, 0x02,
    0x85, 0x21, 0x09, 0x21, 0x81, 0x02,
    0x85, 0x81, 0x09, 0x81, 0x81, 0x02,
    0x85, 0x80, 0x09, 0x80, 0x91, 0x02,
    0x85, 0x01, 0x09, 0x01, 0x91, 0x02,
    0x85, 0x10, 0x09, 0x10, 0x91, 0x02, 0xC0
};

static const uint8_t k_rdesc_ds4[] = {
    0x05, 0x01, 0x09, 0x05, 0xA1, 0x01, 0x85, 0x01,
    0x09, 0x30, 0x09, 0x31, 0x09, 0x32, 0x09, 0x35,
    0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x04, 0x81, 0x02,
    0x09, 0x39, 0x25, 0x07, 0x75, 0x04, 0x95, 0x01, 0x81, 0x42,
    0x05, 0x09, 0x19, 0x01, 0x29, 0x0E, 0x25, 0x01, 0x75, 0x01, 0x95, 0x0E, 0x81, 0x02,
    0x75, 0x06, 0x95, 0x01, 0x81, 0x03,
    0x05, 0x01, 0x09, 0x33, 0x09, 0x34, 0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x02, 0x81, 0x02,
    0x06, 0x00, 0xFF, 0x09, 0x01, 0x95, 0x36, 0x81, 0x02,
    0x85, 0x05, 0x09, 0x05, 0x95, 0x1F, 0x91, 0x02,
    0x85, 0xA3, 0x09, 0xA3, 0x95, 0x30, 0xB1, 0x02, 0xC0
};

static const uint8_t k_rdesc_suf_vendor[] = {
    0x06, 0x53, 0xFF, 0x09, 0x01, 0xA1, 0x01,
    0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x3F,
    /* Report IDs 0xF0..0xF9 (64 bytes incl. ID) */
    0x85, 0xF0, 0x09, 0xF0, 0x81, 0x02, 0x09, 0xF0, 0x91, 0x02, 0x09, 0xF0, 0xB1, 0x02,
    0x85, 0xF1, 0x09, 0xF1, 0x81, 0x02, 0x09, 0xF1, 0x91, 0x02,
    0x85, 0xF2, 0x09, 0xF2, 0x81, 0x02, 0x09, 0xF2, 0x91, 0x02,
    0x85, 0xF3, 0x09, 0xF3, 0x81, 0x02, 0x09, 0xF3, 0x91, 0x02,
    0x85, 0xF4, 0x09, 0xF4, 0x81, 0x02, 0x09, 0xF4, 0x91, 0x02,
    0x85, 0xF5, 0x09, 0xF5, 0x81, 0x02, 0x09, 0xF5, 0x91, 0x02,
    0x85, 0xF6, 0x09, 0xF6, 0x81, 0x02, 0x09, 0xF6, 0x91, 0x02,
    0x85, 0xF7, 0x09, 0xF7, 0x81, 0x02, 0x09, 0xF7, 0x91, 0x02,
    0x85, 0xF8, 0x09, 0xF8, 0x81, 0x02, 0x09, 0xF8, 0x91, 0x02,
    0x85, 0xF9, 0x09, 0xF9, 0x81, 0x02, 0x09, 0xF9, 0x91, 0x02,
    0x85, 0xFA, 0x09, 0xFA, 0x81, 0x02, 0x09, 0xFA, 0x91, 0x02,
    0x85, 0xFB, 0x09, 0xFB, 0x81, 0x02, 0x09, 0xFB, 0x91, 0x02,
    0xC0
};

/* -------- Runtime Descriptor State -------- */
static suf_profile_id_t g_profile = SUF_PROFILE_UNIVERSAL_HID;
static uint16_t g_poll_hz = 1000u;


static tusb_desc_device_t g_dev_desc;
static uint8_t g_cfg_buf[512];
static uint16_t g_cfg_len = 0u;
static bool g_audio_exposed = false;

static const uint8_t *gamepad_rdesc(uint16_t *len_out) {
    switch (g_profile) {
    case SUF_PROFILE_STADIA:
        *len_out = (uint16_t)sizeof(k_rdesc_stadia);
        return k_rdesc_stadia;
    case SUF_PROFILE_SWITCH_PRO:
        *len_out = (uint16_t)sizeof(k_rdesc_switch);
        return k_rdesc_switch;
    case SUF_PROFILE_DS4:
        *len_out = (uint16_t)sizeof(k_rdesc_ds4);
        return k_rdesc_ds4;
    default:
        *len_out = (uint16_t)sizeof(k_rdesc_universal_hid);
        return k_rdesc_universal_hid;
    }
}

/* MS OS 1.0 Extended Compat ID (XUSB10 for XInput only). */
static const uint8_t k_ms_os_10_xusb[40] = {
    0x28, 0x00, 0x00, 0x00, 0x00, 0x01, 0x04, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x01, 'X', 'U', 'S', 'B', '1', '0', 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

uint8_t suf_usb_interval_ms(uint16_t hz) {
    if (hz <= 125u) return 8u;
    if (hz <= 250u) return 4u;
    if (hz <= 500u) return 2u;
    return 1u;
}

static size_t append_bytes(uint8_t *dst, size_t off, const void *src, size_t n) {
    if (off + n <= sizeof(g_cfg_buf)) {
        memcpy(dst + off, src, n);
    }
    return off + n;
}

void suf_usb_desc_configure(
    suf_profile_id_t profile,
    uint16_t poll_rate_hz,
    suf_jack_state_t jack,
    bool usb_audio_enable) {
    if ((unsigned)profile >= SUF_PROFILE_COUNT) {
        profile = SUF_PROFILE_UNIVERSAL_HID;
    }
    g_profile = profile;
    g_poll_hz = poll_rate_hz;
    g_audio_exposed = false;

    uint8_t interval = suf_usb_interval_ms(poll_rate_hz);
    uint8_t num_itfs = 2u;
    size_t off = TUD_CONFIG_DESC_LEN;

    if (profile == SUF_PROFILE_XINPUT) {
        const uint8_t xinput_itf[] = {
            9u, TUSB_DESC_INTERFACE, SUF_ITF_GAMEPAD, 0u, 2u,
            SUF_XINPUT_CLASS, SUF_XINPUT_SUBCLASS, SUF_XINPUT_PROTOCOL, 0u,
            /* Standard 16-byte XInput vendor descriptor (type 0x21). */
            16u, 0x21u, 0x10u, 0x01u, 0x01u, 0x24u, SUF_USB_EP_GAMEPAD_IN, 0x14u,
            0x03u, 0x00u, 0x03u, 0x13u, SUF_USB_EP_GAMEPAD_OUT, 0x00u, 0x03u, 0x00u,
            7u, TUSB_DESC_ENDPOINT, SUF_USB_EP_GAMEPAD_IN, TUSB_XFER_INTERRUPT,
            U16_TO_U8S_LE(32u), interval,
            7u, TUSB_DESC_ENDPOINT, SUF_USB_EP_GAMEPAD_OUT, TUSB_XFER_INTERRUPT,
            U16_TO_U8S_LE(32u), 8u
        };
        off = append_bytes(g_cfg_buf, off, xinput_itf, sizeof(xinput_itf));
    } else {
        uint16_t rdesc_len = 0u;
        (void)gamepad_rdesc(&rdesc_len);
        const uint8_t hid_itf[] = {
            TUD_HID_INOUT_DESCRIPTOR(SUF_ITF_GAMEPAD, 0u, HID_ITF_PROTOCOL_NONE,
                                     rdesc_len, SUF_USB_EP_GAMEPAD_OUT,
                                     SUF_USB_EP_GAMEPAD_IN, 64u, interval)
        };
        off = append_bytes(g_cfg_buf, off, hid_itf, sizeof(hid_itf));
    }

    const uint8_t vendor_itf[] = {
        TUD_HID_INOUT_DESCRIPTOR(SUF_ITF_VENDOR_HID, 0u, HID_ITF_PROTOCOL_NONE,
                                 sizeof(k_rdesc_suf_vendor), SUF_USB_EP_VENDOR_OUT,
                                 SUF_USB_EP_VENDOR_IN, 64u, 4u)
    };
    off = append_bytes(g_cfg_buf, off, vendor_itf, sizeof(vendor_itf));

#if CFG_TUD_AUDIO
    if (usb_audio_enable && jack != SUF_JACK_NONE) {
        size_t next_off = suf_usb_audio_append_uac2_desc(g_cfg_buf, off, sizeof(g_cfg_buf));
        if (next_off == off + SUF_USB_AUDIO_FUNC_DESC_LEN && next_off <= sizeof(g_cfg_buf)) {
            off = next_off;
            num_itfs = 5u;
            g_audio_exposed = true;
        }
    }
#else
    (void)usb_audio_enable;
    (void)jack;
#endif

    g_dev_desc = (tusb_desc_device_t){
        .bLength            = sizeof(tusb_desc_device_t),
        .bDescriptorType    = TUSB_DESC_DEVICE,
        .bcdUSB             = 0x0200u,
        .bDeviceClass       = g_audio_exposed ? TUSB_CLASS_MISC : 0u,
        .bDeviceSubClass    = g_audio_exposed ? MISC_SUBCLASS_COMMON : 0u,
        .bDeviceProtocol    = g_audio_exposed ? MISC_PROTOCOL_IAD : 0u,
        .bMaxPacketSize0    = CFG_TUD_ENDPOINT0_SIZE,
        .idVendor           = k_profile_usb[profile].vid,
        .idProduct          = k_profile_usb[profile].pid,
        .bcdDevice          = (uint16_t)((SUF_FW_VERSION_MAJOR << 8) | SUF_FW_VERSION_MINOR),
        .iManufacturer      = 1u,
        .iProduct           = 2u,
        .iSerialNumber      = 0u,
        .bNumConfigurations = 1u
    };

    const uint8_t cfg_hdr[] = {
        TUD_CONFIG_DESCRIPTOR(1u, num_itfs, 0u, (uint16_t)off, 0u, 500u)
    };
    memcpy(g_cfg_buf, cfg_hdr, sizeof(cfg_hdr));
    g_cfg_len = (uint16_t)off;
}

bool suf_usb_desc_is_xinput(void) {
    return g_profile == SUF_PROFILE_XINPUT;
}

bool suf_usb_desc_audio_exposed(void) {
    return g_audio_exposed;
}

const uint8_t *suf_usb_ms_os_10_compat_id(uint16_t *len_out) {
    *len_out = (uint16_t)sizeof(k_ms_os_10_xusb);
    return k_ms_os_10_xusb;
}

uint8_t suf_usb_vendor_instance(void) {
    /* TinyUSB numbers only HID functions, not USB interface numbers. */
    return suf_usb_desc_is_xinput() ? 0u : 1u;
}

/* -------- TinyUSB Descriptor Callbacks -------- */
const uint8_t *tud_descriptor_device_cb(void) {
    if (g_cfg_len == 0u) {
        suf_usb_desc_configure(g_profile, g_poll_hz, SUF_JACK_NONE, false);
    }
    return (const uint8_t *)&g_dev_desc;
}

const uint8_t *tud_descriptor_configuration_cb(uint8_t index) {
    return index == 0u ? g_cfg_buf : NULL;
}

const uint8_t *tud_descriptor_bos_cb(void) {
    return NULL;
}

const uint8_t *tud_hid_descriptor_report_cb(uint8_t instance) {
    uint16_t len = 0u;
    if (instance == suf_usb_vendor_instance()) {
        return k_rdesc_suf_vendor;
    }
    return instance == 0u ? gamepad_rdesc(&len) : NULL;
}

static uint16_t g_str_desc[32];

const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    (void)langid;
    const char *str = NULL;
    if (index == 0u) {
        g_str_desc[0] = (uint16_t)((TUSB_DESC_STRING << 8) | 4u);
        g_str_desc[1] = 0x0409u;
        return g_str_desc;
    }
    if (index == 0xEEu && suf_usb_desc_is_xinput()) {
        /* Microsoft OS 1.0 String Descriptor ("MSFT100" + vendor code 0x20). */
        static const uint16_t k_msft[] = {
            (uint16_t)((TUSB_DESC_STRING << 8) | 18u),
            'M', 'S', 'F', 'T', '1', '0', '0', SUF_MS_OS_10_VENDOR_CODE
        };
        return k_msft;
    }
    switch (index) {
    case 1u: str = "SUF Project"; break;
    case 2u: str = k_profile_usb[g_profile].product; break;
    default: return NULL;
    }
    size_t len = 0u;
    while (str[len] != '\0' && len < 31u) {
        g_str_desc[1u + len] = (uint16_t)(uint8_t)str[len];
        len++;
    }
    g_str_desc[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (uint16_t)(2u * len + 2u));
    return g_str_desc;
}
