# HARDWARE_SAFETY — Especificación de Seguridad Hardware (Google Stadia Controller H2B)

> [!CAUTION]
> **Lectura obligatoria antes de cualquier operación de flasheo, volcado o escritura de eFuses.** Todos los registros, direcciones y límites aquí indicados proceden directamente de auditorías verificadas sobre hardware i.MX RT1061 (`stadia-controller-re`, `Stadia-CFW-Studio`, `Stadia-Flasher`, `nxp-sdp-overrun` y `tinyusb`).

---

## 1. Identificación de Hardware y Revisiones (EVT / DVT / PVT)

### 1.1 MCU y Silicio
- **SoC:** NXP **i.MX RT1061** (ARM Cortex-M7 @ 600 MHz).
- **Registro de identificación:** `USB_ANALOG_DIGPROG` (`0x400D8260`) = `0x006C0000` (familia `106XA0`, **revisión A0**).
- **Seguridad ROM:** HABv4 (`HAB 4.3.7`, RSA-4096 / SHA-256, `SRK_HASH` en OCOTP `0x401F4000`, `CFG5 = 0x04d0c01e`).

### 1.2 Bloqueo Obligatorio por Número de Serie (Early DVT)
El número de serie **no es legible** en modo NXP SDP (`1FC9:0135`) ni en modo Flashloader (`15A2:0073`). **Debe leerse y guardarse obligatoriamente en modo OEM (`18D1:9400`) antes de entrar a SDP**:
- **`91`–`94` (Early DVT):** **BLOQUEADO ESTRICTAMENTE.** Las herramientas SUF deben abortar cualquier escritura de firmware o fusión de eFuses en unidades con prefijo `91`, `92`, `93` o `94`.
- **`95`–`97` y `9800`–`9809` (DVT):** Permitido con advertencia explícita y respaldo obligatorio previo de 16 MiB.
- **Resto de prefijos (PVT):** Unidades de producción estándar soportadas.

### 1.3 Memoria NOR Flash QSPI (16 MiB / 128 Mbit, 1.8 V)
Mapeada XIP en `0x60000000–0x60FFFFFF` vía FlexSPI (`0x402A8000`). Chips verificados por JEDEC ID en el flasher oficial:
- **`0x17C8`**: GigaDevice `GD25Q128` / `GD25LQ128` (`"Giga-16m"`).
- **`0x17EF`**: Winbond `W25Q128JW` (`"Winbond-16m"`).
- *(Nota: teardowns comunitarios también reportaron Zetta `25LQ128` 1.8 V).*

---

## 2. Irreversibilidad del eFuse `FIELD_RETURN`

| Estado | `USB VID:PID` | `Product String` | `HAB ERROR_STATUS` (`0x0505`) | `OCOTP` `0x401F4400` bit 31 | Efecto |
|---|---|---|---|---|---|
| **Cerrado (Fábrica)** | `1FC9:0135` | `SP Blank RT Family` / `SE Blank RT Family` | `0x12343412` (`CLOSED`) | `0` | Solo ejecuta imágenes firmadas por Google (salvo bypass temporal RAM `ROMC`). |
| **Abierto (`FIELD_RETURN`)** | `1FC9:0135` | `FR Blank RT Family` | `0x56787856` (`OPEN`) | `1` | **PERMANENTE E IRREVERSIBLE.** Abre HAB y SWD para siempre; permite arranque XIP sin firmar (`csf = 0`). Las imágenes firmadas stock siguen arrancando. |

> [!WARNING]
> **Detalles críticos de `FIELD_RETURN`:**
> 1. Se quema escribiendo `0x80000000` (bit 31 de eFuse 0) en `OCOTP_DATA` (`+0x20`) tras desbloquear `OCOTP_CTRL_SET` (`0x3e770000`) con `OCOTP_TIMING = 0x04c9d623` y `OCOTP_TIMING2 = 0x0001007d` antes de que BootROM bloquee `OCOTP.SW_STICKY`.
> 2. **No existe marcha atrás física.** En la suite SUF, esta operación exige confirmación explícita (`"REOPEN"`), advertencia destacada y comprobación previa de `HAB` (`0x0505`) **antes** de cargar el flashloader (`15A2:0073`), ya que `15A2:0073` oculta `1FC9:0135` e impide quemar el fusible si se carga antes.
> 3. Para experimentos sin tocar eFuses, usar siempre el modo temporal **`ROMC`** de `nxp-sdp-overrun` (parchea `hab_get_config()` `0x002147f8` solo en la sesión actual).

---

## 3. Mapa Completo de Particiones NOR Flash (16 MiB / 4.096 × 4 KiB)

| Offset Flash | Dirección XIP | Tamaño | ID | Contenido / Función | Cifrado / Regla de Seguridad |
|---|---|---|---|---|---|
| `0x000000–0x000FFF` | `0x60000000` | 4 KiB | — | **FCB** (`"FCFB"`, v1.4.0 `0x56010400`) | **NO TOCAR** en modo dual-slot. Sin FCB válido la BootROM no arranca desde NOR. |
| `0x001000–0x001FFF` | `0x60001000` | 4 KiB | `0x12` | **Boot IVT** (`entry=0x60801000`, `csf=0x60818000`) | Apunta a Bootloader A. Solo modificar si se reemplaza el esquema completo tras respaldo total de 16 MiB. |
| `0x002000–0x003FFF` | `0x60002000` | 8 KiB | `7` | **Crash Store B** | `0xFF` borrado por defecto. |
| `0x004000–0x005FFF` | `0x60004000` | 8 KiB | `10` | **Reserved Low** | `0xFF` borrado por defecto. |
| `0x006000–0x027FFF` | `0x60006000` | 136 KiB | `8` | **Bug Reports** | **BEE Region 1 cifrado** (AES-128-ECB, `g=16`). |
| `0x028000–0x02FFFF` | `0x60028000` | 32 KiB | `9` | **User KVS** | **BEE Region 1 cifrado**. |
| `0x030000–0x033FFF` | `0x60030000` | 16 KiB | `11` | **BT NVRAM** | **BEE Region 1 cifrado**. |
| `0x034000–0x037FFF` | `0x60034000` | 16 KiB | `17` | **Aux Data 17** | **BEE Region 1 cifrado**. |
| `0x038000–0x03BFFF` | `0x60038000` | 16 KiB | `5` | **Factory KVS** (`serial`, calibración, `IsDfDevice`, `SsdpUdn`) | **CRÍTICO — PROHIBIDO BORRAR.** Sobrevive a factory reset; único por unidad y cifrado por BEE. |
| `0x03C000–0x03FFFF` | `0x6003C000` | 16 KiB | `4` | **Bootloader KVS** (`AppAMeta`, `AppBMeta`, `BookkeepVer`, `BookkeepMeta`) | **BEE Region 1 cifrado.** Bootloader A valida SHA-256 aquí si existen entradas. |
| `0x040000–0x7FFFFF` | `0x60040000` | 7,75 MiB | `1` | **Application Slot A** (`bruce 337784` = `1.050.984 B`; `gotham` = `4.163.944 B`) | Slot objetivo principal para CFW / `bruce`. |
| `0x800000–0x81FFFF` | `0x60800000` | 128 KiB | `3` | **Bootloader A** (IVT copia + 2ª etapa Google) | Preservar intacto para mantener arranque dual-slot y `SRC_GPR7` rollback. |
| `0x820000–0x83FFFF` | `0x60820000` | 128 KiB | `19` | **Bootloader B** (`0xFF` borrado en PVT) | Reserva de bootloader secundario. |
| `0x840000–0xFFFFFF` | `0x60840000` | 7,75 MiB | `2` | **Application Slot B** (fábrica `gotham 235551`) | Slot secundario / respaldo de recuperación (`SRC_GPR7 = 2`). |

### 3.1 Cifrado BEE Region 1 (`0x403EC000`) + DCP (`0x402FC000`)
- La región `0x60006000`–`0x6003FFFF` (incluyendo **User KVS**, **BT NVRAM**, **Factory KVS** y **Bootloader KVS**) está cifrada en hardware mediante **BEE Region 1** (AES-128-ECB, alineación `g=16` bytes) con clave derivada por dispositivo en DCP.
- **Implicación:** Un volcado de `0x006000–0x03FFFF` no puede desencriptarse fuera de ese controlador concreto ni reescribirse desde otro mando. **Preservar siempre `0x000000–0x03FFFF` intacto al flashear slots A/B.**

---

## 4. Comprobaciones Previas Obligatorias de Dual-Slot

Antes de borrar o escribir `Application Slot A` (`0x60040000`) o `Application Slot B` (`0x60840000`):
1. **Comprobación de slot inactivo no vacío (`map_flash`):** Verificar que el slot **opuesto** al que se va a escribir (Slot B si se escribe Slot A; Slot A si se escribe Slot B) NO contiene `0xFFFFFFFF:0xFFFFFFFF` al inicio, garantizando que siempre existe un firmware arrancable de respaldo para recuperación `SRC_GPR7`.
2. **Validación `BuildInfo` / `Reset_Handler`:** Analizar IVT (`0xD1002041`), `BuildInfo` (`0x747315A2` / `0x4786CD88`) y dirección de `Reset_Handler` para asegurar que una imagen compilada para `0x60040000` nunca se grabe en `0x60840000` ni viceversa.
3. **Verificación SHA-256** de cualquier imagen antes de escribir y exclusión mutua de sondeo USB en segundo plano durante transacciones `libusb`/`hidapi` (evita `USBError [Errno 5]`).

---

## 5. Peligros y Erratas de Silicio en Firmware Propio (RT1061)

### 5.1 `FlexPWM4` `DISMAP1` → BusFault
- Al configurar la háptica en `FlexPWM4` (`0x403E8000`) + `XBARA1` (`0x403BC000`, 30 kHz):
  - Enrutar `XBARA1` `LOGIC_HIGH (0x01)` → `FLEXPWM4_FAULT0..3` (`0x13F, 0x140, 0x125, 0x126`).
  - Limpiar **únicamente** `SM[2..3].DISMAP0` (`+0x2C`) = `0`.
  - **NUNCA escribir en `DISMAP1` (`+0x2E`)**: provoca un **`BusFault` inmediato** en i.MX RT1061.

### 5.2 Errata `ERR050101` — USB Isochronous IN en `MIMXRT1061` rev A0
- El silicio `106XA0` (`0x006C0000`) está afectado por la errata **`ERR050101`** (documentada en TinyUSB `tusb_mcu.h`): cuando hay un endpoint **Isochronous IN** activo (micrófono USB), un token IN enviado por el host al **mismo número de endpoint** en otro dispositivo conectado al mismo hub USB puede desarmar (*unprime*) un endpoint OUT del RT1061.
- **Mitigación obligatoria:** Activar `CFG_TUSB_MIMXRT1XXX_ERRATA_ERR050101 = 1` y asignar el endpoint Isochronous IN de micrófono exclusivamente a **`EP 0x87`** (número alto sin colisión con hubs, ratones o teclados), nunca a EP1 ni EP2.

### 5.3 Restricciones de DMA USB1 y Periféricos Críticos
- **DMA USB1 (`0x402E0000`)**: No puede acceder a DTCM (`0x20000000`). Todos los `dQH`, `dTD` y buffers USB deben residir en **OCRAM no cacheado (`0x20200000`)**.
- **Habilitación de gatillos Hall (`L2`/`R2`)**: `GPIO2_10` (`GPIO_B0_10`, `0x401F8164`) debe mantenerse en **`0` (activo en LOW)**; si queda en Hi-Z o `1`, los canales `ADC1_IN8`/`IN13` flotan alrededor de `~330`.
- **Despertar `BQ2742X` (`0x55`)**: Exige pulso `GPOUT` en `GPIO_B1_12` (`GPIO2_28`: `HIGH → LOW 2 ms → HIGH 2 ms → Hi-Z`) antes de leer SOC/corriente.
- **Apagado seguro (`PMIC_KILL`)**: Poner `GPIO4_03` (`GPIO_EMC_03`) en `LOW` y luego `GPIO4_02` (`GPIO_EMC_02`) en `HIGH`.

---

## 6. Reglas de Privacidad y Secreto Operativo

- **Prohibido subir a Git (`.gitignore` obligatorio):**
  - Volcados de NOR Flash completos o parciales (`backups/`, `dumps/`, `*.dump`, `*.bin`).
  - Números de serie reales de mandos, direcciones MAC reales, UUIDs (`SsdpUdn`), `Factory KVS` (`0x038000`), `User KVS` (`0x028000`), `BT NVRAM` (`0x030000`) o claves de emparejamiento.
  - Blobs propietarios extraídos (`*.hcd`, `bcm43458f_hcd.h`, `third_party/stock_blobs/`).
  - Capturas de audio de micrófono o tokens de sesión Wi-Fi en claro.
- Todos los logs publicados en `evidence/` o informes de prueba deben anonimizar o enmascarar los últimos dígitos del número de serie y direcciones MAC personales.
