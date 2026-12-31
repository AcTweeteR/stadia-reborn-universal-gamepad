/* SPDX-License-Identifier: MIT */
#include "hal_rt1061.h"
#include "uart_h4_io.h"
#include "trng_init.h"
#include "rt_audio_dma.h"
#include "rt_sai_clock.h"
#include "rt_clock.h"
#include "rt_pwm.h"

static suf_rt_clocks_t clocks;
#if defined(SUF_BUILD_INTEGRATION)
static suf_pwm_t motors;
#endif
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
    if ((uintptr_t)d < (uintptr_t)s) {
        while (n-- > 0u) {
            *d++ = *s++;
        }
    } else if ((uintptr_t)d > (uintptr_t)s) {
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

void hal_ocram_dma_init(void) {
    uint32_t *p = &__ocram_dma_start__;
    while ((uintptr_t)p < (uintptr_t)&__ocram_dma_end__) {
        *p++ = 0u;
    }
    __DSB();
}

bool hal_init_clocks_and_usb_phy(void) {
    /* Keep peripheral clock gates active for GPIO1..4, ADC1, LPI2C1/2, IOMUXC, XBARA1, LPUART3, SAI1, USB. */
    RT_CCM_CCGR0 |= (3u << 12) | (3u << 30);    /* LPUART3, GPIO2 */
    RT_CCM_CCGR1 |= (3u << 26) | (3u << 16);    /* GPIO1, ADC1 */
    RT_CCM_CCGR2 |= (3u << 6) | (3u << 8) | (3u << 22) | (3u << 26); /* LPI2C1, LPI2C2, XBARA1, GPIO3 */
    RT_CCM_CCGR3 |= (3u << 12);                 /* GPIO4 */
    RT_CCM_CCGR4 |= (3u << 2) | (3u << 4);     /* IOMUXC + GPR */
    RT_CCM_CCGR5 |= (3u << 18);                 /* SAI1 */
    RT_CCM_CCGR6 |= (3u << 0);                  /* USBOH3 */

    /* Refuse the 528 MHz USB PLL selection. Switching an active core clock
     * source out of bypass would also change execution speed mid-boot. */
    if ((RT_CCM_ANALOG_PLL_USB1 & 2u) ||
        ((RT_CCM_CBCDR & (1u << 25)) && !(RT_CCM_CBCMR & (3u << 12)) &&
         (RT_CCM_ANALOG_PLL_USB1 & (1u << 16)))) return false;
    /* Enable 480 MHz USB1 PLL and wait briefly for lock (bounded timeout). */
    RT_CCM_ANALOG_PLL_USB1 |= (1u << 12) | (1u << 13) | (1u << 6);
    for (uint32_t i = 0; i < 100000u; i++) {
        if ((RT_CCM_ANALOG_PLL_USB1 & (1u << 31)) != 0u) {
            break;
        }
    }

    if (!(RT_CCM_ANALOG_PLL_USB1 & (1u << 31))) return false;
    RT_CCM_ANALOG_PLL_USB1 &= ~(1u << 16); /* BYPASS */
    __DSB();
    /* Reset and power up USBPHY1 (cleared PWD registers power on UTMI PHY). */
    RT_USBPHY1_CTRL_SET = (1u << 31); /* SFTRST */
    __DSB();
    RT_USBPHY1_CTRL_CLR = (1u << 31) | (1u << 30); /* Clear SFTRST & CLKGATE */
    RT_USBPHY1_PWD = 0u;
    RT_USBPHY1_CTRL_SET = (1u << 14) | (1u << 15); /* ENUTMILEVEL2/3 */
    const suf_rt_clock_regs_t snapshot = {
        .cbcdr = RT_CCM_CBCDR, .cbcmr = RT_CCM_CBCMR,
        .cacrr = SUF_REG32(RT_CCM_BASE + 0x10u),
        .arm = SUF_REG32(RT_USB_ANALOG_BASE),
        .sys = SUF_REG32(RT_USB_ANALOG_BASE + 0x30u),
        .usb = RT_CCM_ANALOG_PLL_USB1,
        .num = SUF_REG32(RT_USB_ANALOG_BASE + 0x50u),
        .denom = SUF_REG32(RT_USB_ANALOG_BASE + 0x60u),
        .pfd = SUF_REG32(RT_USB_ANALOG_BASE + 0x100u),
    };
    return suf_rt_clock_decode(&snapshot, &clocks);
}

void SysTick_Handler(void) {
    g_ms_ticks++;
#if defined(SUF_BUILD_INTEGRATION)
    suf_pwm_watchdog(&motors, g_ms_ticks);
#endif
}

void hal_systick_init(uint32_t hz) {
    RT_SYSTICK_CSR = 0u;
    if (hz == 0u || hz > clocks.core) return;
    uint32_t ticks = (clocks.core + hz/2u) / hz;
    if (ticks > 0x1000000u) return;
    RT_SYSTICK_RVR = ticks - 1u;
    RT_SYSTICK_CVR = 0u;
    RT_SYSTICK_CSR = 0x07u; /* CLKSOURCE=core, TICKINT=1, ENABLE=1 */
}

uint32_t hal_millis(void) {
    return g_ms_ticks;
}

bool hal_delay_ms(uint32_t ms) {
    if (!ms) return true;
    if (ms > 1000u || !(RT_SYSTICK_CSR & 1u)) return false;
    /* Reading CSR clears COUNTFLAG. Discard the first partial interval.
     * Each wait is bounded even when interrupts are masked or the clock stops. */
    for (uint32_t interval = 0; interval <= ms; ++interval) {
        uint32_t polls = 2000000u;
        while (!(RT_SYSTICK_CSR & (1u << 16))) {
            if (--polls == 0u) return false;
        }
    }
    return true;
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

static bool adc_ready;

void hal_adc_init(void) {
    adc_ready = false;
    RT_GPIO_GDIR(RT_GPIO1_BASE) &= ~(0x3Fu << 19);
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
    RT_ADC1_GS = 2u;  /* Clear CALF. */
    RT_ADC1_GC = (1u << 7);
    for (unsigned i = 0; i < 100000u; ++i) {
        if (!(RT_ADC1_GC & (1u << 7))) {
            (void)RT_ADC1_R0;
            adc_ready = !(RT_ADC1_GS & 2u);
            break;
        }
    }
}

static uint16_t adc1_convert(uint8_t ch) {
    RT_ADC1_HC0 = (uint32_t)(ch & 0x1Fu);
    for (uint32_t i = 0; i < 4000u; i++) {
        if ((RT_ADC1_HS & 1u) != 0u) {
            return (uint16_t)(RT_ADC1_R0 & 0x0FFFu);
        }
    }
    return UINT16_MAX;
}

static uint16_t adc1_read_channel(uint8_t ch) {
    if (adc1_convert(ch) == UINT16_MAX) return UINT16_MAX; /* settle mux */
    return adc1_convert(ch);
}

bool hal_adc_read_raw(suf_raw_input_t *raw) {
    if (raw == NULL) {
        return false;
    }
    raw->gpio_active_low = hal_gpio_read_buttons_active_low();
    if (!adc_ready) return false;
    raw->stick_adc[0] = adc1_read_channel(11u); /* LX */
    raw->stick_adc[1] = adc1_read_channel(12u); /* LY */
    raw->stick_adc[2] = adc1_read_channel(9u);  /* RX */
    raw->stick_adc[3] = adc1_read_channel(10u); /* RY */
    raw->trig_adc[0]  = adc1_read_channel(13u); /* L2 */
    raw->trig_adc[1]  = adc1_read_channel(8u);  /* R2 */
    for (unsigned i = 0; i < 4; ++i)
        if (raw->stick_adc[i] == UINT16_MAX) return false;
    return raw->trig_adc[0] != UINT16_MAX && raw->trig_adc[1] != UINT16_MAX;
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

static int lpi2c_stop(uint32_t base) {
    if (lpi2c_wait_tx(base) != 0) return -1;
    RT_LPI2C_MTDR(base) = 2u << 8;
    for (uint32_t t = 0; t < 20000u; ++t) {
        uint32_t status = RT_LPI2C_MSR(base);
        if (status & 0x3C00u) return -1;
        if (status & (1u << 9)) return 0;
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
    return lpi2c_stop(base);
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
    return lpi2c_stop(base);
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

/* No motor output until fault wiring and safe drive limits are validated. */
void hal_haptics_init(void) {
    const uint32_t mask = (1u << 16) | (1u << 17);
    RT_GPIO_DR_SET(RT_GPIO2_BASE) = mask;
    RT_GPIO_GDIR(RT_GPIO2_BASE) |= mask;
    /* GPR27 switches GPIO2 lines between normal and fast GPIO. */
    SUF_REG32(0x400ac06cu) &= ~mask;
    iomux_cfg(RT_MUX_GPIO_B1_00, 5u, RT_PAD_OUT_STD);
    iomux_cfg(RT_MUX_GPIO_B1_01, 5u, RT_PAD_OUT_STD);
}

#if defined(SUF_BUILD_INTEGRATION)
static void motor_gate(unsigned side, bool enabled) {
    uint32_t mask = 1u << (16u + side);
    if (enabled) RT_GPIO_DR_CLEAR(RT_GPIO2_BASE) = mask;
    else RT_GPIO_DR_SET(RT_GPIO2_BASE) = mask;
    __DSB();
}

static bool hal_motor_update(void *ctx, uint16_t left, uint16_t right) {
    (void)ctx;
    if (!motors.configured) {
        if (!left && !right) return !motors.failed;
        RT_CCM_CCGR4 |= 3u << 22;
        __DSB();
        if (!suf_pwm_init(&motors, (volatile uint16_t *)RT_PWM4_BASE, motor_gate, clocks.ipg))
            return false;
        SUF_REG32(RT_SEL_PWM4_PWMA2) = 1u;
        SUF_REG32(RT_SEL_PWM4_PWMA3) = 1u;
        iomux_cfg(RT_MUX_GPIO_B1_14, 1u, RT_PAD_OUT_STD);
        iomux_cfg(RT_MUX_GPIO_B1_15, 1u, RT_PAD_OUT_STD);
    }
    return suf_pwm_apply(&motors, left, right, hal_millis());
}
#endif

/* -------- LPUART3 + BCM43458F CTS-strap reset -------- */
#define UART3_OSC_HZ 24000000u
#define UART3_FIFO_ENABLE ((1u << 7) | (1u << 3))
#define UART3_FIFO_FLUSH ((1u << 15) | (1u << 14))
#define UART3_FIFO_ERRORS ((1u << 17) | (1u << 16))
#define UART3_STAT_ERRORS (0x0fu << 16)
#define UART3_DATA_ERRORS (0x0fu << 12)

static uint32_t uart3_status(void *ctx) {
    (void)ctx;
    uint32_t status = RT_LPUART3_STAT;
    if ((status & UART3_STAT_ERRORS) || (RT_LPUART3_FIFO & UART3_FIFO_ERRORS))
        return SUF_UART_LINE_ERROR;
    uint32_t flags = 0;
    if (status & (1u << 21)) flags |= SUF_UART_READY_RX;
    if (status & (1u << 23)) flags |= SUF_UART_READY_TX;
    if (status & (1u << 22)) flags |= SUF_UART_TX_DRAINED;
    return flags;
}

static bool uart3_read(void *ctx, uint8_t *out) {
    (void)ctx;
    uint32_t word = RT_LPUART3_DATA;
    if (word & UART3_DATA_ERRORS) return false;
    *out = (uint8_t)word;
    return true;
}

static void uart3_write(void *ctx, uint8_t value) {
    (void)ctx;
    RT_LPUART3_DATA = value;
}

static uint32_t uart3_time(void *ctx) {
    (void)ctx;
    return hal_millis();
}

static suf_uart_h4_io_t g_uart3 = {
    .status = uart3_status, .read = uart3_read, .write = uart3_write,
    .now_ms = uart3_time, .poll_limit = 200000u, .fault = true
};

bool hal_uart3_init(uint32_t baud) {
    if (!baud) baud = 115200u;
    if (baud > UART3_OSC_HZ / 16u) return false;
    uint32_t sbr = (UART3_OSC_HZ + 8u * baud) / (16u * baud);
    if (!sbr || sbr > 0x1fffu) return false;
    uint32_t actual = UART3_OSC_HZ / (16u * sbr);
    uint32_t error = actual > baud ? actual - baud : baud - actual;
    if (error > baud / 50u) return false;

    /* Measured upstream with 24 MHz oscillator and divider 1. */
    RT_CCM_CSCDR1 = (RT_CCM_CSCDR1 & ~0x7fu) | (1u << 6);
    RT_CCM_CCGR0 |= 3u << 12;
    iomux_cfg(RT_MUX_GPIO_EMC_13, 2u, RT_PAD_OUT_STD);
    iomux_cfg(RT_MUX_GPIO_EMC_14, 2u, RT_PAD_BTN_PULLUP);
    iomux_cfg(RT_MUX_GPIO_EMC_15, 2u, RT_PAD_BTN_PULLUP);
    iomux_cfg(RT_MUX_GPIO_EMC_16, 2u, RT_PAD_OUT_STD);
    SUF_REG32(RT_SEL_LPUART3_TX) = 1u;
    SUF_REG32(RT_SEL_LPUART3_RX) = 1u;
    SUF_REG32(RT_SEL_LPUART3_CTS_B) = 0u;

    RT_LPUART3_GLOBAL = 1u << 1;
    (void)RT_LPUART3_GLOBAL;
    RT_LPUART3_GLOBAL = 0u;
    RT_LPUART3_BAUD = (15u << 24) | sbr; /* OSR = 16 */
    RT_LPUART3_MODIR = 1u << 3; /* RXRTSE. Match upstream, without TXCTSE. */
    RT_LPUART3_WATER = 0u;
    RT_LPUART3_FIFO = UART3_FIFO_ENABLE | UART3_FIFO_FLUSH | UART3_FIFO_ERRORS;
    RT_LPUART3_STAT = 0xC01FC000u; /* W1C */
    RT_LPUART3_CTRL = (1u << 19) | (1u << 18); /* TE | RE */
    (void)hal_delay_ms(20u);
    while (RT_LPUART3_STAT & (1u << 21)) {
        (void)RT_LPUART3_DATA;
    }
    RT_LPUART3_STAT = 0xC01FC000u;
    g_uart3.fault = false;
    return true;
}

int hal_uart3_rx(uint8_t *data, size_t capacity, size_t *received) {
    return suf_uart_h4_receive(&g_uart3, data, capacity, received);
}

int hal_uart3_tx(void *ctx, const uint8_t *data, size_t len) {
    (void)ctx;
    /* Fixed frame deadline plus a poll ceiling even if SysTick is stalled. */
    return suf_uart_h4_transmit(&g_uart3, data, len, 250u);
}

bool hal_bt_reset_with_cts_strap(void) {
    /* Ensure GPIO3 (GPR28) and GPIO4 (GPR29) own BT_REG_ON, BT_DEV_WAKE and CTS strap. */
    SUF_REG32(0x400AC070u) &= ~((1u << 20) | (1u << 27));
    SUF_REG32(0x400AC074u) &= ~(1u << 15);

    /* BT_REG_ON (GPIO3_20) & BT_DEV_WAKE (GPIO3_27) outputs (both LOW during reset). */
    iomux_cfg(RT_MUX_GPIO_EMC_34, 5u, RT_PAD_OUT_STD);
    iomux_cfg(RT_MUX_GPIO_EMC_41, 5u, RT_PAD_OUT_STD);
    RT_GPIO_DR_CLEAR(RT_GPIO3_BASE) = (1u << 20) | (1u << 27);
    RT_GPIO_GDIR(RT_GPIO3_BASE) |= (1u << 20) | (1u << 27);

    /* Drive GPIO_EMC_15 (GPIO4_15) LOW during 50 ms BT_REG_ON reset pulse. */
    iomux_cfg(RT_MUX_GPIO_EMC_15, 5u, RT_PAD_OUT_STD);
    RT_GPIO_DR_CLEAR(RT_GPIO4_BASE) = (1u << 15);
    RT_GPIO_GDIR(RT_GPIO4_BASE) |= (1u << 15);

    bool ready = hal_delay_ms(50u);
    if (ready) {
        RT_GPIO_DR_SET(RT_GPIO3_BASE) = (1u << 20); /* Release BT_REG_ON HIGH */
        ready = hal_delay_ms(120u);
    }
    if (!ready) RT_GPIO_DR_CLEAR(RT_GPIO3_BASE) = (1u << 20);

    /* Release GPIO_EMC_15 back to ALT2 LPUART3_CTS_B. */
    RT_GPIO_GDIR(RT_GPIO4_BASE) &= ~(1u << 15);
    iomux_cfg(RT_MUX_GPIO_EMC_15, 2u, RT_PAD_OUT_STD);
    SUF_REG32(RT_SEL_LPUART3_CTS_B) = 0u;
    return ready;
}

/* -------- SAI1 48 kHz 16-bit I2S TX/RX init -------- */
void hal_sai1_init_48k_16bit(void) {
    iomux_cfg(RT_MUX_GPIO_AD_B1_09, 3u, RT_PAD_OUT_STD); /* MCLK */
    iomux_cfg(0x401F812cu, 3u, RT_PAD_OUT_STD); /* AD_B1_12: SAI1 RX_DATA00 */
    SUF_REG32(0x401F8594u) = 1u;
    SUF_REG32(0x401F85acu) = 1u; /* TX_SYNC daisy */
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
    RT_SAI1_TCR2 = 3u | (1u << 26) | (1u << 25) | (1u << 24); /* MSEL=1, BCP=1, BCD=1 (master BCLK) */
    RT_SAI1_TCR3 = (1u << 16); /* TCE ch0 */
    RT_SAI1_TCR4 = (1u << 16) | (15u << 8) | (1u << 4) | (1u << 3) | (1u << 1) | (1u << 0); /* FRSZ=2, SYWD=16, MF, FSE, FSP, FSD */
    RT_SAI1_TCR5 = (15u << 24) | (15u << 16) | (15u << 8); /* WNW=16, W0W=16, FBT=15 */
    RT_SAI1_TMR = 0u;

    RT_SAI1_RCR1 = 4u;
    RT_SAI1_RCR2 = (1u << 30) | (1u << 26) | (1u << 25); /* SYNC to TX */
    RT_SAI1_RCR3 = (1u << 16); /* RCE ch0 */
    RT_SAI1_RCR4 = (1u << 16) | (15u << 8) | (1u << 4) | (1u << 3) | (1u << 1);
    RT_SAI1_RCR5 = (15u << 24) | (15u << 16) | (15u << 8);
    RT_SAI1_RMR = 2u; /* Receive first I2S slot only. */
}

/* -------- Power / Sleep / PMIC_KILL / Reboot -------- */
void hal_bq2742x_wake_pulse(void) {
    /* GPIO2_28 (GPIO_B1_12): HIGH -> LOW ~2 ms -> HIGH ~2 ms -> Hi-Z */
    iomux_cfg(RT_MUX_GPIO_B1_12, 5u, RT_PAD_OUT_STD);
    RT_GPIO_DR_SET(RT_GPIO2_BASE) = (1u << 28);
    RT_GPIO_GDIR(RT_GPIO2_BASE) |= (1u << 28);
    if (hal_delay_ms(2u)) {
        RT_GPIO_DR_CLEAR(RT_GPIO2_BASE) = (1u << 28);
        if (hal_delay_ms(2u)) {
            RT_GPIO_DR_SET(RT_GPIO2_BASE) = (1u << 28);
            (void)hal_delay_ms(2u);
        }
    }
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

    uint32_t old_clpcr = RT_CCM_CLPCR;
    uint32_t old_scr = RT_SCB_SCR;
    RT_CCM_CLPCR = (old_clpcr & ~3u) | 2u; /* STOP mode */
    RT_SCB_SCR |= RT_SCB_SCR_SLEEPDEEP;
    __DSB();
    __WFI();
    __ISB();
    RT_SCB_SCR = old_scr;
    RT_CCM_CLPCR = old_clpcr;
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

static bool hal_init_clocks_shim(void *ctx) {
    (void)ctx;
    return hal_init_clocks_and_usb_phy();
}

#if (defined(SUF_BOARD_TRNG_VERIFIED) && SUF_BOARD_TRNG_VERIFIED) || (defined(SUF_BUILD_XIP) && !defined(SUF_BUILD_MINIMAL_USB))
static void hal_entropy_init(void);
#endif
static void hal_init_peripherals_shim(void *ctx) {
    (void)ctx;
#if defined(SUF_BUILD_XIP) && !defined(SUF_HOST_TEST)
    /* Signal Google Bootloader A (SRC_GPR7 bit 2 = kBootAttemptPassed) on Slot A boot. */
    SUF_REG32(0x400F8038u) |= 0x04u;
    __DSB();
#endif
    hal_systick_init(1000u);
#if (defined(SUF_BOARD_TRNG_VERIFIED) && SUF_BOARD_TRNG_VERIFIED) || (defined(SUF_BUILD_XIP) && !defined(SUF_BUILD_MINIMAL_USB))
    hal_entropy_init();
#endif
    hal_gpio_init_buttons();
    hal_adc_init();
    hal_haptics_init();
    hal_bq2742x_wake_pulse();
    /* Initialize LPI2C1/2 only after clocks are enabled above. */
    (void)hal_i2c1_bus();
    (void)hal_i2c2_bus();
}

static uint32_t hal_millis_shim(void *ctx) {
    (void)ctx;
    return hal_millis();
}

static uint32_t hal_read_buttons_shim(void *ctx) {
    (void)ctx;
    return hal_gpio_read_buttons_active_low();
}

static bool hal_read_adc_shim(void *ctx, suf_raw_input_t *raw) {
    (void)ctx;
    return hal_adc_read_raw(raw);
}

static bool hal_uart3_init_shim(void *ctx, uint32_t baud) {
    (void)ctx;
    return hal_uart3_init(baud);
}

static int hal_uart3_rx_shim(void *ctx, uint8_t *buf, size_t cap, size_t *got) {
    (void)ctx;
    return hal_uart3_rx(buf, cap, got);
}

static bool hal_bt_reset_shim(void *ctx) {
    (void)ctx;
    return hal_bt_reset_with_cts_strap();
}

static void hal_bt_power_off_shim(void *ctx) {
    (void)ctx;
    RT_GPIO_DR_CLEAR(RT_GPIO3_BASE) = (1u << 20);
}

#if defined(SUF_BUILD_XIP) && !defined(SUF_HOST_TEST)
/* User-provisioned local Broadcom .hcd Flash slot inside Slot A (0x60080000..0x6008FFFF).
 * Written locally by SUF Studio from the user's own controller backup — never distributed. */
#define SUF_HCD_SLOT_ADDR     0x60080000u
#define SUF_HCD_SLOT_MAGIC    0x31444348u /* "HCD1" */
#define SUF_HCD_SLOT_HDR_SIZE 32u
#define SUF_HCD_SLOT_MAX_LEN  (65536u - SUF_HCD_SLOT_HDR_SIZE)

static uint32_t hal_crc32_ieee(const uint8_t *data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < len; ++i) {
        crc ^= data[i];
        for (unsigned b = 0u; b < 8u; ++b) {
            crc = (crc & 1u) ? ((crc >> 1) ^ 0xEDB88320u) : (crc >> 1);
        }
    }
    return ~crc;
}
#endif

/* Weak default checks local user-provisioned HCD1 slot on XIP, else returns false (NO_HCD). */
__attribute__((weak)) bool hal_bt_get_hcd_weak(
    void *ctx, const uint8_t **blob_out, size_t *size_out) {
    (void)ctx;
    if (blob_out != NULL) {
        *blob_out = NULL;
    }
    if (size_out != NULL) {
        *size_out = 0u;
    }
#if defined(SUF_BUILD_XIP) && !defined(SUF_HOST_TEST)
    const uint32_t *hdr = (const uint32_t *)SUF_HCD_SLOT_ADDR;
    uint32_t magic = hdr[0];
    uint32_t len = hdr[1];
    uint32_t expected_crc = hdr[2];
    if (magic == SUF_HCD_SLOT_MAGIC && len > 0u && len <= SUF_HCD_SLOT_MAX_LEN) {
        const uint8_t *payload = (const uint8_t *)(SUF_HCD_SLOT_ADDR + SUF_HCD_SLOT_HDR_SIZE);
        if (hal_crc32_ieee(payload, (size_t)len) == expected_crc) {
            if (blob_out != NULL) {
                *blob_out = payload;
            }
            if (size_out != NULL) {
                *size_out = (size_t)len;
            }
            return true;
        }
    }
#endif
    return false;
}

#if defined(SUF_BUILD_INTEGRATION) && !defined(SUF_BUILD_MINIMAL_USB)
/* Integration backend, never armed without the runtime's board verification
 * gate. Assumes SAI1 MCLK1 already routed at 12.288 MHz and stereo I2S.
 * No global DMA reset. The two channels must also be idle and unclaimed. */
static const suf_rt_dma_io_t audio_io = {
    .mux = (volatile uint32_t *)0x400ec000u,
    .errors = (volatile uint32_t *)0x400e802cu,
    .requests = (volatile uint32_t *)0x400e800cu,
    .disable = (volatile uint8_t *)0x400e801au,
    .enable = (volatile uint8_t *)0x400e801bu,
    .clear_done = (volatile uint8_t *)0x400e801cu,
    .tcd = (volatile suf_rt_tcd_t *)0x400e9000u,
};
static suf_rt_lane_t speaker, microphone;
enum { SAI_FRDE=1u, SAI_FIFO_ERROR=1u<<18, SAI_FIFO_RESET=1u<<25 };
#define SAI_ENABLED 0x90000000u

static void clock_barrier(void) { __DSB(); }
static const suf_sai_clock_io_t sai_clock_io = {
    .pll = &RT_CCM_ANALOG_PLL_AUDIO,
    .num = &SUF_REG32(RT_USB_ANALOG_BASE + 0x80u),
    .denom = &SUF_REG32(RT_USB_ANALOG_BASE + 0x90u),
    .misc2 = &SUF_REG32(RT_USB_ANALOG_BASE + 0x170u),
    .mux = &RT_CCM_CSCMR1, .div = &RT_CCM_CS1CDR,
    .gpr1 = &SUF_REG32(0x400ac004u), .ccgr5 = &RT_CCM_CCGR5,
    .wait_cycle = clock_barrier
};

static bool hal_prepare_audio_clock(void *ctx) {
    (void)ctx;
    if ((RT_SAI1_TCSR | RT_SAI1_RCSR) & SAI_ENABLED) return false;
    if (!suf_sai_clock_prepare(&sai_clock_io)) return false;
    SUF_REG32(RT_SEL_SAI1_MCLK) = 1u;
    iomux_cfg(RT_MUX_GPIO_AD_B1_09, 3u, RT_PAD_OUT_STD);
    return true;
}

static bool hal_sai1_edma_start(void *ctx, bool tx, bool rx) {
    (void)ctx;
    if (!suf_sai_clock_valid(&sai_clock_io)) return false;
    if ((!tx && !rx) || speaker.failed || microphone.failed) return false;
    bool first = !speaker.running && !microphone.running;
    if (first) {
        RT_CCM_CCGR5 |= (3u << 6);
        __DSB();
        if ((RT_SAI1_TCSR | RT_SAI1_RCSR) & SAI_ENABLED) return false;
    }
    if (tx && !suf_rt_lane_start(&speaker,&audio_io,2,false)) return false;
    if (rx && !suf_rt_lane_start(&microphone,&audio_io,3,true)) {
        if (tx) (void)suf_rt_lane_stop(&speaker,&audio_io);
        return false;
    }
    if (first) hal_sai1_init_48k_16bit();
    if (tx) RT_SAI1_TCSR = SAI_FIFO_RESET | SAI_FIFO_ERROR |
                           (microphone.count ? SAI_ENABLED : 0u);
    if (rx) RT_SAI1_RCSR = SAI_FIFO_RESET | SAI_FIFO_ERROR;
    return true;
}

static bool hal_sai1_edma_stop(void *ctx, bool tx, bool rx) {
    (void)ctx;
    bool ok = true;
    if (rx) {
        RT_SAI1_RCSR = 0u;
        if (!suf_rt_lane_stop(&microphone,&audio_io)) ok=false;
    }
    if (tx) {
        RT_SAI1_TMR = 3u;
        RT_SAI1_TCSR = microphone.running ? SAI_ENABLED : 0u;
        if (!suf_rt_lane_stop(&speaker,&audio_io)) ok=false;
    }
    if (!speaker.running && !microphone.running) RT_SAI1_TCSR = 0u;
    return ok;
}

static bool hal_submit_tx(void *ctx,uint8_t slot,const int16_t *samples,size_t frames) {
    (void)ctx;
    if (!suf_rt_lane_submit(&speaker,&audio_io,slot,(uintptr_t)samples,frames,hal_millis()))
        return false;
    RT_SAI1_TMR = 0u;
    RT_SAI1_TCSR = SAI_ENABLED | SAI_FRDE;
    return true;
}

static bool hal_submit_rx(void *ctx,uint8_t slot,int16_t *samples,size_t frames) {
    (void)ctx;
    if (!suf_rt_lane_submit(&microphone,&audio_io,slot,(uintptr_t)samples,frames,hal_millis()))
        return false;
    RT_SAI1_RCSR = SAI_ENABLED | SAI_FRDE;
    if (!speaker.count) {
        RT_SAI1_TMR = 3u;
        RT_SAI1_TCSR = SAI_ENABLED;
    }
    return true;
}

static bool hal_poll_audio(void *ctx, suf_audio_runtime_t *rt, uint32_t now) {
    (void)ctx;
    suf_rt_block_t b;
    if ((speaker.running || microphone.running) && !suf_sai_clock_valid(&sai_clock_io)) return false;
    if ((speaker.running && (RT_SAI1_TCSR & SAI_FIFO_ERROR)) ||
        (microphone.running && (RT_SAI1_RCSR & SAI_FIFO_ERROR))) return false;
    int event = suf_rt_lane_poll(&speaker,&audio_io,now,&b);
    if (event < 0) return false;
    if (event) suf_audio_runtime_on_dma_tx_done(rt,b.slot,b.frames);
    event = suf_rt_lane_poll(&microphone,&audio_io,now,&b);
    if (event < 0) return false;
    if (event) suf_audio_runtime_on_dma_rx_done(rt,b.slot,b.frames);
    return true;
}

static void hal_sai_clean(void *ctx, const void *addr, size_t bytes) {
    (void)ctx;
    SCB_CleanDCache_by_Addr((uint32_t *)(uintptr_t)addr, (int32_t)bytes);
}

static void hal_sai_invalidate(void *ctx, void *addr, size_t bytes) {
    (void)ctx;
    SCB_InvalidateDCache_by_Addr(addr, (int32_t)bytes);
}

static const suf_sai_dma_ops_t g_hal_sai1_edma_ops = {
    .ctx = NULL,
    .start = hal_sai1_edma_start,
    .stop = hal_sai1_edma_stop,
    .clean_dcache = hal_sai_clean,
    .invalidate_dcache = hal_sai_invalidate,
    .submit_tx = hal_submit_tx,
    .submit_rx = hal_submit_rx
};
#endif

static void hal_usb_init_shim(
    void *ctx,
    suf_usb_ctx_t *usb,
    suf_settings_t *settings,
    suf_profile_runtime_t *rt,
    suf_vendor_ctx_t *vendor,
    suf_haptics_ctx_t *haptics,
    suf_audio_manager_t *audio,
    suf_audio_runtime_t *audio_rt) {
    (void)ctx;
    suf_usb_init(usb, settings, rt, vendor, haptics, audio);
    if (audio_rt != NULL) {
        suf_usb_attach_audio_runtime(usb, audio_rt);
    }
}

static void hal_usb_task_shim(void *ctx, suf_usb_ctx_t *usb, uint32_t now_ms) {
    (void)ctx;
    suf_usb_task(usb, now_ms);
}

static void hal_usb_send_input_shim(
    void *ctx, suf_usb_ctx_t *usb, const suf_input_state_t *state, uint32_t now_ms) {
    (void)ctx;
    suf_usb_send_input(usb, state, now_ms);
}

static void hal_usb_reenum_shim(void *ctx, suf_usb_ctx_t *usb, uint32_t now_ms) {
    (void)ctx;
    suf_usb_request_reenum(usb, now_ms);
}

static void hal_enter_stop_sleep_shim(void *ctx) {
    (void)ctx;
    hal_enter_stop_sleep();
}

static void hal_reboot_normal_shim(void *ctx) {
    (void)ctx;
#if defined(SUF_BUILD_RAM) && !defined(SUF_HOST_TEST)
    /* Signal Google Bootloader A (SRC_GPR7 bit 0 = kSwitchToAppA) to boot Slot A. */
    SUF_REG32(0x400F8038u) = 0x01u;
    __DSB();
#endif
    hal_reboot_normal();
}

static void hal_reboot_sdp_shim(void *ctx) {
    (void)ctx;
#if !defined(SUF_HOST_TEST)
    typedef struct {
        uint32_t version;
        const char *copyright;
        void (*run_bootloader)(void *arg);
    } suf_rom_boot_entry_t;
    const suf_rom_boot_entry_t *tree = *(const suf_rom_boot_entry_t *const *)RT_ROM_API_TREE;
    if (tree != NULL && tree->run_bootloader != NULL) {
        uint32_t arg = 0xEB100000u; /* BootROM USB HID SDP */
        __disable_irq();
        SUF_REG32(0x402E0140u) &= ~1u; /* USB1_USBCMD RS=0 disconnect before ROM SDP */
        __DSB();
        tree->run_bootloader(&arg);
    }
#endif
}

#if defined(SUF_BUILD_RAM) && !defined(SUF_HOST_TEST)
typedef struct {
    uint32_t version;
    int32_t (*init)(uint32_t instance, void *config);
    int32_t (*program)(uint32_t instance, void *config, uint32_t dst_addr, const uint32_t *src);
    int32_t (*erase_all)(uint32_t instance, void *config);
    int32_t (*erase)(uint32_t instance, void *config, uint32_t start, uint32_t length);
    int32_t (*read)(uint32_t instance, void *config, uint32_t *dst, uint32_t addr, uint32_t length);
} suf_rom_flexspi_nor_t;

typedef struct {
    uint32_t version;
    const char *copyright;
    void (*run_bootloader)(void *arg);
    const uint32_t *reserved0;
    const suf_rom_flexspi_nor_t *flexspi_nor;
} suf_rom_api_tree_t;

/* get_config sits at index 9 (+0x24) in MIMXRT1060 flexspi_nor_driver_interface_t. */
typedef struct {
    uint32_t version;
    int32_t (*init)(uint32_t instance, void *config);
    int32_t (*program)(uint32_t instance, void *config, uint32_t dst_addr, const uint32_t *src);
    int32_t (*erase_all)(uint32_t instance, void *config);
    int32_t (*erase)(uint32_t instance, void *config, uint32_t start, uint32_t length);
    int32_t (*read)(uint32_t instance, void *config, uint32_t *dst, uint32_t addr, uint32_t length);
    void (*clear_cache)(uint32_t instance);
    int32_t (*xfer)(uint32_t instance, void *xfer);
    int32_t (*update_lut)(uint32_t instance, uint32_t seq_index, const uint32_t *lut_base, uint32_t seq_number);
    int32_t (*get_config)(uint32_t instance, void *config, uint32_t *option);
} suf_rom_flexspi_nor_full_t;

static uint32_t g_nor_cfg_words[128] __attribute__((section(".ocram_dma"))); /* 512-byte flexspi_nor_config_t */
static bool g_nor_cfg_ready = false;

static int hal_nor_ensure_init(const suf_rom_flexspi_nor_full_t **out_nor) {
    const suf_rom_api_tree_t *tree = *(const suf_rom_api_tree_t *const *)RT_ROM_API_TREE;
    if (tree == NULL || tree->flexspi_nor == NULL) {
        return -1;
    }
    const suf_rom_flexspi_nor_full_t *nor = (const suf_rom_flexspi_nor_full_t *)tree->flexspi_nor;
    if (!g_nor_cfg_ready) {
        uint32_t opt[2] = {0xC0000006u, 0u}; /* QuadSPI NOR 100 MHz */
        if (nor->get_config(0u, g_nor_cfg_words, opt) != 0) {
            opt[0] = 0xC0000000u; /* Fallback 30 MHz */
            if (nor->get_config(0u, g_nor_cfg_words, opt) != 0) {
                return -1;
            }
        }
        if (nor->init(0u, g_nor_cfg_words) != 0) {
            return -1;
        }
        g_nor_cfg_ready = true;
    }
    *out_nor = nor;
    return 0;
}

static int hal_nor_read_shim(void *ctx, uint32_t offset, uint8_t *dst, size_t len) {
    (void)ctx;
    if (offset == 0xFFFFFFFFu && dst != NULL && len >= 20u) {
        /* Read-only diagnostic: HAB status + Bootloader A validator rc + SRC_GPR6/7 + Slot A[0..1]. */
        const suf_rom_flexspi_nor_full_t *nor = NULL;
        (void)hal_nor_ensure_init(&nor);
        typedef uint32_t (*hab_report_status_fn)(uint8_t *cfg, uint8_t *state);
        typedef uint8_t (*bl_a_validate_fn)(uint32_t addr);
        hab_report_status_fn report_status = *(const hab_report_status_fn *)0x00200324u;
        uint8_t cfg = 0xCCu, state = 0xCCu;
        uint32_t hab_rc = report_status ? report_status(&cfg, &state) : 0u;
        uint8_t val_rc = ((bl_a_validate_fn)0x6080200Du)(0x60040000u);
        dst[0] = (uint8_t)hab_rc;
        dst[1] = cfg;
        dst[2] = state;
        dst[3] = val_rc;
        uint32_t gpr6 = SUF_REG32(0x400F8034u);
        uint32_t gpr7 = SUF_REG32(0x400F8038u);
        uint32_t w0 = SUF_REG32(0x60040000u);
        uint32_t w1 = SUF_REG32(0x60040004u);
        memcpy(dst + 4u, &gpr6, 4u);
        memcpy(dst + 8u, &gpr7, 4u);
        memcpy(dst + 12u, &w0, 4u);
        memcpy(dst + 16u, &w1, 4u);
        return 0;
    }
    if (dst == NULL || len == 0u || len > 56u || (offset & 3u) != 0u) {
        return -1;
    }
    const suf_rom_flexspi_nor_full_t *nor = NULL;
    if (hal_nor_ensure_init(&nor) != 0) {
        return -1;
    }
    uint32_t tmp[16];
    uint32_t aligned_len = (uint32_t)((len + 3u) & ~3u);
    if (nor->read(0u, g_nor_cfg_words, tmp, offset, aligned_len) != 0) {
        return -1;
    }
    memcpy(dst, tmp, len);
    return 0;
}

static int hal_nor_erase_4k_shim(void *ctx, uint32_t offset) {
    (void)ctx;
    /* Hard hardware lock: ONLY Application Slot A (0x040000..0x7FFFFF). */
    if (offset < 0x040000u || offset >= 0x800000u || (offset & 0xFFFu) != 0u) {
        return -1;
    }
    const suf_rom_flexspi_nor_full_t *nor = NULL;
    if (hal_nor_ensure_init(&nor) != 0) {
        return -1;
    }
    int32_t st = nor->erase(0u, g_nor_cfg_words, offset, 4096u);
    nor->clear_cache(0u);
    return (st == 0) ? 0 : -1;
}

static uint32_t g_nor_prog_tmp[64] __attribute__((section(".ocram_dma")));

static int hal_nor_prog_page_shim(void *ctx, uint32_t offset, const uint8_t *page256) {
    (void)ctx;
    if (page256 == NULL || offset < 0x040000u || offset > (0x800000u - 256u) || (offset & 0xFFu) != 0u) {
        return -1;
    }
    const suf_rom_flexspi_nor_full_t *nor = NULL;
    if (hal_nor_ensure_init(&nor) != 0) {
        return -1;
    }
    memcpy(g_nor_prog_tmp, page256, 256u);
    int32_t st = nor->program(0u, g_nor_cfg_words, offset, g_nor_prog_tmp);
    nor->clear_cache(0u);
    return (st == 0) ? 0 : -1;
}
#endif

/* Only a board-validated build can touch the RNG. No implicit clock
 * changes in normal USB, BLE or integration images. */
#if (defined(SUF_BOARD_TRNG_VERIFIED) && SUF_BOARD_TRNG_VERIFIED) || (defined(SUF_BUILD_XIP) && !defined(SUF_BUILD_MINIMAL_USB))
static uint32_t hal_entropy_reg(void *ctx, unsigned off) {
    (void)ctx;
    return SUF_REG32(0x400CC000u + off);
}
static void hal_entropy_write(void *ctx, unsigned off, uint32_t value) {
    (void)ctx;
    SUF_REG32(0x400CC000u + off) = value;
}
static bool trng_ready;
static void hal_entropy_init(void) {
    RT_CCM_CCGR6 |= 3u << 12;
    __DSB();
    trng_ready = (RT_CCM_CCGR6 & (3u << 12)) == (3u << 12) &&
        suf_trng_configure(hal_entropy_reg, hal_entropy_write, NULL);
}
static bool hal_entropy(void *ctx, uint8_t *dst, size_t len) {
    bool clocked = (RT_CCM_CCGR6 & (3u << 12)) == (3u << 12);
    return suf_trng_take(trng_ready && clocked ? hal_entropy_reg : NULL, ctx, dst, len);
}
#endif

static const suf_board_ops_t g_hal_board_ops = {
    .ctx = NULL,
    .init_clocks = hal_init_clocks_shim,
    .init_peripherals = hal_init_peripherals_shim,
    .millis = hal_millis_shim,
    .read_buttons = hal_read_buttons_shim,
    .read_adc = hal_read_adc_shim,
    .i2c1 = &g_i2c1,
    .i2c2 = &g_i2c2,
    .bt_ops = {
        .ctx = NULL,
        .uart_init = hal_uart3_init_shim,
        .uart_rx = hal_uart3_rx_shim,
        .uart_tx = hal_uart3_tx,
        .reset_radio = hal_bt_reset_shim,
        .power_off_radio = hal_bt_power_off_shim,
        .get_hcd = hal_bt_get_hcd_weak,
#if (defined(SUF_BOARD_TRNG_VERIFIED) && SUF_BOARD_TRNG_VERIFIED) || (defined(SUF_BUILD_XIP) && !defined(SUF_BUILD_MINIMAL_USB))
        .get_entropy = hal_entropy
#else
        .get_entropy = NULL /* Fail-closed until board TRNG is verified. */
#endif
    },
#if defined(SUF_BUILD_INTEGRATION) && !defined(SUF_BUILD_MINIMAL_USB)
    .sai_ops = &g_hal_sai1_edma_ops,
    .prepare_audio_clock = hal_prepare_audio_clock,
    .poll_audio = hal_poll_audio,
#else
    .sai_ops = NULL,
#endif
    .nor_ops = NULL,
    .nor_policy = NULL,
#if defined(SUF_BUILD_INTEGRATION)
    .set_haptics_pwm = hal_motor_update,
#else
    .set_haptics_pwm = NULL,
#endif
    .usb_init = hal_usb_init_shim,
    .usb_task = hal_usb_task_shim,
    .usb_send_input = hal_usb_send_input_shim,
    .usb_reenum = hal_usb_reenum_shim,
    .enter_stop_sleep = hal_enter_stop_sleep_shim,
    .reboot_normal = hal_reboot_normal_shim,
    .reboot_sdp = hal_reboot_sdp_shim,
#if defined(SUF_BUILD_RAM) && !defined(SUF_HOST_TEST)
    .nor_read = hal_nor_read_shim,
    .nor_erase_4k = hal_nor_erase_4k_shim,
    .nor_prog_page = hal_nor_prog_page_shim,
#else
    .nor_read = NULL,
    .nor_erase_4k = NULL,
    .nor_prog_page = NULL,
#endif
    .audio_hw_verified = false,
    .haptics_hw_verified = false,
#if defined(SUF_BUILD_MINIMAL_USB)
    .bt_enabled = false,
#else
    .bt_enabled = true,
#endif
    .bt_default_mode = SUF_BT_MODE_CLASSIC
};

const suf_board_ops_t *hal_rt1061_board_ops(void) {
    return &g_hal_board_ops;
}

void hal_reboot_normal(void) {
    __disable_irq();
    __DSB();
    RT_SCB_AIRCR = RT_SCB_AIRCR_VECTKEY | RT_SCB_AIRCR_SYSRESET;
    for (;;) {}
}
