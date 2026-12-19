# Informe de Uso de Memoria (`MEMORY_USAGE.md`)

> **Basado en mediciones exactas:** `arm-none-eabi-size -A`, `arm-none-eabi-nm -S`, `python3 firmware/linker/verify_layout.py firmware/build`, `/tmp/arm_linkage_v030.json` y los tamaños impresos por los binarios `audit-test`.  
> **Estado:** `installation_allowed=false` · `hardware_certified=false`.

---

## 1. Mapa de memoria del MCU NXP MIMXRT1061 (`suf_ram.ld` y `suf_xip.ld`)

| Región | Origen | Tamaño total | Uso en variantes `RAM` (`suf_ram.ld`) | Uso en variantes `XIP` (`suf_xip.ld`) |
|---|---|---|---|---|
| **FLASH** (FlexSPI Slot A) | `0x60040000` | `7936 KiB` (`8,126,464 B`) | No usada | `.ivt` (32 B) + `.buildinfo` (256 B @ `+0x400`) + `.isr_vector` (696 B @ `+0x800`) + `.text`/`.rodata` + LMA de `.data` |
| **DTCM** | `0x20000000` | `128 KiB` (`131,072 B`) | `.isr_vector` + `.ivt` + `.text`/`.rodata` + `.data` + `.bss` + Stack (`16 KiB`) | `.data` + `.bss` + Stack (`16 KiB`) |
| **OCRAM_DMA** | `0x20200000` | `128 KiB` (`131,072 B`) | `.ocram_dma` (`NOLOAD`, buffers USB TinyUSB) | `.ocram_dma` (`NOLOAD`, buffers USB TinyUSB) |
| **Stack reservado** | `0x2001C000..0x20020000` | `16 KiB` (`16,384 B`) | `_stack_limit = 0x2001C000`, `_estack = 0x20020000`; `ASSERT(_ebss <= _stack_limit)` | `_stack_limit = 0x2001C000`, `_estack = 0x20020000`; `ASSERT(_ebss <= _stack_limit)` |

---

## 2. Comparativa Flash / DTCM / OCRAM / `.bin` (`v0.3.0-alpha` vs `v0.2.0-alpha`)

### 2.1 Secciones exactas (`arm-none-eabi-size -A`) y tamaño de binario

| Variante | `.isr_vector` | `.ivt` | `.buildinfo` | `.text` | `.data` | `.bss` (DTCM) | `.ocram_dma` | `.bin` (B) | Delta vs `v0.2.0-alpha` |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `suf-ram` | 696 B | 32 B | — | 51,556 B | 76 B | 10,712 B | 3,584 B | **52,720 B** | **+29,492 B** (vs 23,228 B) |
| `suf-xip` | 696 B | 32 B | 256 B | 51,556 B | 76 B | 10,712 B | 3,584 B | **54,376 B** | **+29,492 B** (vs 24,884 B) |
| `suf-ram-integ` | 696 B | 32 B | — | 58,892 B | 76 B | 11,332 B | 3,584 B | **60,056 B** | **+36,828 B** (vs 23,228 B) |
| `suf-xip-integ` | 696 B | 32 B | 256 B | 58,892 B | 76 B | 11,332 B | 3,584 B | **61,712 B** | **+36,828 B** (vs 24,884 B) |
| `suf-ram-minimal` | 696 B | 32 B | — | 27,516 B | 76 B | 1,628 B | 3,584 B | **28,680 B** | **+5,452 B** (vs 23,228 B) |
| `suf-xip-minimal` | 696 B | 32 B | 256 B | 27,516 B | 76 B | 1,628 B | 3,584 B | **30,336 B** | **+5,452 B** (vs 24,884 B) |

> **Nota de lectura:** En los resúmenes `arm-none-eabi-size` (formato Berkeley), la columna `text` agrupa `.isr_vector + .ivt + (.buildinfo) + .text` (`52,284` / `52,540` / `59,620` / `59,876` / `28,244` / `28,500 B`) y la columna `bss` agrupa `.bss + .ocram_dma` (`14,296` / `14,916` / `5,212 B`), aunque `.ocram_dma` reside en `0x20200000` (OCRAM), fuera de DTCM.

---

## 3. Márgenes DTCM (`_ebss` vs techo de stack `0x2001C000`)

Medidos directamente con `verify_layout.py` sobre los 6 ELF compilados (`_estack = 0x20020000`, stack reservado = `16,384 B` desde `0x2001C000` hasta `0x20020000`):

| Variante | `_ebss` | DTCM ocupado (código/datos/bss) | Margen libre hasta `0x2001C000` | Estado `verify_layout.py` |
|---|---|---:|---:|---|
| `suf-ram` | `0x2000F7D8` | `63,448 B` (`61.96 KiB`) | **`51,240 B` (`50.04 KiB`)** | `layout OK` |
| `suf-xip` | `0x20002A38` | `10,808 B` (`10.55 KiB`) | **`103,880 B` (`101.45 KiB`)** | `layout OK` |
| `suf-ram-integ` | `0x200116E4` | `71,396 B` (`69.72 KiB`) | **`43,292 B` (`42.28 KiB`)** | `layout OK` |
| `suf-xip-integ` | `0x20002CA4` | `11,428 B` (`11.16 KiB`) | **`103,260 B` (`100.84 KiB`)** | `layout OK` |
| `suf-ram-minimal` | `0x20007664` | `30,308 B` (`29.60 KiB`) | **`84,380 B` (`82.40 KiB`)** | `layout OK` |
| `suf-xip-minimal` | `0x200006A8` | `1,704 B` (`1.66 KiB`) | **`112,984 B` (`110.34 KiB`)** | `layout OK` |

Todas las variantes superan holgadamente el límite `_stack_limit = 0x2001C000` incluso en la variante `suf-ram-integ` (donde código + `.data` + `.bss` comparten los `128 KiB` de DTCM y aún quedan `43,292 B` libres antes de los `16 KiB` de stack).

---

## 4. Tamaños exactos de estructuras y desglose `.ocram_dma`

### 4.1 Estructuras principales del runtime

| Estructura | Tamaño verificado | Fuente de la medición |
|---|---:|---|
| `g_runtime` (`suf_runtime_t` en `suf-xip-integ.elf`) | **`9,792 B`** (`0x2640`) | `arm-none-eabi-nm -S firmware/build/suf-xip-integ.elf` |
| `suf_bt_runtime_t` | **`6,824 B`** | `build/test_bt_session` (`_Static_assert <= 8192`) |
| `suf_audio_runtime_t` | **`2,400 B`** | `build/test_audio_integration` |
| `suf_sai_edma_t` | **`672 B`** | `build/test_audio_integration` |
| `suf_hci_dispatch_t` | **`624 B`** | `build/test_hci_dispatch` (`_Static_assert <= 1024`) |
| `suf_ble_hogp_t` | **`168 B`** | `build/test_ble_hogp` |

> **Observación de ubicación DMA:** actualmente `rt->audio_rt.dma` (`suf_sai_edma_t`, 672 B) reside embebido dentro de `g_runtime` en `.bss` (DTCM) mientras `audio_hw_verified=false` y las operaciones DMA en `g_hal_sai1_edma_ops` son `NULL`. Antes de habilitar SAI1 eDMA en silicio, la instancia DMA activa debe ubicarse en `.ocram_dma` mediante `SUF_DMA_SECTION` tal como indica [`sai_edma.h:39-40`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/firmware/hardware/sai_edma.h#L39-L40).

### 4.2 Ocupación de `.ocram_dma` (`3,584 B` / `128 KiB` = `2.73%`)

En todas las variantes, `.ocram_dma` abarca exactamente **`3,584 B`** (`0x20200000 .. 0x20200E00`) sobre los `131,072 B` (`128 KiB`) disponibles en `OCRAM_DMA`, quedando **`127,488 B` (`124.50 KiB`) libres**.

Desglose medido en `suf-xip-integ.elf` (`arm-none-eabi-nm -S`):
- `0x20200000`: `g_xinput` (`96 B`)
- `0x20200060`: `_usbd_ctrl_buf` (`64 B`)
- `0x202000A0`: `_hidd_itf` (`448 B`)
- `0x20200260`: `_audiod_fct` (`160 B`, solo en `integ`)
- `0x20200300`: `ctrl_buf_1` (`64 B`, solo en `integ`)
- `0x20200340`: `lin_buf_out_1` (`196 B`, solo en `integ`)
- `0x20200420`: `lin_buf_in_1` (`98 B`, solo en `integ`)
- `0x20200800`: `_dcd_data` (`1,536 B`, alineado a 2048 B hasta `0x20200E00`, lo que explica que todas las variantes reporten un tramo total idéntico de `3,584 B` hasta `0x20200E00`).
