/* SPDX-License-Identifier: MIT */
/* SUF DTCM RAM boot image (128 KiB DTCM at 0x20000000, unsigned IVT at +0x400). */

ENTRY(Reset_Handler)

MEMORY
{
    DTCM      (rwx) : ORIGIN = 0x20000000, LENGTH = 128K
    OCRAM_DMA (rw)  : ORIGIN = 0x20200000, LENGTH = 128K
}

_estack = ORIGIN(DTCM) + LENGTH(DTCM);

SECTIONS
{
    /* Cortex-M7 vector table at DTCM base (0x20000000). */
    .isr_vector 0x20000000 : ALIGN(512)
    {
        KEEP(*(.isr_vector))
    } > DTCM

    /* Unsigned NXP IVT at 0x20000400 (matches RT1061 BootROM / stadia-ram-hello). */
    .ivt 0x20000400 : ALIGN(4)
    {
        KEEP(*(.ivt))
    } > DTCM

    .text 0x20000440 : ALIGN(4)
    {
        *(.text*)
        *(.rodata*)
        . = ALIGN(4);
    } > DTCM

    _sidata = LOADADDR(.data);

    .data : ALIGN(4)
    {
        _sdata = .;
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > DTCM

    .bss (NOLOAD) : ALIGN(4)
    {
        _sbss = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > DTCM

    /* OCRAM DMA buffer pool — NOLOAD so suf-ram.bin stays strictly inside DTCM. */
    .ocram_dma (NOLOAD) : ALIGN(2048)
    {
        __ocram_dma_start__ = .;
        *(.ocram_dma*)
        . = ALIGN(32);
        __ocram_dma_end__ = .;
    } > OCRAM_DMA

    /DISCARD/ :
    {
        *(.ARM.exidx*)
        *(.ARM.extab*)
        *(.comment)
    }
}
