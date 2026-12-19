/* SPDX-License-Identifier: MIT */
#include "hal_rt1061.h"
#include "fsl_device_registers.h"

extern uint32_t __ocram_dma_start__;
extern uint32_t __ocram_dma_end__;

static volatile uint32_t g_ms_ticks = 0u;

/* -------- Freestanding libc symbols for -nostdlib + TinyUSB -------- */
#if !defined(SUF_HOST_TEST)
void *memset(void *dst, int c, size_t n) {
    uint8_t *p = (uint8_t *)dst;
    uint8_t v = (uint8_t)c;
    while (n-- > 0u) {
        *p++ = v;
    }
    return dst;
}

void *memcpy(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    while (n-- > 0u) {
        *d++ = *s++;
    }
    return dst;
}

void *memmove(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    if (d < s) {
        while (n-- > 0u) {
            *d++ = *s++;
        }
    } else if (d > s) {
        d += n;
        s += n;
        while (n-- > 0u) {
            *--d = *--s;
        }
    }
    return dst;
}

int memcmp(const void *a, const void *b, size_t n) {
    const uint8_t *pa = (const uint8_t *)a;
    const uint8_t *pb = (const uint8_t *)b;
    for (size_t i = 0; i < n; i++) {
        if (pa[i] != pb[i]) {
            return (int)pa[i] - (int)pb[i];
        }
    }
    return 0;
}

size_t strlen(const char *s) {
    size_t n = 0u;
    while (s[n] != '\0') {
        n++;
    }
    return n;
}
#endif

static inline void iomux_cfg(uint32_t mux_addr, uint32_t mux_val, uint32_t pad_val) {
    SUF_REG32(mux_addr) = mux_val;
    SUF_REG32(mux_addr + RT_IOMUXC_PAD_OFF) = pad_val;
}

static inline void xbara1_connect(uint8_t input, uint16_t output_enum) {
    uint32_t out_idx = (uint32_t)(output_enum & 0xFFu);
    uint32_t reg_addr = RT_XBARA1_BASE + (out_idx & ~1u);
    uint16_t val = SUF_REG16(reg_addr);
    if ((out_idx & 1u) == 0u) {
        val = (uint16_t)((val & 0xFF00u) | (uint16_t)(input & 0x7Fu));
    } else {
        val = (uint16_t)((val & 0x00FFu) | ((uint16_t)(input & 0x7Fu) << 8));
    }
    SUF_REG16(reg_addr) = val;
}

void hal_ocram_dma_init(void) {
    uint32_t *p = &__ocram_dma_start__;
    while (p < &__ocram_dma_end__) {
        *p++ = 0u;
    }
    __DSB();
}

void hal_init_clocks_and_usb_phy(void) {
    /* Keep peripheral clock gates active for GPIO1..4, ADC1, LPI2C1/2, PWM4, XBARA1, LPUART3, SAI1, USB. */
    RT_CCM_CCGR0 |= (3u << 12) | (3u << 30);    /* LPUART3, GPIO2 */
    RT_CCM_CCGR1 |= (3u << 26) | (3u << 30);    /* GPIO1, ADC1 */
    RT_CCM_CCGR2 |= (3u << 6) | (3u << 8) | (3u << 22) | (3u << 26); /* LPI2C1, LPI2C2, XBARA1, GPIO3 */
    RT_CCM_CCGR3 |= (3u << 12);                 /* GPIO4 */
    RT_CCM_CCGR4 |= (3u << 22);                 /* FlexPWM4 */
    RT_CCM_CCGR5 |= (3u << 18);                 /* SAI1 */
    RT_CCM_CCGR6 |= (3u << 0);                  /* USBOH3 */

    /* Enable 480 MHz USB1 PLL and wait briefly for lock (bounded timeout). */
    RT_CCM_ANALOG_PLL_USB1 = (RT_CCM_ANALOG_PLL_USB1 & ~(1u << 12)) |
                             (1u << 13) | (1u << 6); /* ENABLE=1, EN_USB_CLKS=1, BYPASS=0 */
    for (uint32_t i = 0; i < 100000u; i++) {
        if ((RT_CCM_ANALOG_PLL_USB1 & (1u << 31)) != 0u) {
            break;
        }
    }

    /* Reset and power up USBPHY1 (cleared PWD registers power on UTMI PHY). */
    RT_USBPHY1_CTRL_SET = (1u << 31); /* SFTRST */
    __DSB();
    RT_USBPHY1_CTRL_CLR = (1u << 31) | (1u << 30); /* Clear SFTRST & CLKGATE */
    RT_USBPHY1_PWD = 0u;
    RT_USBPHY1_CTRL_SET = (1u << 14) | (1u << 15); /* ENUTMILEVEL2/3 */
}

void SysTick_Handler(void) {
    g_ms_ticks++;
}

void hal_systick_init(uint32_t hz) {
    /* BootROM leaves IPG/core at ~396-528 MHz; default nominal 528 MHz until PLL tuning. */
    uint32_t core_hz = 528000000u;
    if (hz == 0u) {
        hz = 1000u;
    }
    RT_SYSTICK_CSR = 0u;
    RT_SYSTICK_RVR = (core_hz / hz) - 1u;
    RT_SYSTICK_CVR = 0u;
    RT_SYSTICK_CSR = 0x07u; /* CLKSOURCE=core, TICKINT=1, ENABLE=1 */
}

uint32_t hal_millis(void) {
    return g_ms_ticks;
}

void hal_delay_ms(uint32_t ms) {
    uint32_t start = g_ms_ticks;
    if ((RT_SYSTICK_CSR & 1u) == 0u) {
        while (ms-- > 0u) {
            for (volatile uint32_t i = 0; i < 20000u; i++) {}
        }
        return;
    }
    while ((uint32_t)(g_ms_ticks - start) < ms) {
        __WFI();
    }
}

void hal_gpio_init_buttons(void) {
    /* GPIO1: L3 (00), R3 (02) */
    iomux_cfg(RT_MUX_GPIO_AD_B0_00, 5u, RT_PAD_BTN_PULLUP);
    iomux_cfg(RT_MUX_GPIO_AD_B0_02, 5u, RT_PAD_BTN_PULLUP);
    RT_GPIO_GDIR(RT_GPIO1_BASE) &= ~((1u << 0) | (1u << 2));

    /* GPIO2: A/B/X/Y (00..03), Stadia/Options/Menu/Assistant/Capture (11..15) */
    static const uint32_t g2_mux[] = {
        RT_MUX_GPIO_B0_00, RT_MUX_GPIO_B0_01, RT_MUX_GPIO_B0_02, RT_MUX_GPIO_B0_03,
        RT_MUX_GPIO_B0_11, RT_MUX_GPIO_B0_12, RT_MUX_GPIO_B0_13, RT_MUX_GPIO_B0_14,
        RT_MUX_GPIO_B0_15
    };
    for (size_t i = 0; i < sizeof(g2_mux) / sizeof(g2_mux[0]); i++) {
        iomux_cfg(g2_mux[i], 5u, RT_PAD_BTN_PULLUP);
    }
    RT_GPIO_GDIR(RT_GPIO2_BASE) &= ~(0x0000F80Fu);

    /* GPIO3: D-Pad Up/Down/Left/Right (00..03) */
    iomux_cfg(RT_MUX_GPIO_SD_B1_00, 5u, RT_PAD_BTN_PULLUP);
    iomux_cfg(RT_MUX_GPIO_SD_B1_01, 5u, RT_PAD_BTN_PULLUP);
    iomux_cfg(RT_MUX_GPIO_SD_B1_02, 5u, RT_PAD_BTN_PULLUP);
    iomux_cfg(RT_MUX_GPIO_SD_B1_03, 5u, RT_PAD_BTN_PULLUP);
    RT_GPIO_GDIR(RT_GPIO3_BASE) &= ~(0x0Fu);

    /* GPIO4: L1 (00), R1 (01) */
    iomux_cfg(RT_MUX_GPIO_EMC_00, 5u, RT_PAD_BTN_PULLUP);
    iomux_cfg(RT_MUX_GPIO_EMC_01, 5u, RT_PAD_BTN_PULLUP);
    RT_GPIO_GDIR(RT_GPIO4_BASE) &= ~(0x03u);
}

uint32_t hal_gpio_read_buttons_active_low(void) {
    uint32_t g1 = RT_GPIO_PSR(RT_GPIO1_BASE);
    uint32_t g2 = RT_GPIO_PSR(RT_GPIO2_BASE);
    uint32_t g3 = RT_GPIO_PSR(RT_GPIO3_BASE);
    uint32_t g4 = RT_GPIO_PSR(RT_GPIO4_BASE);

    uint32_t out = 0u;
    out |= ((g2 >> 0)  & 1u) << SUF_BTN_IDX_A;
    out |= ((g2 >> 1)  & 1u) << SUF_BTN_IDX_B;
    out |= ((g2 >> 2)  & 1u) << SUF_BTN_IDX_X;
    out |= ((g2 >> 3)  & 1u) << SUF_BTN_IDX_Y;
    out |= ((g4 >> 0)  & 1u) << SUF_BTN_IDX_L1;
    out |= ((g4 >> 1)  & 1u) << SUF_BTN_IDX_R1;
    out |= ((g1 >> 0)  & 1u) << SUF_BTN_IDX_L3;
    out |= ((g1 >> 2)  & 1u) << SUF_BTN_IDX_R3;
    out |= ((g3 >> 0)  & 1u) << SUF_BTN_IDX_DPAD_UP;
    out |= ((g3 >> 1)  & 1u) << SUF_BTN_IDX_DPAD_DOWN;
    out |= ((g3 >> 2)  & 1u) << SUF_BTN_IDX_DPAD_LEFT;
    out |= ((g3 >> 3)  & 1u) << SUF_BTN_IDX_DPAD_RIGHT;
    out |= ((g2 >> 13) & 1u) << SUF_BTN_IDX_MENU;
    out |= ((g2 >> 12) & 1u) << SUF_BTN_IDX_OPTIONS;
    out |= ((g2 >> 11) & 1u) << SUF_BTN_IDX_STADIA;
    out |= ((g2 >> 14) & 1u) << SUF_BTN_IDX_ASSISTANT;
    out |= ((g2 >> 15) & 1u) << SUF_BTN_IDX_CAPTURE;
    return out;
}

void hal_adc_init(void) {
    /* Analog pins GPIO_AD_B1_03..08 (ADC1_IN8..IN13) as Hi-Z ALT5. */
    static const uint32_t adc_mux[] = {
        RT_MUX_GPIO_AD_B1_03, RT_MUX_GPIO_AD_B1_04, RT_MUX_GPIO_AD_B1_05,
        RT_MUX_GPIO_AD_B1_06, RT_MUX_GPIO_AD_B1_07, RT_MUX_GPIO_AD_B1_08
    };
    for (size_t i = 0; i < sizeof(adc_mux) / sizeof(adc_mux[0]); i++) {
        iomux_cfg(adc_mux[i], 5u, RT_PAD_HIZ_ANALOG);
    }

    /* CRITICAL: Hall-effect trigger power enable GPIO2_10 is active-LOW! */
    iomux_cfg(RT_MUX_GPIO_B0_10, 5u, RT_PAD_OUT_STD);
    RT_GPIO_DR_CLEAR(RT_GPIO2_BASE) = (1u << 10);
    RT_GPIO_GDIR(RT_GPIO2_BASE) |= (1u << 10);

    /* 12-bit resolution, IPG/4 clock, long sample mode. */
    RT_ADC1_CFG = (2u << 2) | (2u << 5) | (1u << 4) | (3u << 8);
    RT_ADC1_GC = (1u << 0); /* ADACKEN off, software trigger */
}

static uint16_t adc1_read_channel(uint8_t ch) {
    RT_ADC1_HC0 = (uint32_t)(ch & 0x1Fu);
    for (uint32_t i = 0; i < 4000u; i++) {
        if ((RT_ADC1_HS & 1u) != 0u) {
            return (uint16_t)(RT_ADC1_R0 & 0x0FFFu);
        }
    }
    return 0u;
}

void hal_adc_read_raw(suf_raw_input_t *raw) {
    if (raw == NULL) {
        return;
    }
    raw->gpio_active_low = hal_gpio_read_buttons_active_low();
    raw->stick_adc[0] = adc1_read_channel(11u); /* LX */
    raw->stick_adc[1] = adc1_read_channel(12u); /* LY */
    raw->stick_adc[2] = adc1_read_channel(9u);  /* RX */
    raw->stick_adc[3] = adc1_read_channel(10u); /* RY */
    raw->trig_adc[0]  = adc1_read_channel(13u); /* L2 */
    raw->trig_adc[1]  = adc1_read_channel(8u);  /* R2 */
}

/* -------- LPI2C1 / LPI2C2 polling bridge -------- */
static void lpi2c_hw_init(uint32_t base, uint32_t prescale) {
    RT_LPI2C_MCR(base) = (1u << 1); /* RST */
    RT_LPI2C_MCR(base) = 0u;
    RT_LPI2C_MCFGR1(base) = prescale & 0x07u;
    RT_LPI2C_MCCR0(base) = (0x19u << 24) | (0x19u << 16) | (0x1Fu << 8) | 0x3Bu; /* ~100 kHz */
    RT_LPI2C_MFCR(base) = 0u;
    RT_LPI2C_MCR(base) = (1u << 0); /* MEN */
}

static int lpi2c_wait_tx(uint32_t base) {
    for (uint32_t i = 0; i < 20000u; i++) {
        uint32_t msr = RT_LPI2C_MSR(base);
        if ((msr & ((1u << 10) | (1u << 11) | (1u << 12))) != 0u) {
            RT_LPI2C_MSR(base) = msr;
            return -1;
        }
        if ((msr & (1u << 0)) != 0u) {
            return 0;
        }
    }
    return -1;
}

static int lpi2c_xfer_write(void *ctx, uint8_t addr, uint8_t reg, const uint8_t *data, size_t len) {
    uint32_t base = (uint32_t)(uintptr_t)ctx;
    RT_LPI2C_MSR(base) = 0x7F00u; /* Clear sticky error/STOP flags */
    if (lpi2c_wait_tx(base) != 0) return -1;
    RT_LPI2C_MTDR(base) = (4u << 8) | ((uint32_t)addr << 1); /* START + addr W */
    if (lpi2c_wait_tx(base) != 0) return -1;
    RT_LPI2C_MTDR(base) = reg;
    for (size_t i = 0; i < len; i++) {
        if (lpi2c_wait_tx(base) != 0) return -1;
        RT_LPI2C_MTDR(base) = data[i];
    }
    if (lpi2c_wait_tx(base) != 0) return -1;
    RT_LPI2C_MTDR(base) = (2u << 8); /* STOP */
    return 0;
}

static int lpi2c_xfer_read(void *ctx, uint8_t addr, uint8_t reg, uint8_t *data, size_t len) {
    uint32_t base = (uint32_t)(uintptr_t)ctx;
    if (len == 0u || len > 256u) return -1;
    RT_LPI2C_MSR(base) = 0x7F00u;
    if (lpi2c_wait_tx(base) != 0) return -1;
    RT_LPI2C_MTDR(base) = (4u << 8) | ((uint32_t)addr << 1);
    if (lpi2c_wait_tx(base) != 0) return -1;
    RT_LPI2C_MTDR(base) = reg;
    if (lpi2c_wait_tx(base) != 0) return -1;
    RT_LPI2C_MTDR(base) = (4u << 8) | ((uint32_t)addr << 1) | 1u; /* Repeated START + addr R */
    if (lpi2c_wait_tx(base) != 0) return -1;
    RT_LPI2C_MTDR(base) = (1u << 8) | (uint32_t)(len - 1u);      /* RX count */
    for (size_t i = 0; i < len; i++) {
        uint32_t got = 0u;
        for (uint32_t t = 0; t < 20000u; t++) {
            uint32_t msr = RT_LPI2C_MSR(base);
            if ((msr & ((1u << 10) | (1u << 11) | (1u << 12))) != 0u) {
                RT_LPI2C_MSR(base) = msr;
                RT_LPI2C_MTDR(base) = (2u << 8);
                return -1;
            }
            uint32_t mrdr = RT_LPI2C_MRDR(base);
            if ((mrdr & (1u << 14)) == 0u) {
                data[i] = (uint8_t)(mrdr & 0xFFu);
                got = 1u;
                break;
            }
        }
        if (!got) {
            RT_LPI2C_MTDR(base) = (2u << 8);
            return -1;
        }
    }
    RT_LPI2C_MTDR(base) = (2u << 8); /* STOP */
    return 0;
}

static suf_i2c_bus_t g_i2c1 = {
    .ctx = (void *)(uintptr_t)RT_LPI2C1_BASE,
    .write = lpi2c_xfer_write,
    .read = lpi2c_xfer_read
};

static suf_i2c_bus_t g_i2c2 = {
    .ctx = (void *)(uintptr_t)RT_LPI2C2_BASE,
    .write = lpi2c_xfer_write,
    .read = lpi2c_xfer_read
};

const suf_i2c_bus_t *hal_i2c1_bus(void) {
    static bool inited = false;
    if (!inited) {
        iomux_cfg(RT_MUX_GPIO_AD_B1_00, 0x13u, RT_PAD_I2C_OD); /* SION | ALT3 */
        iomux_cfg(RT_MUX_GPIO_AD_B1_01, 0x13u, RT_PAD_I2C_OD);
        SUF_REG32(RT_SEL_LPI2C1_SCL) = 1u;
        SUF_REG32(RT_SEL_LPI2C1_SDA) = 1u;
        lpi2c_hw_init(RT_LPI2C1_BASE, 1u); /* /2 prescaler verified on H2B */
        inited = true;
    }
    return &g_i2c1;
}

const suf_i2c_bus_t *hal_i2c2_bus(void) {
    static bool inited = false;
    if (!inited) {
        iomux_cfg(RT_MUX_GPIO_B0_04, 0x12u, RT_PAD_I2C_OD); /* SION | ALT2 */
        iomux_cfg(RT_MUX_GPIO_B0_05, 0x12u, RT_PAD_I2C_OD);
        SUF_REG32(RT_SEL_LPI2C2_SCL) = 1u;
        SUF_REG32(RT_SEL_LPI2C2_SDA) = 1u;
        lpi2c_hw_init(RT_LPI2C2_BASE, 0u);
        inited = true;
    }
    return &g_i2c2;
}

/* -------- FlexPWM4 30 kHz ERM haptics + XBARA1 fault bypass -------- */
#define SUF_PWM_PERIOD 4400u /* 132 MHz IPG / 4400 = 30 kHz */

void hal_haptics_init(void) {
    /* Route LOGIC_HIGH -> FLEXPWM4_FAULT0..3 so PWM outputs are never fault-gated. */
    xbara1_connect(RT_XBARA1_IN_LOGIC_HIGH, RT_XBARA1_OUT_PWM4_F0);
    xbara1_connect(RT_XBARA1_IN_LOGIC_HIGH, RT_XBARA1_OUT_PWM4_F1);
    xbara1_connect(RT_XBARA1_IN_LOGIC_HIGH, RT_XBARA1_OUT_PWM4_F2);
    xbara1_connect(RT_XBARA1_IN_LOGIC_HIGH, RT_XBARA1_OUT_PWM4_F3);

    /* Left = PWMA02 (GPIO_B1_14 ALT1), Right = PWMA03 (GPIO_B1_15 ALT1). */
    iomux_cfg(RT_MUX_GPIO_B1_14, 1u, RT_PAD_OUT_STD);
    iomux_cfg(RT_MUX_GPIO_B1_15, 1u, RT_PAD_OUT_STD);
    SUF_REG32(RT_SEL_PWM4_PWMA2) = 1u;
    SUF_REG32(RT_SEL_PWM4_PWMA3) = 1u;

    /* Active-LOW ERM driver enables (start HIGH = disabled). */
    iomux_cfg(RT_MUX_GPIO_B1_00, 5u, RT_PAD_OUT_STD);
    iomux_cfg(RT_MUX_GPIO_B1_01, 5u, RT_PAD_OUT_STD);
    RT_GPIO_DR_SET(RT_GPIO2_BASE) = (1u << 16) | (1u << 17);
    RT_GPIO_GDIR(RT_GPIO2_BASE) |= (1u << 16) | (1u << 17);

    for (uint8_t sm = 2u; sm <= 3u; sm++) {
        RT_PWM_SM_CTRL2(sm) = (1u << 13); /* INDEP=1 */
        RT_PWM_SM_CTRL(sm) = (1u << 10);  /* FULL=1, PRSC=0 (/1) */
        RT_PWM_SM_INIT(sm) = 0u;
        RT_PWM_SM_VAL0(sm) = 0u;
        RT_PWM_SM_VAL1(sm) = SUF_PWM_PERIOD;
        RT_PWM_SM_VAL2(sm) = 0u;
        RT_PWM_SM_VAL3(sm) = 0u;
        RT_PWM_SM_OCTRL(sm) = 0u;
        RT_PWM_SM_DTCNT0(sm) = 0u;
        /* Only clear DISMAP0 (+0x2C). NEVER write DISMAP1 (+0x2E) on RT1061! */
        RT_PWM_SM_DISMAP0(sm) = 0u;
    }
    RT_PWM4_MASK = 0u;
    RT_PWM4_OUTEN = (1u << 10) | (1u << 11); /* PWMA_EN for SM2 & SM3 */
    RT_PWM4_MCTRL = (1u << 2) | (1u << 3) | (1u << 10) | (1u << 11); /* LDOK + RUN */
}

void hal_haptics_apply(uint16_t left_0_1000, uint16_t right_0_1000) {
    if (left_0_1000 > 1000u) left_0_1000 = 1000u;
    if (right_0_1000 > 1000u) right_0_1000 = 1000u;

    RT_PWM_SM_VAL3(2u) = (uint16_t)(((uint32_t)left_0_1000 * SUF_PWM_PERIOD) / 1000u);
    RT_PWM_SM_VAL3(3u) = (uint16_t)(((uint32_t)right_0_1000 * SUF_PWM_PERIOD) / 1000u);
    RT_PWM4_MCTRL |= (1u << 2) | (1u << 3); /* LDOK */

    /* Active-LOW motor driver enable pins. */
    if (left_0_1000 > 0u) RT_GPIO_DR_CLEAR(RT_GPIO2_BASE) = (1u << 16);
    else                  RT_GPIO_DR_SET(RT_GPIO2_BASE)   = (1u << 16);
    if (right_0_1000 > 0u) RT_GPIO_DR_CLEAR(RT_GPIO2_BASE) = (1u << 17);
    else                   RT_GPIO_DR_SET(RT_GPIO2_BASE)   = (1u << 17);
}

/* -------- LPUART3 + BCM43458F CTS-strap reset -------- */
void hal_uart3_init(uint32_t baud) {
    iomux_cfg(RT_MUX_GPIO_EMC_13, 2u, RT_PAD_OUT_STD);
    iomux_cfg(RT_MUX_GPIO_EMC_14, 2u, RT_PAD_BTN_PULLUP);
    iomux_cfg(RT_MUX_GPIO_EMC_15, 2u, RT_PAD_BTN_PULLUP);
    iomux_cfg(RT_MUX_GPIO_EMC_16, 2u, RT_PAD_OUT_STD);
    SUF_REG32(RT_SEL_LPUART3_TX) = 1u;
    SUF_REG32(RT_SEL_LPUART3_RX) = 1u;
    SUF_REG32(RT_SEL_LPUART3_CTS_B) = 0u;

    RT_LPUART3_GLOBAL = (1u << 1); /* Software reset */
    RT_LPUART3_GLOBAL = 0u;
    if (baud == 0u) baud = 115200u;
    /* Nominal 80 MHz UART clock, OSR=16. */
    uint32_t sbr = 80000000u / (16u * baud);
    RT_LPUART3_BAUD = (15u << 24) | (sbr & 0x1FFFu);
    RT_LPUART3_MODIR = (1u << 3); /* RXRTSE hardware flow control */
    RT_LPUART3_FIFO = (1u << 7) | (1u << 3); /* TXFE | RXFE */
    RT_LPUART3_CTRL = (1u << 19) | (1u << 18); /* TE | RE */
}

int hal_uart3_tx(void *ctx, const uint8_t *data, size_t len) {
    (void)ctx;
    for (size_t i = 0; i < len; i++) {
        uint32_t ok = 0u;
        for (uint32_t t = 0; t < 50000u; t++) {
            if ((RT_LPUART3_STAT & (1u << 23)) != 0u) { /* TDRE */
                RT_LPUART3_DATA = data[i];
                ok = 1u;
                break;
            }
        }
        if (!ok) return -1;
    }
    return 0;
}

void hal_bt_reset_with_cts_strap(void) {
    /* BT_REG_ON (GPIO3_20) & BT_DEV_WAKE (GPIO3_27) outputs. */
    iomux_cfg(RT_MUX_GPIO_EMC_34, 5u, RT_PAD_OUT_STD);
    iomux_cfg(RT_MUX_GPIO_EMC_41, 5u, RT_PAD_OUT_STD);
    RT_GPIO_DR_CLEAR(RT_GPIO3_BASE) = (1u << 20);
    RT_GPIO_DR_SET(RT_GPIO3_BASE) = (1u << 27);
    RT_GPIO_GDIR(RT_GPIO3_BASE) |= (1u << 20) | (1u << 27);

    /* Drive GPIO_EMC_15 (GPIO4_15) LOW during 50 ms BT_REG_ON reset pulse. */
    iomux_cfg(RT_MUX_GPIO_EMC_15, 5u, RT_PAD_OUT_STD);
    RT_GPIO_DR_CLEAR(RT_GPIO4_BASE) = (1u << 15);
    RT_GPIO_GDIR(RT_GPIO4_BASE) |= (1u << 15);

    hal_delay_ms(50u);
    RT_GPIO_DR_SET(RT_GPIO3_BASE) = (1u << 20); /* Release BT_REG_ON HIGH */
    hal_delay_ms(50u);

    /* Release GPIO_EMC_15 back to ALT2 LPUART3_CTS_B. */
    RT_GPIO_GDIR(RT_GPIO4_BASE) &= ~(1u << 15);
    iomux_cfg(RT_MUX_GPIO_EMC_15, 2u, RT_PAD_BTN_PULLUP);
    SUF_REG32(RT_SEL_LPUART3_CTS_B) = 0u;
}

/* -------- SAI1 48 kHz 16-bit I2S TX/RX init -------- */
void hal_sai1_init_48k_16bit(void) {
    iomux_cfg(RT_MUX_GPIO_AD_B1_09, 3u, RT_PAD_OUT_STD); /* MCLK */
    iomux_cfg(RT_MUX_GPIO_AD_B1_13, 3u, RT_PAD_OUT_STD); /* TX_DATA00 */
    iomux_cfg(RT_MUX_GPIO_AD_B1_14, 3u, RT_PAD_OUT_STD); /* TX_BCLK */
    iomux_cfg(RT_MUX_GPIO_AD_B1_15, 3u, RT_PAD_OUT_STD); /* TX_SYNC */
    SUF_REG32(RT_SEL_SAI1_MCLK) = 1u;
    SUF_REG32(RT_SEL_SAI1_TX_BCLK) = 1u;

    /* Reset TX & RX, configure 2-word 16-bit I2S stereo frame, WM8904 slave clocks. */
    RT_SAI1_TCSR = (1u << 24); /* SR */
    RT_SAI1_RCSR = (1u << 24);
    RT_SAI1_TCSR = 0u;
    RT_SAI1_RCSR = 0u;

    RT_SAI1_TCR1 = 4u; /* FIFO watermark */
    RT_SAI1_TCR2 = (1u << 26) | (1u << 25) | (1u << 24); /* MSEL=1, BCP=1, BCD=1 (master BCLK) */
    RT_SAI1_TCR3 = (1u << 16); /* TCE ch0 */
    RT_SAI1_TCR4 = (1u << 16) | (15u << 8) | (1u << 4) | (1u << 3) | (1u << 1) | (1u << 0); /* FRSZ=2, SYWD=16, MF, FSE, FSP, FSD */
    RT_SAI1_TCR5 = (15u << 24) | (15u << 16) | (15u << 8); /* WNW=16, W0W=16, FBT=15 */
    RT_SAI1_TMR = 0u;

    RT_SAI1_RCR1 = 4u;
    RT_SAI1_RCR2 = (1u << 30) | (1u << 26) | (1u << 25); /* SYNC to TX */
    RT_SAI1_RCR3 = (1u << 16); /* RCE ch0 */
    RT_SAI1_RCR4 = (1u << 16) | (15u << 8) | (1u << 4) | (1u << 3) | (1u << 1);
    RT_SAI1_RCR5 = (15u << 24) | (15u << 16) | (15u << 8);
    RT_SAI1_RMR = 0u;
}

/* -------- Power / Sleep / PMIC_KILL / Reboot -------- */
void hal_bq2742x_wake_pulse(void) {
    /* GPIO2_28 (GPIO_B1_12): HIGH -> LOW ~2 ms -> HIGH ~2 ms -> Hi-Z */
    iomux_cfg(RT_MUX_GPIO_B1_12, 5u, RT_PAD_OUT_STD);
    RT_GPIO_DR_SET(RT_GPIO2_BASE) = (1u << 28);
    RT_GPIO_GDIR(RT_GPIO2_BASE) |= (1u << 28);
    hal_delay_ms(2u);
    RT_GPIO_DR_CLEAR(RT_GPIO2_BASE) = (1u << 28);
    hal_delay_ms(2u);
    RT_GPIO_DR_SET(RT_GPIO2_BASE) = (1u << 28);
    hal_delay_ms(2u);
    RT_GPIO_GDIR(RT_GPIO2_BASE) &= ~(1u << 28);
    iomux_cfg(RT_MUX_GPIO_B1_12, 5u, RT_PAD_HIZ_ANALOG);
}

void hal_enter_stop_sleep(void) {
    /* Keep PGC_CPU_CTRL = 0 so DTCM & link keys survive STOP suspend. */
    RT_PGC_CPU_CTRL = 0u;
    /* Enable falling-edge IRQ on Stadia button (GPIO2_11 -> IRQ 82). */
    RT_GPIO_ICR1(RT_GPIO2_BASE) = (RT_GPIO_ICR1(RT_GPIO2_BASE) & ~(3u << 22)) | (3u << 22);
    RT_GPIO_ISR(RT_GPIO2_BASE) = (1u << 11);
    RT_GPIO_IMR(RT_GPIO2_BASE) |= (1u << 11);
    NVIC_EnableIRQ((IRQn_Type)RT_IRQ_GPIO2_0_15);

    RT_CCM_CLPCR = (RT_CCM_CLPCR & ~3u) | 2u; /* STOP mode */
    RT_SCB_SCR |= RT_SCB_SCR_SLEEPDEEP;
    __DSB();
    __WFI();
    __ISB();
    RT_SCB_SCR &= ~RT_SCB_SCR_SLEEPDEEP;
    RT_GPIO_IMR(RT_GPIO2_BASE) &= ~(1u << 11);
}

void hal_pmic_kill(void) {
    /* Verified power-off sequence: GPIO4_03 LOW, then GPIO4_02 HIGH. */
    iomux_cfg(RT_MUX_GPIO_EMC_03, 5u, RT_PAD_OUT_STD);
    iomux_cfg(RT_MUX_GPIO_EMC_02, 5u, RT_PAD_OUT_STD);
    RT_GPIO_DR_CLEAR(RT_GPIO4_BASE) = (1u << 3);
    RT_GPIO_GDIR(RT_GPIO4_BASE) |= (1u << 3) | (1u << 2);
    __DSB();
    RT_GPIO_DR_SET(RT_GPIO4_BASE) = (1u << 2);
    for (;;) {
        __WFI();
    }
}

uint32_t hal_flash_read_u32(uint32_t addr) {
    return SUF_REG32(addr);
}

static void wifi_write_reg32(void *ctx, uint32_t addr, uint32_t val) {
    (void)ctx;
    SUF_REG32(addr) = val;
    __DSB();
}

static uint32_t wifi_read_reg32(void *ctx, uint32_t addr) {
    (void)ctx;
    return SUF_REG32(addr);
}

static void wifi_system_reset(void *ctx) {
    (void)ctx;
    hal_reboot_normal();
}

static const suf_wifi_hal_t g_wifi_hal = {
    .ctx = NULL,
    .write_reg32 = wifi_write_reg32,
    .system_reset = wifi_system_reset,
    .read_reg32 = wifi_read_reg32
};

const suf_wifi_hal_t *hal_wifi_hal(void) {
    return &g_wifi_hal;
}

void hal_reboot_normal(void) {
    __disable_irq();
    __DSB();
    RT_SCB_AIRCR = RT_SCB_AIRCR_VECTKEY | RT_SCB_AIRCR_SYSRESET;
    for (;;) {}
}

void hal_reboot_sdp(void) {
    /* Invoke BootROM runBootloader(0xEB100000) if API tree is valid, else reset. */
    typedef struct {
        uint32_t version;
        void (*runBootloader)(void *arg);
    } rom_api_tree_t;
    const rom_api_tree_t *tree = (const rom_api_tree_t *)(uintptr_t)SUF_REG32(RT_ROM_API_TREE);
    if (tree != NULL && tree->runBootloader != NULL) {
        uint32_t arg = 0xEB100000u; /* BootROM serial downloader entry */
        __disable_irq();
        tree->runBootloader(&arg);
    }
    hal_reboot_normal();
}
