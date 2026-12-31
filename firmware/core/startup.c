/* SPDX-License-Identifier: MIT */
#include <stdint.h>
#include "../hardware/rt1061_regs.h"
#include "../hardware/hal_rt1061.h"

extern uint32_t _estack;
extern uint32_t _sidata;
extern uint32_t _sdata;
extern uint32_t _edata;
extern uint32_t _sbss;
extern uint32_t _ebss;

extern int main(void);
extern void dcd_int_handler(uint8_t rhport);

void Reset_Handler(void);
void Default_Handler(void);
void SysTick_Handler(void) __attribute__((weak, alias("Default_Handler")));
void GPIO2_Combined_0_15_IRQHandler(void);
void USB_OTG1_IRQHandler(void);

typedef struct {
    uint32_t header;    /* Big-endian bytes D1 00 20 41 -> LE 0x412000D1 */
    uint32_t entry;
    uint32_t reserved1;
    uint32_t dcd;
    uint32_t boot_data;
    uint32_t self_addr;
    uint32_t csf;
    uint32_t reserved2;
} suf_ivt_t;

#if defined(SUF_BUILD_XIP)
#define SUF_IVT_SELF_ADDR 0x60040600u

typedef struct {
    uint32_t start;
    uint32_t length;
    uint32_t plugin;
} suf_boot_data_t;

typedef struct {
    uint32_t magic;
    uint32_t build_number;
    char info[244];
    uint32_t footer;
} suf_buildinfo_t;

__attribute__((section(".buildinfo"), used))
const suf_buildinfo_t g_suf_buildinfo = {
    .magic = 0x747315A2u,
    .build_number = 1u,
    .info = "SUF-0.8.0-rt1061-xip",
    .footer = 0x4786CD88u
};

__attribute__((section(".boot_data"), used))
const suf_boot_data_t g_suf_boot_data = {
    .start  = 0x60040000u,
    .length = 0x007C0000u,
    .plugin = 0u
};

/* Minimal 4-byte empty HAB 4.2 CSF header (D4 00 04 42) at IVT+0x30 so Google
 * Bootloader A (0x6080200C -> 0x60801F5C) accepts Slot A on FIELD_RETURN. */
__attribute__((section(".csf"), used))
const uint32_t g_suf_csf_empty = 0x420400D4u;
#else
#define SUF_IVT_SELF_ADDR 0x20000400u
#endif

__attribute__((section(".ivt"), used))
const suf_ivt_t g_suf_ivt = {
    .header    = 0x412000D1u,
#if defined(SUF_BUILD_XIP)
    .entry     = 0x60040000u,
    .reserved1 = 0u,
    .dcd       = 0u,
    .boot_data = 0x60040620u,
    .self_addr = SUF_IVT_SELF_ADDR,
    .csf       = 0x60040630u,
#else
    .entry     = (uint32_t)Reset_Handler,
    .reserved1 = 0u,
    .dcd       = 0u,
    .boot_data = 0u,
    .self_addr = SUF_IVT_SELF_ADDR,
    .csf       = 0u,
#endif
    .reserved2 = 0u
};

/* Cortex-M7 vector table: 16 core exceptions + 158 external IRQs. */
__attribute__((section(".isr_vector"), used))
void (*const g_isr_vector[16 + 158])(void) = {
    [0]  = (void (*)(void))(&_estack),
    [1]  = Reset_Handler,
    [2]  = Default_Handler, /* NMI */
    [3]  = Default_Handler, /* HardFault */
    [4]  = Default_Handler, /* MemManage */
    [5]  = Default_Handler, /* BusFault */
    [6]  = Default_Handler, /* UsageFault */
#if defined(SUF_BUILD_XIP)
    [7]  = (void (*)(void))(SUF_IVT_SELF_ADDR), /* Google Bootloader A IVT pointer */
#endif
    [11] = Default_Handler, /* SVCall */
    [12] = Default_Handler, /* DebugMonitor */
    [14] = Default_Handler, /* PendSV */
    [15] = SysTick_Handler,
    [16 ... 97] = Default_Handler,
    [99 ... 128] = Default_Handler,
    [130 ... 173] = Default_Handler,
    [16 + RT_IRQ_GPIO2_0_15] = GPIO2_Combined_0_15_IRQHandler,
    [16 + RT_IRQ_USB_OTG1]   = USB_OTG1_IRQHandler,
};

/* A loader may branch directly to the IVT entry with a borrowed stack. */
__attribute__((naked)) void Reset_Handler(void) {
    __asm volatile("cpsid i\n"
                   "ldr r0, =_estack\n"
                   "msr msp, r0\n"
                   "movs r0, #0\n"
                   "msr control, r0\n"
                   "isb\n"
                   "b suf_start");
}

__attribute__((used, noreturn)) static void suf_start(void) {
    RT_SYSTICK_CSR = 0u;
    SUF_REG32(RT_SCB_BASE + 4u) = (1u << 25) | (1u << 27);
    for (unsigned bank = 0; bank < 5; ++bank) {
        RT_NVIC_ICER(bank) = UINT32_MAX;
        RT_NVIC_ICPR(bank) = UINT32_MAX;
    }
    __asm volatile("dsb\nisb" ::: "memory");
#if defined(SUF_BUILD_XIP)
    /* Disable Bootloader A's MPU and I/D caches so EHCI DMA in OCRAM is coherent. */
    SUF_REG32(0xE000ED94u) = 0u; /* MPU_CTRL = 0 */
    if (SUF_REG32(0xE000ED14u) & (1u << 16)) {
        /* Clean & invalidate all D-Cache sets/ways before disabling DC bit. */
        SUF_REG32(0xE000ED84u) = 0u; /* CSSELR = L1 Data */
        __asm volatile("dsb" ::: "memory");
        uint32_t ccsidr = SUF_REG32(0xE000ED80u);
        uint32_t sets = ((ccsidr >> 13) & 0x7FFFu) + 1u;
        uint32_t ways = ((ccsidr >> 3) & 0x3FFu) + 1u;
        for (uint32_t s = 0; s < sets; ++s) {
            for (uint32_t w = 0; w < ways; ++w) {
                SUF_REG32(0xE000EF74u) = (w << 30) | (s << 5); /* DCCISW */
            }
        }
        __asm volatile("dsb" ::: "memory");
        SUF_REG32(0xE000ED14u) &= ~(1u << 16); /* SCB_CCR.DC = 0 */
        __asm volatile("dsb\nisb" ::: "memory");
    }
    if (SUF_REG32(0xE000ED14u) & (1u << 17)) {
        SUF_REG32(0xE000ED14u) &= ~(1u << 17); /* SCB_CCR.IC = 0 */
        SUF_REG32(0xE000EF50u) = 0u;           /* ICIALLU */
        __asm volatile("dsb\nisb" ::: "memory");
    }
#endif
    RT_SCB_VTOR = (uint32_t)g_isr_vector;

    __asm volatile("dsb\nisb" ::: "memory");
    if ((uintptr_t)&_sidata != (uintptr_t)&_sdata) {
        uint32_t *src = &_sidata;
        uint32_t *dst = &_sdata;
        while ((uintptr_t)dst < (uintptr_t)&_edata) {
            *dst++ = *src++;
        }
    }

    uint32_t *bss = &_sbss;
    while ((uintptr_t)bss < (uintptr_t)&_ebss) {
        *bss++ = 0u;
    }

    hal_ocram_dma_init();
    __asm volatile("dsb 0xF\nisb 0xF\ncpsie i" ::: "memory");

    (void)main();
    for (;;) {
        __asm volatile("wfi" ::: "memory");
    }
}

void Default_Handler(void) {
    for (;;) {
        __asm volatile("wfi" ::: "memory");
    }
}

void GPIO2_Combined_0_15_IRQHandler(void) {
    RT_GPIO_ISR(RT_GPIO2_BASE) = RT_GPIO_ISR(RT_GPIO2_BASE);
}

void USB_OTG1_IRQHandler(void) {
    dcd_int_handler(0u);
}
