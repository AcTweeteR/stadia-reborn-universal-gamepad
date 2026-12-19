# TEST_REPORT — Informe Estructurado de Pruebas y Certificación

> [!NOTE]
> Este informe sigue estrictamente la taxonomía de [GOAL.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/GOAL.md): `PASS_HARDWARE`, `PASS_AUTOMATED`, `UPSTREAM_VERIFIED`, `UPSTREAM_REPORTED`, `EXPERIMENTAL`, `BLOCKED`, `UNSUPPORTED`, `NOT_TESTED`. Ninguna casilla puede pasar a `PASS_HARDWARE` sin evidencia real guardada en `evidence/`.

---

## 1. Resumen Ejecutivo

| Indicador | Estado | Última actualización |
|---|---|---|
| Fase actual | Fase 1 (Gobernanza y Arquitectura) | 2026-12-19 |
| Pruebas automatizadas (`PASS_AUTOMATED`) | Fase 0 completada; suites de firmware/tools pendientes | 2026-12-19 |
| Certificación en hardware real (`PASS_HARDWARE`) | **`BLOCKED` (`B-001`)** — sin mando físico conectado por USB | 2026-12-19 |
| Higiene de repositorio (0 blobs propietarios / 0 dumps) | `PASS_AUTOMATED` | 2026-12-19 |

---

## 2. Resultados Verificados de Fase 0 (Auditoría y Base del Repositorio)

| ID | Prueba / Verificación | Resultado | Evidencia / Detalle |
|---|---|---|---|
| `T0-01` | Auditoría de repositorios RE y bare-metal (`stadia-controller-re`, `StadiaController`, `stadia-controller-research`, `nxp-sdp-overrun`, `stadia-hab-unlock`, `hid-google-stadiaff.c`) | `PASS_AUTOMATED` | Verificados mapas NOR (`0x60000000`–`0x61000000`), registros RT1061 (`0x400D8260`, `0x401F4400`, `0x400F8038`), pinout completo (`LPI2C1/2`, `ADC1`, `FlexPWM4`, `BCM43458F`) y licencias en `LICENSE`/`NOTICE`. |
| `T0-02` | Auditoría de firmwares CFW (`stadia-xbox-v4-mod`, `wxl0055`, `TommyLiu06`, `Lodolala`, `YUYEYU1412`, `luannanxian`, `rinkehorb`, `StadiaRemote`) | `PASS_AUTOMATED` | Verificados parches Tizen, geometría `circle`/`square`/`ikun`, polling 250/500/1000 Hz, re-enumeración UAC (`2/3/4`) y restricciones de licencia (`wxl0055 v2.3` no comercial, repos sin `LICENSE`). |
| `T0-03` | Auditoría de herramientas/flashers (`Stadia-Flasher`, `Stadia-CFW-Studio`, `stadia-fuse-tool`, `StadiaToolBox`, `stadia-pad-companion`, `StadiaLink`, `WinStadia`, `stadia-hub`, WebHID mirrors) | `PASS_AUTOMATED` | Confirmada ausencia total de soporte nativo macOS Apple Silicon en herramientas previas; catalogados mecanismos de seguridad (`91`–`94`, `0x0505`, `flashReadFast32()`, `SRC_GPR7 = 2`). |
| `T0-04` | Auditoría Wi-Fi & pilas USB (`stadiacast`, `stadiacast-esp32`, `Stadia_Pico_PS5`, `portable-gamepad-firmware`, `tinyusb`, `GP2040-CE`, `joypad-os`, `bluepad32`) | `PASS_AUTOMATED` | Verificada viabilidad de `hathach/tinyusb` (`dcd_ci_hs.c`, UAC1/2, errata `ERR050101` `EP 0x87`), protocolo Gotham (`DTLS 1.2 + SRTP` + Opus + Clearcut) y exclusión de `stadiacast-esp32` (sin licencia) y `libxsm3` (`LGPL-2.1`). |
| `T0-05` | Estructura base del repositorio e higiene `.gitignore` | `PASS_AUTOMATED` | `.gitignore` bloquea `backups/`, `dumps/`, `*.bin`, `*.hcd`, `bcm43458f_hcd.h`, `third_party/stock_blobs/` y `third_party/nxp-sdp-overrun/`. |

---

## 3. Pruebas Automatizadas por Fase (Pendientes de Ejecución)

### 3.1 Fase 2 — Firmware Core, XIP y HAL (`tests/firmware/`)
| ID | Caso de Prueba | Estado | Notas |
|---|---|---|---|
| `T2-01` | Compilación limpia `arm-none-eabi-gcc` (targets RAM DTCM y XIP Slot A/B) | `NOT_TESTED` | — |
| `T2-02` | Verificación linker script: secciones DMA USB1 en OCRAM (`0x20200000`), nunca en DTCM | `NOT_TESTED` | — |
| `T2-03` | Chequeo estático anti-`BusFault`: cero escrituras a `FlexPWM4.DISMAP1` (`+0x2E`) | `NOT_TESTED` | — |
| `T2-04` | Parser y validadores `FCB` / `IVT` / `BuildInfo` (`0x747315A2` / `0x4786CD88`) | `NOT_TESTED` | — |

### 3.2 Fase 3 y 4 — USB (`TinyUSB`), Audio y Bluetooth (`BCM43458F`)
| ID | Caso de Prueba | Estado | Notas |
|---|---|---|---|
| `T3-01` | Validación de descriptores USB: <= 8 endpoints y ISO IN fijado en `EP 0x87` (`ERR050101`) | `NOT_TESTED` | — |
| `T3-02` | Serialización de reportes Stadia / XInput / Switch Pro (`0x01`/`0x10`/`0x21`) / DS4 | `NOT_TESTED` | — |
| `T4-01` | Extractor local `extract_hcd.py`: verificación longitud `53.450 B` y 228 comandos HCI | `NOT_TESTED` | — |
| `T4-02` | Paginación SDP `ContinuationState` (256 B) y trama BLE `ADV_IND` / `SCAN_RSP` | `NOT_TESTED` | — |

### 3.3 Fase 5, 6 y 7 — Entrada, Wi-Fi Companion y Suite `suf-core` (`tests/tools/`, `tests/integration/`)
| ID | Caso de Prueba | Estado | Notas |
|---|---|---|---|
| `T5-01` | Tests punto fijo de zonas muertas (`circle` / `square` / `ikun`) y modo Francotirador | `NOT_TESTED` | — |
| `T6-01` | Tests loopback `tools/wifi-companion/` (DNS sink, SNTP, DTLS fingerprint enforcement, Opus) | `NOT_TESTED` | — |
| `T7-01` | Tests `suf-core`: bloqueo serie `91`–`94`, chequeo slot vacío, borrado parcial en backup cancelado | `NOT_TESTED` | — |
| `T7-02` | Compilación nativa `aarch64-apple-darwin` (macOS Apple Silicon) de `suf-studio` | `NOT_TESTED` | — |

---

## 4. Certificación en Hardware Real (`PASS_HARDWARE` — Pendiente `B-001`)

| ID | Prueba Física en Unidad Experimental | Estado | Requisitos Previos |
|---|---|---|---|
| `HW-01` | Lectura de serie en `18D1:9400` y confirmación fuera de rango `91`–`94` | `BLOCKED` (`B-001`) | Conectar mando Stadia por USB-C |
| `HW-02` | Prueba `nxp-sdp-overrun` (`ROMC` temporal) en macOS Apple Silicon (`hidapi` vs `sudo`+`libusb`) | `BLOCKED` (`B-001`) | `HW-01` |
| `HW-03` | Volcado íntegro 16 MiB NOR (`0x60000000`–`0x61000000`) + verificación SHA-256 | `BLOCKED` (`B-001`) | `HW-02` |
| `HW-04` | Quema controlada de `FIELD_RETURN` (`OCOTP 0x401F4400` bit 31) y verificación `FR Blank RT Family` | `BLOCKED` (`B-001`) | `HW-03` completado y respaldado |
| `HW-05` | Arranque XIP Dual-Slot (`0x60040000`) + prueba de rollback `SRC_GPR7 = 2` a Slot B | `BLOCKED` (`B-001`) | `HW-04` |
| `HW-06` | Captura física USB 1000 Hz (`RateProbe`), UAC jack 3,5 mm (`EP 0x87`), háptica y LED W/O/R | `BLOCKED` (`B-001`) | `HW-05` |
| `HW-07` | Captura física BT Classic + BLE HOGP en macOS M1 Pro, iOS, Android, Windows, Linux, Switch/Tizen | `BLOCKED` (`B-001`) | `HW-05` |
| `HW-08` | Medición de consumo en suspensión `STOP` y despertar por botón `Stadia` | `BLOCKED` (`B-001`) | `HW-05` |
