> **Archivo histórico de v0.1.0-alpha.** Las propuestas, licencias atribuidas y conclusiones de las fases anteriores requieren contraste. No ejecutar procedimientos de instalación. Para audit1 prevalecen PRE_HARDWARE_CERTIFICATION.md, UPSTREAM_COMPARISON.md y BLOQUEOS.md de la raíz.

# GOAL — Stadia Universal Firmware (SUF)

## 1. Resumen de la Misión

Construir **Stadia Universal Firmware (SUF)**, un firmware abierto multiplataforma (bare-metal / XIP en NXP i.MX RT1061) y una suite unificada de herramientas de escritorio (**SUF Flasher**, **Firmware Builder**, **Configurator**, **Diagnostics** y **Wi-Fi Companion**) con soporte nativo para **macOS Apple Silicon (`aarch64-apple-darwin`)**, **Windows (`x86_64`)** y **Linux (`x86_64`/`arm64`)**.

El objetivo es sustituir las soluciones fragmentadas, binarias o exclusivas de Windows mediante una plataforma limpia, auditable y legalmente redistribuible:
- **Firmware propio en C/ASM** sobre hardware H2B (`i.MX RT1061` + `BCM43458F` + `WM8904`/`TS3A227E` + `LP5562` + `BQ2742X`/`BQ25601`), evolucionando la base HAL MIT de `stadia-controller-re` hacia arranque persistente XIP en Flash NOR de 16 MiB con TinyUSB (`dcd_ci_hs`) y perfiles multiplataforma.
- **Cero blobs propietarios redistribuidos** en el repositorio: el firmware de radio `BCM43458F` (`.hcd`, 53.450 B / 228 comandos HCI) y las imágenes stock de respaldo se extraen o descargan localmente bajo verificación SHA-256.
- **Higiene estricta de licencias**: núcleo SUF bajo licencia permisiva (**MIT / Apache-2.0**), aislando `tchebb/nxp-sdp-overrun` (`GPL-3.0-only`) como subproceso/helper externo opcional y excluyendo por completo código sin licencia (`stadiacast-esp32`, `TommyLiu06`, `stadia-hub`), no comercial (`wxl0055 v2.3`) o `LGPL-2.1` (`libxsm3`).

---

## 2. Taxonomía Estricta de Verificación

Ningún documento o informe de este proyecto puede declarar compatibilidad o funcionamiento sin una de las siguientes etiquetas exactas:

| Etiqueta | Significado |
|---|---|
| `PASS_HARDWARE` | Probado y verificado en un mando físico real conectado al entorno del proyecto con evidencia registrada en `evidence/`. |
| `PASS_AUTOMATED` | Verificado mediante compilación cruzada, pruebas unitarias, simulación o CI automatizado en este repositorio (sin hardware físico). |
| `UPSTREAM_VERIFIED` | Verificado en hardware por un proyecto upstream con logs/evidencias reproducibles revisadas en auditoría (ej. `stadia-controller-re/evidence/` o `rinkehorb`). |
| `UPSTREAM_REPORTED` | Documentado o reportado por usuarios/mantenedores upstream sin evidencia directa reproducida en este repositorio. |
| `EXPERIMENTAL` | Implementado parcialmente o en prototipo con limitaciones conocidas pendientes de validación. |
| `BLOCKED` | Bloqueado por un impedimento explícito registrado en [BLOQUEOS.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/BLOQUEOS.md). |
| `UNSUPPORTED` | Fuera de alcance técnico o imposible por autenticación propietaria / limitación hardware no salvable. |
| `NOT_TESTED` | Aún no implementado o sin pruebas ejecutadas. |

> [!CAUTION]
> **Regla de integridad:** Queda estrictamente prohibido marcar cualquier fila o prueba como `PASS_HARDWARE` mientras no exista un mando físico Stadia conectado y logs reales en `evidence/`.

---

## 3. Autorización de Desbloqueo Permanente de eFuse (Unidad Experimental)

Se autoriza el desbloqueo permanente mediante eFuse **`FIELD_RETURN`** (`OCOTP` `0x401F4400`, bit 31) exclusivamente sobre la **unidad experimental designada** del proyecto, bajo las siguientes condiciones obligatorias previas:

1. **Verificación de revisión hardware en modo OEM (`18D1:9400`)**: confirmar número de serie fuera del rango bloqueado Early DVT (`91`–`94`), identificar DVT/PVT y comprobar chip Flash JEDEC (`0x17C8` GigaDevice o `0x17EF` Winbond).
2. **Volcado completo de seguridad de 16 MiB NOR (`0x60000000`–`0x61000000`) antes de tocar fusibles o Flash**: ejecutado mediante bypass temporal `ROMC` + `ivt_flashloader.bin` (`15A2:0073`), resguardando localmente (fuera de Git) especialmente `FCB` (`0x000000`), `Boot IVT` (`0x001000`), `Factory KVS` (`0x038000`, `id=5`), `Bootloader KVS` (`0x03C000`, `id=4`), `Bootloader A` (`0x800000`) y Slots A/B.
3. **Advertencia de irreversibilidad**: escribir `FIELD_RETURN` (`0x80000000` en `OCOTP_DATA` tras `OCOTP_CTRL_SET = 0x3e770000`) es **permanente e irreversible**; el dispositivo pasa de `SP Blank RT Family` (`HAB 0x12343412`) a `FR Blank RT Family` (`HAB 0x56787856`) y habilita SWD y arranque XIP sin firmar para desarrollo continuo sin depender de `ROMC` en cada arranque en frío.

---

## 4. Definition of Done (18 Requisitos)

| # | Criterio de Completitud | Estado Actual |
|---|---|---|
| 1 | Auditoría técnica y de licencias de repositorios RE, firmwares, herramientas y Wi-Fi completada | `PASS_AUTOMATED` (Fase 0) |
| 2 | Gobernanza completa (`GOAL.md`, `ROADMAP.md`, matrices, `HARDWARE_SAFETY.md`, `RECOVERY.md`, `BLOQUEOS.md`) | `PASS_AUTOMATED` (Fase 1) |
| 3 | Reglas de seguridad hardware implementadas (bloqueo serie `91`–`94`, chequeo slot inactivo, `FIELD_RETURN` pre-flashloader) | `PASS_AUTOMATED` (`tools/flasher/safety.py`, `unlock.py`) |
| 4 | Respaldo/volcado NOR seguro (`flashReadFast32()` cancelable + borrado de parciales) y recuperación App B (`SRC_GPR7 = 2`) | `PASS_AUTOMATED` (`backup.py`, `flashloader.py`, `wifi_manager.c`) |
| 5 | Compilación limpia del firmware XIP bare-metal para `MIMXRT1061` (`arm-none-eabi-gcc`) con FlexRAM configurado y CI verde | `PASS_AUTOMATED` (`suf-xip.bin` 28.816 B, `suf-ram.bin` 27.792 B, 0 warnings) |
| 6 | Subsistema `ERR050101` seguro y pila USB TinyUSB (`dcd_ci_hs`) con buffers DMA en OCRAM (`0x20200000`) funcionando | `PASS_AUTOMATED` (TinyUSB `0.17.0`, `.ocram_dma` 3.584 B; pendiente hardware `B-001`) |
| 7 | Perfiles USB funcionales: Stadia HID (`18D1:9400`), XInput (`045E:02F0` / MS OS), Switch Pro (`057E:2009`), DS4 (`054C:09CC`) | `PASS_AUTOMATED` (codificación/descriptores + `Universal HID 1209:945F`) |
| 8 | Audio USB bidireccional UAC1/UAC2 (jack 3.5 mm vía `WM8904` + `TS3A227E`, ISO IN en `EP 0x87`, re-enumeración dinámica) | `EXPERIMENTAL` (UAC2 `234 B` + `EP 0x87` + I2C `PASS_AUTOMATED`; `tud_audio_tx_done_pre_load_cb` emite silencio hasta validar DMA RX `SAI1`) |
| 9 | Pila Bluetooth Classic + BLE HOGP sobre `BCM43458F` con extractor local de `.hcd` (`tools/firmware-builder/extract_hcd.py`) | `EXPERIMENTAL` (protocolo HCI/SDP/BLE + `extract_hcd.py` `PASS_AUTOMATED`; enlace RF real `BLOCKED` `B-001`) |
| 10 | Compatibilidad BLE verificada para Windows, macOS, Linux, iOS/iPadOS, Android, Android TV/ATVV y Samsung Tizen/Switch 2 | `BLOCKED` (`B-001` — pendiente mando físico; builders SDP/Tizen/Switch 2 `PASS_AUTOMATED`) |
| 11 | Entrada avanzada completa: 17 botones, sticks ADC, gatillos Hall (`GPIO2_10 = 0`), zonas muertas configurables y modo francotirador | `PASS_AUTOMATED` (`input_pipeline.c` verificado en tests C; ADC real `B-001`) |
| 12 | Háptica dual `FlexPWM4` (sin escritura en `DISMAP1`), LED `LP5562` (W/O/R sin canal B), batería `BQ2742X`/`BQ25601` y suspensión `STOP` | `PASS_AUTOMATED` (`haptics.c`, `power.c`, `hal_rt1061.c`; pendiente medición física `B-001`) |
| 13 | Modo Tándem (mando maestro/asistente o entrada combinada) diseñado y probado | `PASS_AUTOMATED` (`suf_input_merge_tandem` probado en `test_suf_firmware.c`) |
| 14 | Compañero Wi-Fi local compatible con protocolo Gotham (`DNS` `:53`, `SNTP` `:123`, `HTTPS` `:443`, `DTLS 1.2 + SRTP`, Opus audio/mic) | `EXPERIMENTAL` (`suf_wifi_guard.py` + `patch-stock` + Slot B `PASS_AUTOMATED`; driver `USDHC1` en firmware `NOT_TESTED`) |
| 15 | Suite de escritorio nativa en macOS Apple Silicon (+ Windows/Linux): Flasher, Builder, Configurator y Diagnostics (`RateProbe`) | `PASS_AUTOMATED` (`suf-cli` + `SUF Studio` FastAPI/JS + `RateProbe` + `SelfCheck`) |
| 16 | Cobertura completa de pruebas automatizadas (`tests/firmware`, `tests/tools`, `tests/integration`) en CI | `PASS_AUTOMATED` (179 C + 40 Python + `hygiene_check` + `node --check` + `.github/workflows/ci.yml`) |
| 17 | Validación física completa en la unidad experimental (`PASS_HARDWARE` en SDP/eFuse, USB, BT, audio, suspensión y plataformas P0) | `BLOCKED` (`B-001`) |
| 18 | Empaquetado reproducible `v1.0` con hashes SHA-256, documentación final y cero blobs propietarios en Git | `EXPERIMENTAL` (pre-release `v0.1.0-alpha` empaquetado + docs completos; `v1.0` pendiente `B-001`) |

---

## 5. Estado de Fases y Reanudación

- **Fases 0–8 (Descubrimiento, Gobernanza, HAL/XIP, TinyUSB/UAC2, BT/Input/Power, Wi-Fi Guard, SUF Studio/CLI, CI y Empaquetado `v0.1.0-alpha`):** **COMPLETADAS (`PASS_AUTOMATED`)** — 179 tests C, 40 tests Python/integración, compilación `arm-none-eabi-gcc 16.2.0` sin warnings, `hygiene_check.py` en verde y pre-release `releases/v0.1.0-alpha/` generada.
- **Fase 9 — Certificación en Hardware Real (`PASS_HARDWARE`) y Lanzamiento `v1.0`:** **`BLOCKED` (`B-001`)** — Documentación final (`README.md`, `docs/MANUAL_ES.md`, `docs/ARCHITECTURE.md`, `RELEASE_NOTES.md`) completada; certificación física pendiente de conexión del mando experimental.
- **Bloqueo principal actual:** [`B-001`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/BLOQUEOS.md) — No hay un mando físico conectado por USB a este MacBook Pro M1 Pro, por lo que cualquier `PASS_HARDWARE` queda diferido hasta conectar la unidad experimental.

### Instrucciones de Continuidad / Reanudación (Resume)
1. Leer este archivo ([GOAL.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/GOAL.md)), [BLOQUEOS.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/BLOQUEOS.md) y [ROADMAP.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/ROADMAP.md) para situar la fase activa.
2. Antes de editar código de bajo nivel o flasheo, consultar [HARDWARE_SAFETY.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/HARDWARE_SAFETY.md) y [RECOVERY.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/RECOVERY.md).
3. Para el trabajo sin mando físico (Fases 2–8): avanzar en módulos de firmware compilables en CI, utilidades Python/Rust, pruebas unitarias y simuladores, manteniendo todas las afirmaciones bajo la taxonomía estricta.
4. En cuanto se conecte el mando experimental por USB-C: ejecutar primero captura de serie en `18D1:9400`, validar `nxp-sdp-overrun` sobre macOS Apple Silicon (`IOHIDDeviceSetReport` vs `sudo` + `libusb`) y realizar volcado completo de 16 MiB antes de quemar `FIELD_RETURN`.
