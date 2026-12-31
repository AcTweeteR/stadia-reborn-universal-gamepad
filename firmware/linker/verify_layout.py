# SPDX-License-Identifier: MIT
"""Check SUF's own binary layout without opening any USB device."""
import struct
import subprocess
import sys
from pathlib import Path


def check(prefix, ram):
    elf = prefix.with_suffix(".elf")
    image = prefix.with_suffix(".bin").read_bytes()
    base, ivt, vector = (0x20000000, 1024, 0) if ram else (0x60040000, 0x600, 0)
    symbols = {}
    for line in subprocess.check_output(["arm-none-eabi-nm", "--defined-only", elf],
                                        text=True).splitlines():
        addr, _, name = line.split(maxsplit=2)
        symbols[name] = int(addr, 16)

    def verify(ok, reason):
        if not ok:
            raise ValueError(f"{elf}: {reason}")

    verify(len(image) == symbols["_sidata"] - base + symbols["_edata"] - symbols["_sdata"],
           "wrong load size")
    verify(symbols["_ebss"] <= 0x2001C000, "stack overlap")
    verify(symbols["__ocram_dma_start__"] == 0x20200000 and
           symbols["__ocram_dma_end__"] <= 0x20220000, "DMA pool")
    entry = (symbols["Reset_Handler"] | 1) if ram else base
    boot_data = 0 if ram else base + ivt + 32
    csf = 0 if ram else base + ivt + 48
    verify(struct.unpack_from("<8I", image, ivt) ==
           (0x412000D1, entry, 0, 0, boot_data, base + ivt, csf, 0), "IVT")
    if not ram:
        verify(struct.unpack_from("<I", image, ivt + 48)[0] == 0x420400D4, "empty HAB 4.2 CSF")
    table = struct.unpack_from("<174I", image, vector)
    verify(table[0] == 0x20020000, "MSP")
    verify(symbols["g_isr_vector"] == base + vector, "VTOR")
    handlers = {1: "Reset_Handler", 15: "SysTick_Handler",
                98: "GPIO2_Combined_0_15_IRQHandler", 129: "USB_OTG1_IRQHandler"}
    for index in range(1, len(table)):
        if index == 7 and not ram:
            verify(table[index] == base + ivt, "XIP Bootloader A IVT pointer")
            continue
        if index in (7, 8, 9, 10, 13):
            verify(table[index] == 0, f"reserved vector {index}")
            continue
        address = symbols[handlers.get(index, "Default_Handler")] | 1
        verify(table[index] == address and base < address < base + len(image),
               f"vector {index}")
    print(f"{prefix}: layout OK, {len(image)} bytes, _ebss=0x{symbols['_ebss']:08X}, "
          f"ocram_dma={symbols['__ocram_dma_end__'] - symbols['__ocram_dma_start__']} bytes")


DEFAULT_VARIANTS = ("ram", "xip", "ram-integ", "xip-integ", "ram-minimal", "xip-minimal")

if __name__ == "__main__":
    build_dir = Path(sys.argv[1])
    variants = sys.argv[2:] if len(sys.argv) > 2 else [
        v for v in DEFAULT_VARIANTS if (build_dir / f"suf-{v}.elf").exists()
    ]
    if not variants:
        raise SystemExit(f"No firmware ELFs found in {build_dir}")
    for kind in variants:
        check(build_dir / f"suf-{kind}", kind.startswith("ram"))
