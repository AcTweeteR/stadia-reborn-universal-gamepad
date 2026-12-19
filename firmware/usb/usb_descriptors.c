/* SPDX-License-Identifier: MIT */
#include "usb_descriptors.h"
#include "tud_xinput.h"

/* Verified VID:PID matrix for all 5 USB profiles. */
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
    0x75, 0x08, 0x95, 0x03, 0x81, 0x02, /* Battery/BT/Reserved */
    0x85, 0x02, /* Report ID 2: Rumble Output (5 bytes total) */
    0x09, 0x23, 0x15, 0x00, 0x27, 0xFF, 0xFF, 0x00, 0x00,
    0x75, 0x10, 0x95, 0x02, 0x91, 0x02,
    0xC0
};

static const uint8_t k_rdesc_stadia[] = {
    0x05, 0x01, 0x09, 0x05, 0xA1, 0x01,
    0x85, 0x03, /* Report ID 3: Input (10 bytes total) */
    0x09, 0x39, 0x15, 0x00, 0x25, 0x07, 0x75, 0x08, 0x95, 0x01, 0x81, 0x42,
    0x05, 0x09, 0x19, 0x01, 0x29, 0x0F, 0x15, 0x00, 0x25, 0x01,
    0x75, 0x01, 0x95, 0x0F, 0x81, 0x02,
    0x75, 0x01, 0x95, 0x01, 0x81, 0x03,
    0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x09, 0x32, 0x09, 0x35,
    0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x04, 0x81, 0x02,
    0x05, 0x02, 0x09, 0xC5, 0x09, 0xC4, 0x75, 0x08, 0x95, 0x02, 0x81, 0x02,
    0x85, 0x04, /* Report ID 4: Battery (2 bytes total) */
    0x06, 0x00, 0xFF, 0x09, 0x01, 0x75, 0x08, 0x95, 0x01, 0x81, 0x02,
    0x85, 0x05, /* Report ID 5: hid-google-stadiaff Rumble Output (5 bytes total) */
    0x06, 0x00, 0xFF, 0x09, 0x02, 0x15, 0x00, 0x27, 0xFF, 0xFF, 0x00, 0x00,
    0x75, 0x10, 0x95, 0x02, 0x91, 0x02,
    0xC0
};

static const uint8_t k_rdesc_raw64_vendor[] = {
    0x06, 0x00, 0xFF, 0x09, 0x01, 0xA1, 0x01,
    0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x40,
    0x09, 0x02, 0x81, 0x02, /* 64-byte IN */
    0x09, 0x03, 0x91, 0x02, /* 64-byte OUT */
    0xC0
};

static const uint8_t k_rdesc_suf_vendor[] = {
    0x06, 0x53, 0xFF, 0x09, 0x01, 0xA1, 0x01,
    0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x3F,
    /* Report IDs 0xF0..0xF7 (64 bytes incl. ID) */
    0x85, 0xF0, 0x09, 0xF0, 0x81, 0x02, 0x09, 0xF0, 0x91, 0x02, 0x09, 0xF0, 0xB1, 0x02,
    0x85, 0xF1, 0x09, 0xF1, 0x81, 0x02, 0x09, 0xF1, 0x91, 0x02,
    0x85, 0xF2, 0x09, 0xF2, 0x81, 0x02, 0x09, 0xF2, 0x91, 0x02,
    0x85, 0xF3, 0x09, 0xF3, 0x81, 0x02, 0x09, 0xF3, 0x91, 0x02,
    0x85, 0xF4, 0x09, 0xF4, 0x81, 0x02, 0x09, 0xF4, 0x91, 0x02,
    0x85, 0xF5, 0x09, 0xF5, 0x81, 0x02, 0x09, 0xF5, 0x91, 0x02,
    0x85, 0xF6, 0x09, 0xF6, 0x91, 0x02,
    0x85, 0xF7, 0x09, 0xF7, 0x91, 0x02,
    0xC0
};

/* -------- Runtime Descriptor State -------- */
static suf_profile_id_t g_profile = SUF_PROFILE_UNIVERSAL_HID;
static uint16_t g_poll_hz = 1000u;
static bool g_audio_exposed = false;

static tusb_desc_device_t g_dev_desc;
static uint8_t g_cfg_buf[384];
static uint16_t g_cfg_len = 0u;

static const uint8_t *gamepad_rdesc(uint16_t *len_out) {
    switch (g_profile) {
    case SUF_PROFILE_STADIA:
        *len_out = (uint16_t)sizeof(k_rdesc_stadia);
        return k_rdesc_stadia;
    case SUF_PROFILE_SWITCH_PRO:
    case SUF_PROFILE_DS4:
        *len_out = (uint16_t)sizeof(k_rdesc_raw64_vendor);
        return k_rdesc_raw64_vendor;
    default:
        *len_out = (uint16_t)sizeof(k_rdesc_universal_hid);
        return k_rdesc_universal_hid;
    }
}

/* UAC2 Headset Descriptor (234 bytes == CFG_TUD_AUDIO_FUNC_1_DESC_LEN). */
static const uint8_t k_uac2_headset_desc[] = {
    TUD_AUDIO_DESC_IAD(SUF_ITF_AUDIO_CTRL, 0x03u, 0x00u),
    TUD_AUDIO_DESC_STD_AC(SUF_ITF_AUDIO_CTRL, 0x00u, 0x00u),
    TUD_AUDIO_DESC_CS_AC(0x0200u, AUDIO_FUNC_HEADSET, SUF_UAC2_AC_ENTITIES_LEN, 0x00u),
    TUD_AUDIO_DESC_CLK_SRC(0x04u, AUDIO_CLOCK_SOURCE_ATT_INT_FIX_CLK,
                           (AUDIO_CTRL_R << AUDIO_CLOCK_SOURCE_CTRL_CLK_FRQ_POS), 0x00u, 0x00u),
    /* Speaker path: USB IN (0x01) -> Feature Unit (0x02) -> Headphones OUT (0x03) */
    TUD_AUDIO_DESC_INPUT_TERM(0x01u, AUDIO_TERM_TYPE_USB_STREAMING, 0x00u, 0x04u,
                              0x02u, AUDIO_CHANNEL_CONFIG_FRONT_LEFT | AUDIO_CHANNEL_CONFIG_FRONT_RIGHT,
                              0x00u, 0x0000u, 0x00u),
    TUD_AUDIO_DESC_FEATURE_UNIT_TWO_CHANNEL(0x02u, 0x01u,
        (AUDIO_CTRL_RW << AUDIO_FEATURE_UNIT_CTRL_MUTE_POS) | (AUDIO_CTRL_RW << AUDIO_FEATURE_UNIT_CTRL_VOLUME_POS),
        (AUDIO_CTRL_RW << AUDIO_FEATURE_UNIT_CTRL_MUTE_POS) | (AUDIO_CTRL_RW << AUDIO_FEATURE_UNIT_CTRL_VOLUME_POS),
        (AUDIO_CTRL_RW << AUDIO_FEATURE_UNIT_CTRL_MUTE_POS) | (AUDIO_CTRL_RW << AUDIO_FEATURE_UNIT_CTRL_VOLUME_POS),
        0x00u),
    TUD_AUDIO_DESC_OUTPUT_TERM(0x03u, AUDIO_TERM_TYPE_OUT_HEADPHONES, 0x00u, 0x02u, 0x04u, 0x0000u, 0x00u),
    /* Mic path: Headset Mic IN (0x11) -> Feature Unit (0x12) -> USB OUT (0x13) */
    TUD_AUDIO_DESC_INPUT_TERM(0x11u, AUDIO_TERM_TYPE_IN_GENERIC_MIC, 0x00u, 0x04u,
                              0x01u, AUDIO_CHANNEL_CONFIG_FRONT_LEFT, 0x00u, 0x0000u, 0x00u),
    TUD_AUDIO_DESC_FEATURE_UNIT_ONE_CHANNEL(0x12u, 0x11u,
        (AUDIO_CTRL_RW << AUDIO_FEATURE_UNIT_CTRL_MUTE_POS), 0x00u, 0x00u),
    TUD_AUDIO_DESC_OUTPUT_TERM(0x13u, AUDIO_TERM_TYPE_USB_STREAMING, 0x00u, 0x12u, 0x04u, 0x0000u, 0x00u),
    /* AS1: Speaker Stereo 48 kHz 16-bit ISO OUT on EP 0x02 */
    TUD_AUDIO_DESC_STD_AS_INT(SUF_ITF_AUDIO_SPK, 0x00u, 0x00u, 0x00u),
    TUD_AUDIO_DESC_STD_AS_INT(SUF_ITF_AUDIO_SPK, 0x01u, 0x01u, 0x00u),
    TUD_AUDIO_DESC_CS_AS_INT(0x01u, AUDIO_CTRL_NONE, AUDIO_FORMAT_TYPE_I, AUDIO_DATA_FORMAT_TYPE_I_PCM,
                             0x02u, AUDIO_CHANNEL_CONFIG_FRONT_LEFT | AUDIO_CHANNEL_CONFIG_FRONT_RIGHT, 0x00u),
    TUD_AUDIO_DESC_TYPE_I_FORMAT(2u, 16u),
    TUD_AUDIO_DESC_STD_AS_ISO_EP(SUF_USB_EP_AUDIO_OUT,
        (uint8_t)(TUSB_XFER_ISOCHRONOUS | TUSB_ISO_EP_ATT_ADAPTIVE | TUSB_ISO_EP_ATT_DATA),
        CFG_TUD_AUDIO_FUNC_1_EP_OUT_SZ_MAX, 0x01u),
    TUD_AUDIO_DESC_CS_AS_ISO_EP(AUDIO_CS_AS_ISO_DATA_EP_ATT_NON_MAX_PACKETS_OK, AUDIO_CTRL_NONE,
                                AUDIO_CS_AS_ISO_DATA_EP_LOCK_DELAY_UNIT_UNDEFINED, 0x0000u),
    /* AS2: Mic Mono 48 kHz 16-bit ISO IN on EP 0x87 (ERR050101 safe!) */
    TUD_AUDIO_DESC_STD_AS_INT(SUF_ITF_AUDIO_MIC, 0x00u, 0x00u, 0x00u),
    TUD_AUDIO_DESC_STD_AS_INT(SUF_ITF_AUDIO_MIC, 0x01u, 0x01u, 0x00u),
    TUD_AUDIO_DESC_CS_AS_INT(0x13u, AUDIO_CTRL_NONE, AUDIO_FORMAT_TYPE_I, AUDIO_DATA_FORMAT_TYPE_I_PCM,
                             0x01u, AUDIO_CHANNEL_CONFIG_FRONT_LEFT, 0x00u),
    TUD_AUDIO_DESC_TYPE_I_FORMAT(2u, 16u),
    TUD_AUDIO_DESC_STD_AS_ISO_EP(SUF_USB_EP_AUDIO_IN,
        (uint8_t)(TUSB_XFER_ISOCHRONOUS | TUSB_ISO_EP_ATT_ASYNCHRONOUS | TUSB_ISO_EP_ATT_DATA),
        CFG_TUD_AUDIO_FUNC_1_EP_IN_SZ_MAX, 0x01u),
    TUD_AUDIO_DESC_CS_AS_ISO_EP(AUDIO_CS_AS_ISO_DATA_EP_ATT_NON_MAX_PACKETS_OK, AUDIO_CTRL_NONE,
                                AUDIO_CS_AS_ISO_DATA_EP_LOCK_DELAY_UNIT_UNDEFINED, 0x0000u),
};

TU_VERIFY_STATIC(sizeof(k_uac2_headset_desc) == SUF_UAC2_HEADSET_DESC_LEN,
                 "UAC2 descriptor length mismatch");

/* MS OS 1.0 Extended Compat ID (XUSB10 for XInput, WINUSB otherwise). */
static const uint8_t k_ms_os_10_xusb[40] = {
    0x28, 0x00, 0x00, 0x00, 0x00, 0x01, 0x04, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x01, 'X', 'U', 'S', 'B', '1', '0', 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

static const uint8_t k_ms_os_20_desc_set[46] = {
    /* Set header (10 B) */
    0x0A, 0x00, MS_OS_20_SET_HEADER_DESCRIPTOR, 0x00, 0x00, 0x00, 0x03, 0x06, 0x2E, 0x00,
    /* Configuration subset header (8 B) */
    0x08, 0x00, MS_OS_20_SUBSET_HEADER_CONFIGURATION, 0x00, 0x00, 0x00, 0x24, 0x00,
    /* Function subset header for ITF 0 (8 B) */
    0x08, 0x00, MS_OS_20_SUBSET_HEADER_FUNCTION, 0x00, SUF_ITF_GAMEPAD, 0x00, 0x1C, 0x00,
    /* Compatible ID descriptor: WINUSB (20 B) */
    0x14, 0x00, MS_OS_20_FEATURE_COMPATBLE_ID, 0x00,
    'W', 'I', 'N', 'U', 'S', 'B', 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

static const uint8_t k_bos_desc[] = {
    TUD_BOS_DESCRIPTOR(TUD_BOS_DESC_LEN + TUD_BOS_MICROSOFT_OS_DESC_LEN, 1u),
    TUD_BOS_MS_OS_20_DESCRIPTOR(sizeof(k_ms_os_20_desc_set), SUF_MS_OS_20_VENDOR_CODE)
};

static uint8_t poll_hz_to_interval(uint16_t hz) {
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
    if (profile >= SUF_PROFILE_COUNT) {
        profile = SUF_PROFILE_UNIVERSAL_HID;
    }
    g_profile = profile;
    g_poll_hz = poll_rate_hz;
    g_audio_exposed = usb_audio_enable && (jack != SUF_JACK_NONE);

    g_dev_desc = (tusb_desc_device_t){
        .bLength            = sizeof(tusb_desc_device_t),
        .bDescriptorType    = TUSB_DESC_DEVICE,
        .bcdUSB             = 0x0210u, /* Enables BOS / MS OS 2.0 */
        .bDeviceClass       = TUSB_CLASS_MISC,
        .bDeviceSubClass    = MISC_SUBCLASS_COMMON,
        .bDeviceProtocol    = MISC_PROTOCOL_IAD,
        .bMaxPacketSize0    = CFG_TUD_ENDPOINT0_SIZE,
        .idVendor           = k_profile_usb[profile].vid,
        .idProduct          = k_profile_usb[profile].pid,
        .bcdDevice          = (uint16_t)((SUF_FW_VERSION_MAJOR << 8) | SUF_FW_VERSION_MINOR),
        .iManufacturer      = 1u,
        .iProduct           = 2u,
        .iSerialNumber      = 3u,
        .bNumConfigurations = 1u
    };

    uint8_t interval = poll_hz_to_interval(poll_rate_hz);
    uint8_t num_itfs = g_audio_exposed ? 5u : 2u;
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

    if (g_audio_exposed) {
        off = append_bytes(g_cfg_buf, off, k_uac2_headset_desc, sizeof(k_uac2_headset_desc));
    }

    const uint8_t cfg_hdr[] = {
        TUD_CONFIG_DESCRIPTOR(1u, num_itfs, 0u, (uint16_t)off, TUSB_DESC_CONFIG_ATT_REMOTE_WAKEUP, 500u)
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

const uint8_t *suf_usb_ms_os_20_desc_set(uint16_t *len_out) {
    *len_out = (uint16_t)sizeof(k_ms_os_20_desc_set);
    return k_ms_os_20_desc_set;
}

/* -------- TinyUSB Descriptor Callbacks -------- */
const uint8_t *tud_descriptor_device_cb(void) {
    if (g_cfg_len == 0u) {
        suf_usb_desc_configure(g_profile, g_poll_hz, SUF_JACK_NONE, false);
    }
    return (const uint8_t *)&g_dev_desc;
}

const uint8_t *tud_descriptor_configuration_cb(uint8_t index) {
    (void)index;
    return g_cfg_buf;
}

const uint8_t *tud_descriptor_bos_cb(void) {
    return k_bos_desc;
}

const uint8_t *tud_hid_descriptor_report_cb(uint8_t instance) {
    uint16_t len = 0u;
    if (instance == 1u) {
        return k_rdesc_suf_vendor;
    }
    return gamepad_rdesc(&len);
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
    if (index == 0xEEu) {
        /* Microsoft OS 1.0 String Descriptor ("MSFT100" + vendor code 0x20). */
        static const uint16_t k_msft[] = {
            (uint16_t)((TUSB_DESC_STRING << 8) | 18u),
            'M', 'S', 'F', 'T', '1', '0', '0', SUF_MS_OS_10_VENDOR_CODE
        };
        return k_msft;
    }
    switch (index) {
    case 1u: str = (g_profile == SUF_PROFILE_XINPUT) ? "Microsoft" : "SUF Project"; break;
    case 2u: str = k_profile_usb[g_profile].product; break;
    case 3u: str = "SUF-H2B-0001"; break;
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
