/* SPDX-License-Identifier: MIT */
/* Minimal freestanding CMSIS/NXP shim for TinyUSB ci_hs_imxrt.h / dcd_ci_hs.c. */
#ifndef FSL_DEVICE_REGISTERS_H_
#define FSL_DEVICE_REGISTERS_H_

#include <stdint.h>
#include "rt1061_regs.h"

#define MIMXRT1061_SERIES
#define FSL_FEATURE_SOC_USBHS_COUNT 2

#define USB1_BASE       RT_USB1_BASE
#define USB2_BASE       RT_USB2_BASE
#define USBPHY1_BASE    RT_USBPHY1_BASE
#define USB_ANALOG_BASE RT_USB_ANALOG_BASE

typedef int32_t IRQn_Type;
#define USB_OTG2_IRQn ((IRQn_Type)RT_IRQ_USB_OTG2)
#define USB_OTG1_IRQn ((IRQn_Type)RT_IRQ_USB_OTG1)

static inline void __DSB(void) { __asm volatile("dsb 0xF" ::: "memory"); }
static inline void __ISB(void) { __asm volatile("isb 0xF" ::: "memory"); }
static inline void __DMB(void) { __asm volatile("dmb 0xF" ::: "memory"); }
static inline void __WFI(void) { __asm volatile("wfi" ::: "memory"); }
static inline void __disable_irq(void) { __asm volatile("cpsid i" ::: "memory"); }
static inline void __enable_irq(void)  { __asm volatile("cpsie i" ::: "memory"); }

static inline void NVIC_EnableIRQ(IRQn_Type irqn) {
    if (irqn >= 0) {
        uint32_t n = (uint32_t)irqn;
        RT_NVIC_ISER(n >> 5) = 1u << (n & 31u);
    }
}

static inline void NVIC_DisableIRQ(IRQn_Type irqn) {
    if (irqn >= 0) {
        uint32_t n = (uint32_t)irqn;
        RT_NVIC_ICER(n >> 5) = 1u << (n & 31u);
        __DSB();
        __ISB();
    }
}

static inline void SCB_CleanDCache_by_Addr(uint32_t *addr, int32_t dsize) {
    if ((RT_SCB_CCR & RT_SCB_CCR_DC_MSK) == 0u || dsize <= 0) {
        __DSB();
        return;
    }
    uintptr_t a = (uintptr_t)addr & ~31u;
    int32_t sz = dsize + (int32_t)((uintptr_t)addr & 31u);
    __DSB();
    while (sz > 0) {
        RT_SCB_DCCMVAC = (uint32_t)a;
        a += 32u;
        sz -= 32;
    }
    __DSB();
    __ISB();
}

static inline void SCB_InvalidateDCache_by_Addr(void *addr, int32_t dsize) {
    if ((RT_SCB_CCR & RT_SCB_CCR_DC_MSK) == 0u || dsize <= 0) {
        __DSB();
        return;
    }
    uintptr_t a = (uintptr_t)addr & ~31u;
    int32_t sz = dsize + (int32_t)((uintptr_t)addr & 31u);
    __DSB();
    while (sz > 0) {
        RT_SCB_DCIMVAC = (uint32_t)a;
        a += 32u;
        sz -= 32;
    }
    __DSB();
    __ISB();
}

static inline void SCB_CleanInvalidateDCache_by_Addr(uint32_t *addr, int32_t dsize) {
    if ((RT_SCB_CCR & RT_SCB_CCR_DC_MSK) == 0u || dsize <= 0) {
        __DSB();
        return;
    }
    uintptr_t a = (uintptr_t)addr & ~31u;
    int32_t sz = dsize + (int32_t)((uintptr_t)addr & 31u);
    __DSB();
    while (sz > 0) {
        RT_SCB_DCCIMVAC = (uint32_t)a;
        a += 32u;
        sz -= 32;
    }
    __DSB();
    __ISB();
}

#endif /* FSL_DEVICE_REGISTERS_H_ */
