/* SPDX-License-Identifier: MIT */
#include "tud_xinput.h"

typedef struct {
    uint8_t itf_num;
    uint8_t ep_in;
    uint8_t ep_out;
    CFG_TUSB_MEM_ALIGN uint8_t epin_buf[SUF_XINPUT_EP_BUFSIZE];
    CFG_TUSB_MEM_ALIGN uint8_t epout_buf[SUF_XINPUT_EP_BUFSIZE];
} xinput_itf_t;

CFG_TUD_MEM_SECTION static xinput_itf_t g_xinput;

TU_ATTR_WEAK void tud_xinput_rx_cb(const uint8_t *data, uint16_t len) {
    (void)data;
    (void)len;
}

static void xinput_init(void) {
    tu_memclr(&g_xinput, sizeof(g_xinput));
}

static bool xinput_deinit(void) {
    return true;
}

static void xinput_reset(uint8_t rhport) {
    (void)rhport;
    tu_memclr(&g_xinput, sizeof(g_xinput));
}

static uint16_t xinput_open(uint8_t rhport, const tusb_desc_interface_t *desc_itf, uint16_t max_len) {
    if (desc_itf->bInterfaceClass != SUF_XINPUT_CLASS ||
        desc_itf->bInterfaceSubClass != SUF_XINPUT_SUBCLASS ||
        desc_itf->bInterfaceProtocol != SUF_XINPUT_PROTOCOL) {
        return 0u;
    }

    const uint8_t *p = (const uint8_t *)desc_itf;
    const uint8_t *end = p + max_len;
    uint16_t drv_len = tu_desc_len(p);
    p = tu_desc_next(p);

    g_xinput.itf_num = desc_itf->bInterfaceNumber;
    g_xinput.ep_in = 0u;
    g_xinput.ep_out = 0u;

    while (p < end) {
        uint8_t dlen = tu_desc_len(p);
        uint8_t dtype = tu_desc_type(p);
        if (dlen == 0u || (p + dlen) > end) {
            return 0u;
        }
        if (dtype == TUSB_DESC_INTERFACE || dtype == TUSB_DESC_INTERFACE_ASSOCIATION) {
            break;
        }
        if (dtype == TUSB_DESC_ENDPOINT) {
            const tusb_desc_endpoint_t *ep = (const tusb_desc_endpoint_t *)p;
            if (!usbd_edpt_open(rhport, ep)) {
                return 0u;
            }
            if (tu_edpt_dir(ep->bEndpointAddress) == TUSB_DIR_IN) {
                g_xinput.ep_in = ep->bEndpointAddress;
            } else {
                g_xinput.ep_out = ep->bEndpointAddress;
                if (!usbd_edpt_xfer(rhport, g_xinput.ep_out, g_xinput.epout_buf, sizeof(g_xinput.epout_buf))) {
                    return 0u;
                }
            }
        }
        /* Skip vendor descriptor 0x21 (16-byte XInput descriptor) as part of drv_len. */
        drv_len = (uint16_t)(drv_len + dlen);
        p += dlen;
    }
    return drv_len;
}

static bool xinput_control_xfer_cb(uint8_t rhport, uint8_t stage, const tusb_control_request_t *request) {
    (void)rhport;
    (void)stage;
    (void)request;
    return false;
}

static bool xinput_xfer_cb(uint8_t rhport, uint8_t ep_addr, xfer_result_t result, uint32_t xferred_bytes) {
    if (ep_addr == g_xinput.ep_out) {
        if (result == XFER_RESULT_SUCCESS && xferred_bytes > 0u) {
            tud_xinput_rx_cb(g_xinput.epout_buf, (uint16_t)xferred_bytes);
        }
        return usbd_edpt_xfer(rhport, g_xinput.ep_out, g_xinput.epout_buf, sizeof(g_xinput.epout_buf));
    }
    return true;
}

const usbd_class_driver_t suf_xinput_driver = {
    .name = "SUF_XINPUT",
    .init = xinput_init,
    .deinit = xinput_deinit,
    .reset = xinput_reset,
    .open = xinput_open,
    .control_xfer_cb = xinput_control_xfer_cb,
    .xfer_cb = xinput_xfer_cb,
    .sof = NULL
};

const usbd_class_driver_t *usbd_app_driver_get_cb(uint8_t *driver_count) {
    *driver_count = 1u;
    return &suf_xinput_driver;
}

bool tud_xinput_ready(void) {
    return tud_ready() && (g_xinput.ep_in != 0u) && !usbd_edpt_busy(0u, g_xinput.ep_in);
}

bool tud_xinput_send_report(const uint8_t *report, uint16_t len) {
    if (report == NULL || len == 0u || len > sizeof(g_xinput.epin_buf) || g_xinput.ep_in == 0u) {
        return false;
    }
    if (!usbd_edpt_claim(0u, g_xinput.ep_in)) {
        return false;
    }
    memcpy(g_xinput.epin_buf, report, len);
    return usbd_edpt_xfer(0u, g_xinput.ep_in, g_xinput.epin_buf, len);
}
