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
#define SUF_IVT_SELF_ADDR 0x60040000u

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
    .info = "SUF-0.1.0-rt1061-xip",
    .footer = 0x4786CD88u
};
#else
#define SUF_IVT_SELF_ADDR 0x20000400u
#endif

__attribute__((section(".ivt"), used))
const suf_ivt_t g_suf_ivt = {
    .header    = 0x412000D1u,
    .entry     = (uint32_t)Reset_Handler,
    .reserved1 = 0u,
    .dcd       = 0u,
    .boot_data = 0u,
    .self_addr = SUF_IVT_SELF_ADDR,
    .csf       = 0u, /* Unsigned image (requires ROMC session or FIELD_RETURN). */
    .reserved2 = 0u
};

/* Cortex-M7 vector table: 16 core exceptions + 128 external IRQs. */
__attribute__((section(".isr_vector"), used))
void (*const g_isr_vector[16 + 128])(void) = {
    [0]  = (void (*)(void))(&_estack),
    [1]  = Reset_Handler,
    [2]  = Default_Handler, /* NMI */
    [3]  = Default_Handler, /* HardFault */
    [4]  = Default_Handler, /* MemManage */
    [5]  = Default_Handler, /* BusFault */
    [6]  = Default_Handler, /* UsageFault */
    [11] = Default_Handler, /* SVCall */
    [14] = Default_Handler, /* PendSV */
    [15] = SysTick_Handler,
    [16 + RT_IRQ_GPIO2_0_15] = GPIO2_Combined_0_15_IRQHandler,
    [16 + RT_IRQ_USB_OTG1]   = USB_OTG1_IRQHandler,
};

void Reset_Handler(void) {
    __asm volatile("cpsid i" ::: "memory");
    RT_SCB_VTOR = (uint32_t)g_isr_vector;

    if (&_sidata != &_sdata) {
        uint32_t *src = &_sidata;
        uint32_t *dst = &_sdata;
        while (dst < &_edata) {
            *dst++ = *src++;
        }
    }

    uint32_t *bss = &_sbss;
    while (bss < &_ebss) {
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
