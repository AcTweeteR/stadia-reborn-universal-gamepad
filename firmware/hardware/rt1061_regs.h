/* SPDX-License-Identifier: MIT */
#ifndef SUF_RT1061_REGS_H
#define SUF_RT1061_REGS_H

#include <stdint.h>

#define SUF_REG32(addr) (*(volatile uint32_t *)(uintptr_t)(addr))
#define SUF_REG16(addr) (*(volatile uint16_t *)(uintptr_t)(addr))
#define SUF_REG8(addr)  (*(volatile uint8_t  *)(uintptr_t)(addr))

/* -------- Cortex-M7 Core Peripherals -------- */
#define RT_SYSTICK_BASE         0xE000E010u
#define RT_SYSTICK_CSR          SUF_REG32(RT_SYSTICK_BASE + 0x00u)
#define RT_SYSTICK_RVR          SUF_REG32(RT_SYSTICK_BASE + 0x04u)
#define RT_SYSTICK_CVR          SUF_REG32(RT_SYSTICK_BASE + 0x08u)

#define RT_NVIC_BASE            0xE000E100u
#define RT_NVIC_ISER(n)         SUF_REG32(RT_NVIC_BASE + 0x000u + ((uint32_t)(n) * 4u))
#define RT_NVIC_ICER(n)         SUF_REG32(RT_NVIC_BASE + 0x080u + ((uint32_t)(n) * 4u))
#define RT_NVIC_ICPR(n)         SUF_REG32(RT_NVIC_BASE + 0x180u + ((uint32_t)(n) * 4u))

#define RT_SCB_BASE             0xE000ED00u
#define RT_SCB_VTOR             SUF_REG32(RT_SCB_BASE + 0x08u)
#define RT_SCB_AIRCR            SUF_REG32(RT_SCB_BASE + 0x0Cu)
#define RT_SCB_SCR              SUF_REG32(RT_SCB_BASE + 0x10u)
#define RT_SCB_CCR              SUF_REG32(RT_SCB_BASE + 0x14u)
#define RT_SCB_CCR_DC_MSK       (1u << 16)
#define RT_SCB_AIRCR_VECTKEY    0x05FA0000u
#define RT_SCB_AIRCR_SYSRESET   (1u << 2)
#define RT_SCB_SCR_SLEEPDEEP    (1u << 2)

#define RT_SCB_DCIMVAC          SUF_REG32(0xE000EF5Cu)
#define RT_SCB_DCCMVAC          SUF_REG32(0xE000EF68u)
#define RT_SCB_DCCIMVAC         SUF_REG32(0xE000EF70u)

/* Verified i.MX RT1061 IRQ numbers */
#define RT_IRQ_GPIO2_0_15       82u
#define RT_IRQ_USB_OTG2         112u
#define RT_IRQ_USB_OTG1         113u

/* -------- CCM & Analog PLLs -------- */
#define RT_CCM_BASE             0x400FC000u
#define RT_CCM_CBCDR            SUF_REG32(RT_CCM_BASE + 0x14u)
#define RT_CCM_CBCMR            SUF_REG32(RT_CCM_BASE + 0x18u)
#define RT_CCM_CSCMR1           SUF_REG32(RT_CCM_BASE + 0x1Cu)
#define RT_CCM_CSCMR2           SUF_REG32(RT_CCM_BASE + 0x20u)
#define RT_CCM_CSCDR1           SUF_REG32(RT_CCM_BASE + 0x24u)
#define RT_CCM_CS1CDR           SUF_REG32(RT_CCM_BASE + 0x28u)
#define RT_CCM_CLPCR            SUF_REG32(RT_CCM_BASE + 0x54u)
#define RT_CCM_CCGR0            SUF_REG32(RT_CCM_BASE + 0x68u)
#define RT_CCM_CCGR1            SUF_REG32(RT_CCM_BASE + 0x6Cu)
#define RT_CCM_CCGR2            SUF_REG32(RT_CCM_BASE + 0x70u)
#define RT_CCM_CCGR3            SUF_REG32(RT_CCM_BASE + 0x74u)
#define RT_CCM_CCGR4            SUF_REG32(RT_CCM_BASE + 0x78u)
#define RT_CCM_CCGR5            SUF_REG32(RT_CCM_BASE + 0x7Cu)
#define RT_CCM_CCGR6            SUF_REG32(RT_CCM_BASE + 0x80u)

#define RT_USB_ANALOG_BASE      0x400D8000u
#define RT_CCM_ANALOG_PLL_USB1  SUF_REG32(RT_USB_ANALOG_BASE + 0x10u)
#define RT_CCM_ANALOG_PLL_AUDIO SUF_REG32(RT_USB_ANALOG_BASE + 0x70u)
#define RT_USB_ANALOG_DIGPROG   SUF_REG32(RT_USB_ANALOG_BASE + 0x260u) /* 0x006C0000 = 106XA0 */

#define RT_USBPHY1_BASE         0x400D9000u
#define RT_USBPHY1_PWD          SUF_REG32(RT_USBPHY1_BASE + 0x00u)
#define RT_USBPHY1_CTRL         SUF_REG32(RT_USBPHY1_BASE + 0x30u)
#define RT_USBPHY1_CTRL_SET     SUF_REG32(RT_USBPHY1_BASE + 0x34u)
#define RT_USBPHY1_CTRL_CLR     SUF_REG32(RT_USBPHY1_BASE + 0x38u)

#define RT_USB1_BASE            0x402E0000u
#define RT_USB2_BASE            0x402E0200u

/* -------- SRC / GPC / PGC -------- */
#define RT_SRC_BASE             0x400F8000u
#define RT_SRC_GPR7             SUF_REG32(0x400F8038u) /* Boot slot selector (2 = Slot B) */

#define RT_GPC_BASE             0x400F4000u
#define RT_GPC_CNTR             SUF_REG32(RT_GPC_BASE + 0x00u)
#define RT_GPC_IMR1             SUF_REG32(RT_GPC_BASE + 0x08u)
#define RT_GPC_IMR2             SUF_REG32(RT_GPC_BASE + 0x0Cu)
#define RT_GPC_IMR3             SUF_REG32(RT_GPC_BASE + 0x10u)
#define RT_GPC_IMR4             SUF_REG32(RT_GPC_BASE + 0x14u)
#define RT_PGC_CPU_CTRL         SUF_REG32(0x400F42A0u) /* Keep 0 on STOP so DTCM survives */

/* -------- IOMUXC & GPR -------- */
#define RT_IOMUXC_GPR_GPR17     SUF_REG32(0x400AC044u) /* FlexRAM bank config */
#define RT_IOMUXC_PAD_OFF       0x1F0u                 /* SW_PAD_CTL = SW_MUX_CTL + 0x1F0 */
#define RT_PAD_BTN_PULLUP       0xF0B0u                /* 100k pull-up, hysteresis, keeper off */
#define RT_PAD_HIZ_ANALOG       0x0000u                /* Analog input Hi-Z */
#define RT_PAD_I2C_OD           0xD8B0u                /* Open-drain, 22k pull-up, slew fast */
#define RT_PAD_OUT_STD          0x10B0u                /* Standard push-pull output */

/* Verified MUX registers */
#define RT_MUX_GPIO_EMC_00      0x401F8014u /* L1 (GPIO4_00) */
#define RT_MUX_GPIO_EMC_01      0x401F8018u /* R1 (GPIO4_01) */
#define RT_MUX_GPIO_EMC_02      0x401F801Cu /* PMIC_KILL high (GPIO4_02) */
#define RT_MUX_GPIO_EMC_03      0x401F8020u /* PMIC_KILL low (GPIO4_03) */
#define RT_MUX_GPIO_EMC_13      0x401F8048u /* LPUART3_TX (ALT2) */
#define RT_MUX_GPIO_EMC_14      0x401F804Cu /* LPUART3_RX (ALT2) */
#define RT_MUX_GPIO_EMC_15      0x401F8050u /* LPUART3_CTS_B (ALT2) / BT strap (GPIO4_15 ALT5) */
#define RT_MUX_GPIO_EMC_16      0x401F8054u /* LPUART3_RTS_B (ALT2) */
#define RT_MUX_GPIO_EMC_34      0x401F809Cu /* BT_REG_ON (GPIO3_20) */
#define RT_MUX_GPIO_EMC_41      0x401F80B8u /* BT_DEV_WAKE (GPIO3_27) */

#define RT_MUX_GPIO_AD_B0_00    0x401F80BCu /* L3 (GPIO1_00) */
#define RT_MUX_GPIO_AD_B0_02    0x401F80C4u /* R3 (GPIO1_02) */

#define RT_MUX_GPIO_AD_B1_00    0x401F80FCu /* LPI2C1_SCL (ALT3) */
#define RT_MUX_GPIO_AD_B1_01    0x401F8100u /* LPI2C1_SDA (ALT3) */
#define RT_MUX_GPIO_AD_B1_03    0x401F8108u /* R2 ADC1_IN8 */
#define RT_MUX_GPIO_AD_B1_04    0x401F810Cu /* RX ADC1_IN9 */
#define RT_MUX_GPIO_AD_B1_05    0x401F8110u /* RY ADC1_IN10 */
#define RT_MUX_GPIO_AD_B1_06    0x401F8114u /* LX ADC1_IN11 */
#define RT_MUX_GPIO_AD_B1_07    0x401F8118u /* LY ADC1_IN12 */
#define RT_MUX_GPIO_AD_B1_08    0x401F811Cu /* L2 ADC1_IN13 */
#define RT_MUX_GPIO_AD_B1_09    0x401F8120u /* SAI1_MCLK (ALT3) */
#define RT_MUX_GPIO_AD_B1_13    0x401F8130u /* SAI1_TX_DATA00 (ALT3) */
#define RT_MUX_GPIO_AD_B1_14    0x401F8134u /* SAI1_TX_BCLK (ALT3) */
#define RT_MUX_GPIO_AD_B1_15    0x401F8138u /* SAI1_TX_SYNC (ALT3) */

#define RT_MUX_GPIO_B0_00       0x401F813Cu /* A (GPIO2_00) */
#define RT_MUX_GPIO_B0_01       0x401F8140u /* B (GPIO2_01) */
#define RT_MUX_GPIO_B0_02       0x401F8144u /* X (GPIO2_02) */
#define RT_MUX_GPIO_B0_03       0x401F8148u /* Y (GPIO2_03) */
#define RT_MUX_GPIO_B0_04       0x401F814Cu /* LPI2C2_SCL (ALT2) */
#define RT_MUX_GPIO_B0_05       0x401F8150u /* LPI2C2_SDA (ALT2) */
#define RT_MUX_GPIO_B0_10       0x401F8164u /* Hall enable active-LOW (GPIO2_10) */
#define RT_MUX_GPIO_B0_11       0x401F8168u /* Stadia (GPIO2_11) */
#define RT_MUX_GPIO_B0_12       0x401F816Cu /* Options (GPIO2_12) */
#define RT_MUX_GPIO_B0_13       0x401F8170u /* Menu (GPIO2_13) */
#define RT_MUX_GPIO_B0_14       0x401F8174u /* Assistant (GPIO2_14) */
#define RT_MUX_GPIO_B0_15       0x401F8178u /* Capture (GPIO2_15) */

#define RT_MUX_GPIO_B1_00       0x401F817Cu /* Rumble L EN active-LOW (GPIO2_16) */
#define RT_MUX_GPIO_B1_01       0x401F8180u /* Rumble R EN active-LOW (GPIO2_17) */
#define RT_MUX_GPIO_B1_12       0x401F81ACu /* BQ2742X wake pulse (GPIO2_28) */
#define RT_MUX_GPIO_B1_14       0x401F81B4u /* FLEXPWM4_PWMA02 (ALT1) */
#define RT_MUX_GPIO_B1_15       0x401F81B8u /* FLEXPWM4_PWMA03 (ALT1) */

#define RT_MUX_GPIO_SD_B1_00    0x401F81D4u /* D-Pad Up (GPIO3_00) */
#define RT_MUX_GPIO_SD_B1_01    0x401F81D8u /* D-Pad Down (GPIO3_01) */
#define RT_MUX_GPIO_SD_B1_02    0x401F81DCu /* D-Pad Left (GPIO3_02) */
#define RT_MUX_GPIO_SD_B1_03    0x401F81E0u /* D-Pad Right (GPIO3_03) */

/* Verified SELECT_INPUT registers */
#define RT_SEL_PWM4_PWMA2       0x401F849Cu
#define RT_SEL_PWM4_PWMA3       0x401F84A0u
#define RT_SEL_LPI2C1_SCL       0x401F84CCu
#define RT_SEL_LPI2C1_SDA       0x401F84D0u
#define RT_SEL_LPI2C2_SCL       0x401F84D4u
#define RT_SEL_LPI2C2_SDA       0x401F84D8u
#define RT_SEL_LPUART3_CTS_B    0x401F8534u
#define RT_SEL_LPUART3_RX       0x401F8538u
#define RT_SEL_LPUART3_TX       0x401F853Cu
#define RT_SEL_SAI1_MCLK        0x401F858Cu
#define RT_SEL_SAI1_TX_BCLK     0x401F85A8u

/* -------- GPIO1..4 -------- */
#define RT_GPIO1_BASE           0x401B8000u
#define RT_GPIO2_BASE           0x401BC000u
#define RT_GPIO3_BASE           0x401C0000u
#define RT_GPIO4_BASE           0x401C4000u

#define RT_GPIO_DR(base)        SUF_REG32((base) + 0x00u)
#define RT_GPIO_GDIR(base)      SUF_REG32((base) + 0x04u)
#define RT_GPIO_PSR(base)       SUF_REG32((base) + 0x08u)
#define RT_GPIO_ICR1(base)      SUF_REG32((base) + 0x0Cu)
#define RT_GPIO_ICR2(base)      SUF_REG32((base) + 0x10u)
#define RT_GPIO_IMR(base)       SUF_REG32((base) + 0x14u)
#define RT_GPIO_ISR(base)       SUF_REG32((base) + 0x18u)
#define RT_GPIO_DR_SET(base)    SUF_REG32((base) + 0x84u)
#define RT_GPIO_DR_CLEAR(base)  SUF_REG32((base) + 0x88u)

/* -------- ADC1 -------- */
#define RT_ADC1_BASE            0x400C4000u
#define RT_ADC1_HC0             SUF_REG32(RT_ADC1_BASE + 0x00u)
#define RT_ADC1_HS              SUF_REG32(RT_ADC1_BASE + 0x20u)
#define RT_ADC1_R0              SUF_REG32(RT_ADC1_BASE + 0x24u)
#define RT_ADC1_CFG             SUF_REG32(RT_ADC1_BASE + 0x44u)
#define RT_ADC1_GS              SUF_REG32(RT_ADC1_BASE + 0x4Cu)
#define RT_ADC1_GC              SUF_REG32(RT_ADC1_BASE + 0x48u)

/* -------- LPI2C1 / LPI2C2 -------- */
#define RT_LPI2C1_BASE          0x403F0000u
#define RT_LPI2C2_BASE          0x403F4000u
#define RT_LPI2C_MCR(b)         SUF_REG32((b) + 0x10u)
#define RT_LPI2C_MSR(b)         SUF_REG32((b) + 0x14u)
#define RT_LPI2C_MCFGR1(b)      SUF_REG32((b) + 0x24u)
#define RT_LPI2C_MCCR0(b)       SUF_REG32((b) + 0x48u)
#define RT_LPI2C_MFCR(b)        SUF_REG32((b) + 0x58u)
#define RT_LPI2C_MTDR(b)        SUF_REG32((b) + 0x60u)
#define RT_LPI2C_MRDR(b)        SUF_REG32((b) + 0x70u)

/* -------- FlexPWM4 -------- */
#define RT_PWM4_BASE            0x403E8000u
#define RT_PWM_SM_STRIDE        0x60u
#define RT_PWM_SM_INIT(sm)      SUF_REG16(RT_PWM4_BASE + ((uint32_t)(sm) * RT_PWM_SM_STRIDE) + 0x02u)
#define RT_PWM_SM_CTRL2(sm)     SUF_REG16(RT_PWM4_BASE + ((uint32_t)(sm) * RT_PWM_SM_STRIDE) + 0x04u)
#define RT_PWM_SM_CTRL(sm)      SUF_REG16(RT_PWM4_BASE + ((uint32_t)(sm) * RT_PWM_SM_STRIDE) + 0x06u)
#define RT_PWM_SM_VAL0(sm)      SUF_REG16(RT_PWM4_BASE + ((uint32_t)(sm) * RT_PWM_SM_STRIDE) + 0x0Au)
#define RT_PWM_SM_VAL1(sm)      SUF_REG16(RT_PWM4_BASE + ((uint32_t)(sm) * RT_PWM_SM_STRIDE) + 0x0Eu)
#define RT_PWM_SM_VAL2(sm)      SUF_REG16(RT_PWM4_BASE + ((uint32_t)(sm) * RT_PWM_SM_STRIDE) + 0x12u)
#define RT_PWM_SM_VAL3(sm)      SUF_REG16(RT_PWM4_BASE + ((uint32_t)(sm) * RT_PWM_SM_STRIDE) + 0x16u)
#define RT_PWM_SM_OCTRL(sm)     SUF_REG16(RT_PWM4_BASE + ((uint32_t)(sm) * RT_PWM_SM_STRIDE) + 0x22u)
/* WARNING: Only DISMAP0 (+0x2C) exists on RT1061. NEVER write DISMAP1 (+0x2E) -> BusFault! */
#define RT_PWM_SM_DISMAP0(sm)   SUF_REG16(RT_PWM4_BASE + ((uint32_t)(sm) * RT_PWM_SM_STRIDE) + 0x2Cu)
#define RT_PWM_SM_DTCNT0(sm)    SUF_REG16(RT_PWM4_BASE + ((uint32_t)(sm) * RT_PWM_SM_STRIDE) + 0x30u)
#define RT_PWM4_OUTEN           SUF_REG16(RT_PWM4_BASE + 0x180u)
#define RT_PWM4_MASK            SUF_REG16(RT_PWM4_BASE + 0x182u)
#define RT_PWM4_MCTRL           SUF_REG16(RT_PWM4_BASE + 0x188u)

/* -------- XBARA1 -------- */
#define RT_XBARA1_BASE          0x403BC000u
#define RT_XBARA1_IN_LOGIC_HIGH 0x01u
/* NXP enum encodes module 1 in bit 8 (0x100); low byte is XBAR1_OUT index. */
#define RT_XBARA1_OUT_PWM4_F0   0x13Fu
#define RT_XBARA1_OUT_PWM4_F1   0x140u
#define RT_XBARA1_OUT_PWM4_F2   0x125u
#define RT_XBARA1_OUT_PWM4_F3   0x126u

/* -------- LPUART3 -------- */
#define RT_LPUART3_BASE         0x4018C000u
#define RT_LPUART3_GLOBAL       SUF_REG32(RT_LPUART3_BASE + 0x08u)
#define RT_LPUART3_BAUD         SUF_REG32(RT_LPUART3_BASE + 0x10u)
#define RT_LPUART3_STAT         SUF_REG32(RT_LPUART3_BASE + 0x14u)
#define RT_LPUART3_CTRL         SUF_REG32(RT_LPUART3_BASE + 0x18u)
#define RT_LPUART3_DATA         SUF_REG32(RT_LPUART3_BASE + 0x1Cu)
#define RT_LPUART3_MODIR        SUF_REG32(RT_LPUART3_BASE + 0x24u)
#define RT_LPUART3_WATER        SUF_REG32(RT_LPUART3_BASE + 0x2Cu)
#define RT_LPUART3_FIFO         SUF_REG32(RT_LPUART3_BASE + 0x28u)

/* -------- SAI1 -------- */
#define RT_SAI1_BASE            0x40384000u
#define RT_SAI1_TCSR            SUF_REG32(RT_SAI1_BASE + 0x08u)
#define RT_SAI1_TCR1            SUF_REG32(RT_SAI1_BASE + 0x0Cu)
#define RT_SAI1_TCR2            SUF_REG32(RT_SAI1_BASE + 0x10u)
#define RT_SAI1_TCR3            SUF_REG32(RT_SAI1_BASE + 0x14u)
#define RT_SAI1_TCR4            SUF_REG32(RT_SAI1_BASE + 0x18u)
#define RT_SAI1_TCR5            SUF_REG32(RT_SAI1_BASE + 0x1Cu)
#define RT_SAI1_TDR0            SUF_REG32(RT_SAI1_BASE + 0x20u)
#define RT_SAI1_TMR             SUF_REG32(RT_SAI1_BASE + 0x60u)
#define RT_SAI1_RCSR            SUF_REG32(RT_SAI1_BASE + 0x88u)
#define RT_SAI1_RCR1            SUF_REG32(RT_SAI1_BASE + 0x8Cu)
#define RT_SAI1_RCR2            SUF_REG32(RT_SAI1_BASE + 0x90u)
#define RT_SAI1_RCR3            SUF_REG32(RT_SAI1_BASE + 0x94u)
#define RT_SAI1_RCR4            SUF_REG32(RT_SAI1_BASE + 0x98u)
#define RT_SAI1_RCR5            SUF_REG32(RT_SAI1_BASE + 0x9Cu)
#define RT_SAI1_RDR0            SUF_REG32(RT_SAI1_BASE + 0xA0u)
#define RT_SAI1_RMR             SUF_REG32(RT_SAI1_BASE + 0xE0u)

/* -------- BootROM HAB / SDP entry -------- */
#define RT_ROM_API_TREE         0x0020001Cu

#endif /* SUF_RT1061_REGS_H */
