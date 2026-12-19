/* SPDX-License-Identifier: MIT */
/* SUF Application Slot A (XIP NOR Flash at 0x60040000). */

ENTRY(Reset_Handler)

MEMORY
{
    FLASH     (rx)  : ORIGIN = 0x60040000, LENGTH = 7936K
    DTCM      (rwx) : ORIGIN = 0x20000000, LENGTH = 128K
    OCRAM_DMA (rw)  : ORIGIN = 0x20200000, LENGTH = 128K
}

_estack = ORIGIN(DTCM) + LENGTH(DTCM);

SECTIONS
{
    /* NXP IVT header at Slot A + 0x0000 (0x60040000). */
    .ivt 0x60040000 : ALIGN(4)
    {
        KEEP(*(.ivt))
    } > FLASH

    /* Google BuildInfo block at Slot A + 0x0400 (0x60040400). */
    .buildinfo 0x60040400 : ALIGN(4)
    {
        KEEP(*(.buildinfo))
    } > FLASH

    /* Cortex-M7 interrupt vector table at Slot A + 0x0800 (0x60040800). */
    .isr_vector 0x60040800 : ALIGN(1024)
    {
        KEEP(*(.isr_vector))
    } > FLASH

    .text : ALIGN(4)
    {
        *(.text*)
        *(.rodata*)
        . = ALIGN(4);
    } > FLASH

    _sidata = LOADADDR(.data);

    .data : ALIGN(4)
    {
        _sdata = .;
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > DTCM AT> FLASH

    .bss (NOLOAD) : ALIGN(4)
    {
        _sbss = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > DTCM

    .ocram_dma (NOLOAD) : ALIGN(2048)
    {
        __ocram_dma_start__ = .;
        *(.ocram_dma*)
        . = ALIGN(32);
        __ocram_dma_end__ = .;
    } > OCRAM_DMA

    _stack_limit = _estack - 16K;
    ASSERT(_ebss <= _stack_limit, "DTCM overlaps reserved stack")
    ASSERT((ADDR(.isr_vector) & 1023) == 0, "VTOR alignment")
    ASSERT(SIZEOF(.isr_vector) == 174 * 4, "RT1061 vector count")
    ASSERT(SIZEOF(.ivt) == 32, "IVT size")
    ASSERT(SIZEOF(.ocram_dma) > 0, "missing DMA pool")
    /DISCARD/ :
    {
        *(.ARM.exidx*)
        *(.ARM.extab*)
        *(.comment)
    }
}
