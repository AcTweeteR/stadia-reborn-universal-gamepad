# ROADMAP — Stadia Universal Firmware (SUF)

Plan maestro estructurado en 10 fases (0–9). Cada fase usa la taxonomía de verificación definida en [GOAL.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/GOAL.md).

---

## Fase 0: Descubrimiento, Auditoría Profunda y Preparación del Entorno
- **Objetivo:** Auditar todo el ecosistema previo (ingeniería inversa H2B, firmwares personalizados, flashers/configuradores, receptores Wi-Fi y pilas USB/BT), validar compatibilidad de licencias y preparar la estructura base del repositorio.
- **Requisitos:** Acceso a repositorios upstream de referencia, verificación de `LICENSE`/`NOTICE`, identificación de erratas del silicio RT1061 y definición de `.gitignore` estricto.
- **Evidencias:** Informes técnicos de auditoría (RE/bare-metal, firmwares CFW, herramientas/flashers y Wi-Fi/TinyUSB) y árbol inicial en `/Users/alberto/Documents/AI-Projects/Stadia-controller/` con `.gitignore` y carpetas `firmware/`, `tools/`, `tests/`, `evidence/`, `docs/`, `third_party/`, `releases/`.
- **Pruebas:** Inspección de código fuente, símbolos, mapas de Flash/RAM y licencias reales en archivos `LICENSE`/`NOTICE` upstream.
- **Estado:** `PASS_AUTOMATED` (Completada).
- **Problemas:**
  - `nxp-sdp-overrun` es `GPL-3.0-only` (contagio si se enlaza en un núcleo MIT).
  - Varios repositorios populares (`stadiacast-esp32`, `TommyLiu06`, `luannanxian`, `stadia-hub`) carecen de archivo `LICENSE`.
  - `wxl0055 v2.3-final.bin` es no comercial y sin código fuente.
  - Ninguna herramienta de escritorio existente soporta macOS Apple Silicon de forma nativa.
- **Soluciones:**
  - Adoptar núcleo SUF permisivo (MIT / Apache-2.0) e invocar `nxp-sdp-overrun` únicamente como subproceso externo opcional.
  - Reutilizar exclusivamente fuentes limpias verificadas (`stadia-controller-re` MIT, `hathach/tinyusb` MIT, `GP2040-CE` MIT, `joypad-os` Apache-2.0 sin `libxsm3`, `jkfran/stadiacast` MIT, `Lodolala/Stadia-Flasher` MIT, `stadia-pad-companion` MIT).
- **Trabajo pendiente:** Ninguno en Fase 0.
- **Próxima acción:** Completar Fase 1 de gobernanza y arquitectura.

---

## Fase 1: Gobernanza, Seguridad Hardware, Recuperación y Diseño de Arquitectura
- **Objetivo:** Establecer los documentos permanentes de gobierno, matrices de compatibilidad/funcionalidades, especificación de seguridad hardware, guía de recuperación, registro de bloqueos y plantilla de pruebas.
- **Requisitos:** Consistencia total con los hechos técnicos verificados en Fase 0 y adopción de taxonomía estricta de verificación.
- **Evidencias:** `GOAL.md`, `ROADMAP.md`, `COMPATIBILITY_MATRIX.md`, `FEATURE_MATRIX.md`, `HARDWARE_SAFETY.md`, `RECOVERY.md`, `TEST_REPORT.md`, `CHANGELOG.md`, `BLOQUEOS.md`.
- **Pruebas:** Revisión cruzada de direcciones de memoria, registros, tablas de partición NOR, licencias y políticas de privacidad.
- **Estado:** `PASS_AUTOMATED` (Completada).
- **Problemas:** Ausencia física de mando Stadia (`B-001`) impide validación en vivo de `IOHIDDeviceSetReport` en macOS Apple Silicon durante esta fase.
- **Soluciones:** Documentar explícitamente `B-001` y diseñar la arquitectura de transporte USB con doble backend (`hidapi` + fallback `libusb`).
- **Trabajo pendiente:** Ninguno en Fase 1.
- **Próxima acción:** Completada en `v0.1.0-alpha`.

---

## Fase 2: HAL Base RT1061, Arranque XIP Dual-Slot y Diagnóstico USB
- **Objetivo:** Llevar la base HAL bare-metal DTCM (`stadia-ram-hello` MIT) a un firmware estructurado para `MIMXRT1061` capaz de ejecutarse tanto en RAM (`0x20000000` vía `ROMC`) como en Flash NOR XIP (`0x60040000` Slot A / `0x60840000` Slot B tras `FIELD_RETURN`), con consola CDC-ACM y lector seguro de telemetría I2C/ADC/GPIO.
- **Requisitos:** Toolchain `arm-none-eabi-gcc` (`-mcpu=cortex-m7 -mthumb`), configuración FlexRAM `IOMUXC_GPR_GPR17` (`0xFFAAAAAA`: 384 KiB DTCM + 128 KiB ITCM para modo XIP), buffers USB1 DMA en OCRAM no cacheado (`0x20200000`), y soporte de cabecera `BuildInfo` (`0x747315A2` / `0x4786CD88`) + IVT.
- **Evidencias:** `firmware/core/`, `firmware/hardware/`, `firmware/linker/suf_xip.ld`, `firmware/linker/suf_ram.ld`, `releases/v0.1.0-alpha/suf-xip.bin` (`28.816 B`) y `suf-ram.bin` (`27.792 B`).
- **Pruebas:** Compilación cruzada `arm-none-eabi-gcc 16.2.0` (`0` errores, `0` warnings), verificación `.ocram_dma` (`3.584 B @ 0x20200000`) y verificación IVT/`BuildInfo`.
- **Estado:** `PASS_AUTOMATED` (Compilación y tests host verdes; ejecución en silicio pendiente `B-001`).
- **Problemas:** La carga RAM por `ROMC` se borra tras `PMIC_KILL`; la ejecución XIP persistente exige `FIELD_RETURN` o preservación de `Bootloader A` + `Bootloader KVS`.
- **Soluciones:** Implementados ambos perfiles de enlazado (`suf_ram.ld` para pruebas sin fusibles y `suf_xip.ld` para Slot A) más HAL RT1061 completo.
- **Trabajo pendiente:** Validación física en unidad experimental (`B-001`) y ajuste de `IOMUXC_GPR_GPR17` (`0xFFAAAAAA`) si se amplía DTCM/ITCM en futuras versiones.
- **Próxima acción:** Completada para `v0.1.0-alpha`.

---

## Fase 3: Pila USB TinyUSB y Perfiles Compuestos + Audio UAC1/UAC2
- **Objetivo:** Integrar `hathach/tinyusb` (`dcd_ci_hs.c`) sobre USB1 (`0x402E0000`) con perfiles intercambiables (Stadia HID `18D1:9400`, XInput `045E:02F0` con MS OS 1.0/2.0 driverless, Switch Pro `057E:2009`, DS4 `054C:09CC`, HID estándar) y audio USB bidireccional de 3,5 mm (`WM8904` + `SAI1` + `TS3A227E`).
- **Requisitos:**
  - Activar `CFG_TUSB_MIMXRT1XXX_ERRATA_ERR050101 = 1` y asignar el endpoint ISO IN de micrófono a **`EP 0x87`** (nunca EP1/EP2).
  - Numeración o descriptores UAC1/UAC2 dinámicos según estado del jack (`sin jack` = solo gamepad, `3 polos` = salida auriculares, `4 polos` = auriculares + micrófono).
  - Polling configurable 250 / 500 / 1000 Hz.
  - Descriptores limpios (`GP2040-CE` MIT / `joypad-os` Apache-2.0 sin `libxsm3` LGPL).
- **Evidencias:** `firmware/usb/` (`tusb_config.h`, `usb_descriptors.c`, `usb_device.c`, `tud_xinput.c`), `firmware/profiles/`, `firmware/audio/` (`ts3a227e.c`, `wm8904.c`, `audio_manager.c`) y `third_party/tinyusb/` (`0.17.0` MIT).
- **Pruebas:** Tests en host C de los 5 perfiles, handshake Switch Pro (`0x80`/`0x81`/`0x01`/`0x10`/`0x21`), detección `TS3A227E` y códec `WM8904`, más compilación ARM con descriptor UAC2 de `234 B` (`EP 0x02` OUT + `EP 0x87` IN).
- **Estado:** `PASS_AUTOMATED` (USB/Perfiles/I2C audio) / `EXPERIMENTAL` (`tud_audio_tx_done_pre_load_cb` emite silencio hasta validar DMA RX `SAI1` en hardware).
- **Problemas:** `TinyUSB 0.17.0` `audio_device.c` exige `AUDIO_INT_PROTOCOL_CODE_V2` (`0x20`); captura real de audio I2S requiere hardware físico (`B-001`).
- **Soluciones:** Adoptado UAC2 en `usb_descriptors.c` con `EP 0x87` (`ERR050101`) y re-enumeración dinámica al detectar jack; documentado `shortcut:` de silencio en `usb_device.c`.
- **Trabajo pendiente:** Validar audio bidireccional real sobre `SAI1` DMA al desbloquear `B-001`.
- **Próxima acción:** Completada para `v0.1.0-alpha`.

---

## Fase 4: Bluetooth Classic + BLE HOGP (`BCM43458F`)
- **Objetivo:** Implementar la pila inalámbrica sobre `BCM43458F` (`LPUART3` 115200+ baud, secuencia de arranque `BT_REG_ON` / `BT_DEV_WAKE` / CTS bootstrap LOW) soportando Bluetooth Classic (Switch Pro / Switch 2) y BLE HOGP (`045E:0B13` Xbox Series / Stadia BLE `18D1:9400` / modo compatible Samsung Tizen / ATVV para Android TV).
- **Requisitos:** Extractor local `tools/extract_hcd.py` (para obtener `bcm43458f_hcd.h` de 53.450 B desde un volcado local del usuario), paginación SDP (`ContinuationState` 256 B para macOS), `Auth=0x04` + Link Policy `0x0005` + calibración `0x603D`/`0x6086`/`0x6098` para Switch 2, parche de publicidad BLE para Samsung Tizen (`ADV_IND` + `SCAN_RSP` + `Write Without Response` en `0x2A4C`/`0x2A4E`) y almacenamiento persistente de `Link Keys` fuera de la región BEE destructiva.
- **Evidencias:** `firmware/bluetooth/bt_protocol.{c,h}`, `tools/firmware-builder/extract_hcd.py`, `hal_bt_reset_with_cts_strap()` y `bt_init_optional()` en `main.c`.
- **Pruebas:** Tests unitarios C de iterador `.hcd` (`0xFC2E` -> `0xFC4C*` -> `0xFC4E`), paginación SDP (`ContinuationState`), trama BLE `ADV_IND` / `SCAN_RSP` Samsung Tizen (`045E:0B13`), Link Policy Switch 2 (`0x0005`), gestión de 4 slots BT y tests pytest de `extract_hcd.py`.
- **Estado:** `PASS_AUTOMATED` (Protocolo y extractor) / `BLOCKED` (`B-001` para enlace RF real).
- **Problemas:** No se puede redistribuir `.hcd` en Git (`B-002`); la prueba de emparejamiento real sobre `BCM43458F` requiere hardware físico.
- **Soluciones:** Extractor local `suf-cli extract-hcd` + enlace débil `suf_bcm43458f_hcd` en `main.c`.
- **Trabajo pendiente:** Validar arranque `BCM43458F` y emparejamiento real en plataformas P0/P1 cuando se conecte el mando.
- **Próxima acción:** Completada para `v0.1.0-alpha`.

---

## Fase 5: Entrada Avanzada, Háptica, Energía, LED y Modo Tándem
- **Objetivo:** Completar el motor de procesamiento de entradas, háptica dual, gestión energética, efectos LED en `LP5562` y el Modo Tándem nativo/companion.
- **Requisitos:**
  - Calibración de sticks, eliminación del salto central de ~15 cuentas (11,8%), zonas muertas circulares y cuadradas (`circle` / `square` / `ikun`), curvas de respuesta, gatillos de pelo (*hair triggers*) y modo Francotirador (ej. `Assistant` sostenido).
  - Vibración dual `FlexPWM4` (30 kHz, conversión HD Rumble -> ERM L/R y traducción XInput/DS4/Stadia Report `0x05`) con watchdog de seguridad.
  - LED `LP5562` (`W_PWM` blanco, `G_PWM` naranja/ámbar, `R_PWM` rojo; **canal B sin cablear**) con modos estándar, reactivo a vibración/gatillos, nocturno y sigilo.
  - Batería `BQ2742X` + carga `BQ25601`, suspensión `STOP` (~15 mA con despertar por botón `Stadia` IRQ 82) y apagado seguro `PMIC_KILL`.
  - **Modo Tándem**: permitir conectar/combinar un segundo controlador o puente auxiliar (ej. USB HID passthrough / entrada cooperativa o mapeo dual) en el flujo de perfiles.
- **Evidencias:** `firmware/input/input_pipeline.{c,h}`, `firmware/haptics/haptics.{c,h}`, `firmware/power/power.{c,h}`, `firmware/settings/settings.{c,h}` (`196 B` + CRC-32).
- **Pruebas:** Tests unitarios C en `test_suf_firmware.c`: calibración, zonas muertas (`NONE/CIRCULAR/RADIAL/SQUARE_IKUN`), curvas, gatillos Hall, modo Francotirador, `suf_input_merge_tandem()`, háptica `FlexPWM4` sin `DISMAP1`, LED `LP5562` W/O/R y máquina de estados `BQ2742X`/`STOP`.
- **Estado:** `PASS_AUTOMATED` (`EXPERIMENTAL` en `SUF_VENDOR_PERSIST`: conserva ajustes en RAM hasta asignar sector NOR dedicado).
- **Problemas:** Escritura persistente en Flash NOR desde runtime requiere validar sector libre sin tocar `BEE Region 1` ni `Bootloader KVS` en hardware.
- **Soluciones:** Documentado `shortcut:` en `main.c`; serialización CRC-32 (`196 B`) lista en `settings.c`.
- **Trabajo pendiente:** Asignar y validar en hardware el sector NOR para `SUF_VENDOR_PERSIST` (`B-001`).
- **Próxima acción:** Completada para `v0.1.0-alpha`.

---

## Fase 6: Modo Wi-Fi / Companion Local (`stadiacast`-compatible)
- **Objetivo:** Habilitar conectividad Wi-Fi (`USDHC1` en `BCM43458F`) y un compañero Wi-Fi multiplataforma (`tools/wifi-companion/`) compatible con el protocolo Gotham (`DNS` `:53`, `SNTP` `:123`, `HTTPS` `:443`, `DTLS 1.2 + SRTP`, WebRTC/ICE y audio/micrófono Opus 48 kHz), corrigiendo las brechas de seguridad detectadas en `stadiacast`.
- **Requisitos:**
  - En firmware/stock Gotham: compatibilidad con aprovisionamiento BLE (`0xFE2C`/`0xFEA0`), bloqueo TLS de Clearcut (`play.googleapis.com`), juego a 250 Hz (`YetiGamePollMs = 4` en stock parcheado o nativo en SUF), háptica con refresco < 5 s y micrófono integrado Opus mono.
  - En `tools/wifi-companion/` (derivado limpio de `jkfran/stadiacast` MIT): **bind configurable (no `0.0.0.0` sin aviso)**, verificación estricta de huella DTLS (cerrar sesión en mismatch), autenticación de endpoints de control (`/_status`, `/_rumble`, `/_audio`), y sin almacenamiento de secretos/audio en claro por defecto.
- **Evidencias:** `firmware/wifi/wifi_manager.{c,h}` (`SRC_GPR7 = 2`), `tools/firmware-builder/stock_patcher.py` (`gotham_316382`), `tools/wifi-companion/suf_wifi_guard.py`.
- **Pruebas:** Tests C de handoff `SRC_GPR7 = 2` (con validación de Slot B no vacío) y tests pytest de `WifiSecurityGuard` (rechazo `0.0.0.0`/CIDR público, DTLS fail-closed, auth Bearer loopback, mic mute por defecto, DNS allowlist) y parcheo `gotham_316382`.
- **Estado:** `PASS_AUTOMATED` (Coexistencia Slot B + `suf_wifi_guard.py`) / `NOT_TESTED` (driver SDIO `USDHC1` en firmware SUF).
- **Problemas:** Soporte Wi-Fi nativo dentro del firmware SUF requeriría blob WLAN propietario de `BCM43458F` por `USDHC1`.
- **Soluciones:** Coexistencia limpia mediante handoff `SRC_GPR7 = 2` hacia Gotham `316382` en Slot B protegido por `suf_wifi_guard.py`.
- **Trabajo pendiente:** Validar handoff físico y sesión Gotham en hardware (`B-001`).
- **Próxima acción:** Completada para `v0.1.0-alpha`.

---

## Fase 7: Suite de Escritorio Unificada (macOS Apple Silicon + Windows + Linux)
- **Objetivo:** Construir **SUF Studio** (`tools/suf-studio/`, `tools/flasher/`, `tools/firmware-builder/`, `tools/configurator/`, `tools/diagnostics/`) en **Rust (`suf-core`) + Tauri 2 + React/Tailwind**, nativo para **macOS Apple Silicon (`aarch64-apple-darwin`)**, Windows y Linux.
- **Requisitos:**
  - **Flasher**: Pre-captura de serie en `18D1:9400` y bloqueo `91`–`94`, chequeo vivo de HAB (`0x0505`), validación previa de `FIELD_RETURN` antes de flashloader, chequeo de slot inactivo no vacío, respaldo cancelable con `flashReadFast32()` y borrado de parciales, recuperación `SRC_GPR7 = 2` (App B), parcheo dinámico de nombres USB/BLE, e invocación aislada de `nxp-sdp-overrun` (`GPL-3.0-only`) como helper externo.
  - **Firmware Builder**: Selección de perfiles, zonas muertas, mapeo `Assistant`/`Capture`, frecuencia 250/500/1000 Hz y compilación/parcheo verificable por SHA-256.
  - **Configurator & Diagnostics**: Inspector HID en tiempo real, `RateProbe` (Hz, mediana, jitter, paquetes perdidos), probador de vibración dual, estado de batería y gestor de perfiles/curvas.
- **Evidencias:** `tools/flasher/` (`cli.py`, `transport.py`, `sdp.py`, `flashloader.py`, `safety.py`, `backup.py`, `unlock.py`), `tools/configurator/protocol.py`, `tools/diagnostics/` (`rate_probe.py`, `selfcheck.py`), `tools/suf-studio/` (`server.py`, `app.py`, `launch_macos.sh`, `web/`).
- **Pruebas:** `pytest -q tests/tools tests/integration` (**40 passed, 0 failed**), `node --check tools/suf-studio/web/app.js` (**OK**).
- **Estado:** `PASS_AUTOMATED` (Implementado en Python + FastAPI + Web UI ES/EN en `127.0.0.1`; transporte USB real pendiente `B-001`).
- **Problemas:** En macOS Apple Silicon sigue pendiente comprobar en hardware real si `hidapi` acepta el reporte de 2.047 B (`0xFF`) de `nxp-sdp-overrun` o requiere `sudo` + `libusb` (`B-001`).
- **Soluciones:** Implementados transporte USB dual (`HidTransport` + `MockTransport`), guardas `91`–`94`, `HAB 0x0505`, `flashReadFast32()`, `SRC_GPR7 = 2`, invocación aislada GPL-3.0 `nxp-sdp-overrun` y modo simulador `--mock` en `SUF Studio`.
- **Trabajo pendiente:** Verificar transporte en vivo sobre MacBook Pro M1 Pro al conectar mando físico (`B-001`).
- **Próxima acción:** Completada para `v0.1.0-alpha`.

---

## Fase 8: Pruebas Automatizadas, Regresión e Integración CI
- **Objetivo:** Consolidar una suite CI completa que verifique compilación de firmware, análisis estático, pruebas unitarias de herramientas, simuladores de protocolo y verificación de licencias/privacidad en cada commit.
- **Requisitos:** Workflows en `.github/workflows/`, cobertura en `tests/firmware/`, `tests/tools/` y `tests/integration/`, comprobación automática de que no existan `.bin`/`.hcd`/dumps en Git.
- **Evidencias:** `.github/workflows/ci.yml`, `tests/firmware/test_suf_firmware.c`, `tests/tools/`, `tests/integration/test_end_to_end.py`, `tools/firmware-builder/hygiene_check.py`, `releases/v0.1.0-alpha/`.
- **Pruebas:** `make -C firmware host-test xip ram` (**179 C tests passed**, `arm-none-eabi-gcc 16.2.0` 0 warnings), `pytest -q tests/tools tests/integration` (**40 passed**), `hygiene_check.py` (**PASSED**), `node --check` (**OK**).
- **Estado:** `PASS_AUTOMATED` (Completada).
- **Problemas:** Ninguno de CI puro; la validación hardware real pertenece a la Fase 9.
- **Soluciones:** Cobertura completa con mocks deterministas (`MockTransport`, `MockConfigDevice`) e inspección binaria de ELF/SHA-256.
- **Trabajo pendiente:** Ninguno en Fase 8.
- **Próxima acción:** Completada para `v0.1.0-alpha`.

---

## Fase 9: Certificación en Hardware Real (`PASS_HARDWARE`) y Lanzamiento `v1.0`
- **Objetivo:** Ejecutar la certificación completa en la unidad experimental física (y plataformas P0/P1/P2 disponibles), capturar evidencias en `evidence/` y publicar el lanzamiento reproducible `v1.0`.
- **Requisitos:** Resolución de [`B-001`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/BLOQUEOS.md) (conexión física de mando Stadia H2B al MacBook Pro M1 Pro), volcado NOR de 16 MiB resguardado, prueba controlada de `nxp-sdp-overrun` en macOS Apple Silicon, quema de `FIELD_RETURN` en la unidad experimental, y cumplimiento de los 18 puntos de [GOAL.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/GOAL.md).
- **Evidencias:** Documentación final generada (`README.md`, `docs/MANUAL_ES.md`, `docs/ARCHITECTURE.md`, `releases/v0.1.0-alpha/RELEASE_NOTES.md`) y pre-release `v0.1.0-alpha` empaquetada (`SHA256SUMS.txt` + `manifest.json`). Capturas reales en `evidence/` pendientes.
- **Pruebas:** Matriz completa de [COMPATIBILITY_MATRIX.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/COMPATIBILITY_MATRIX.md) y [FEATURE_MATRIX.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/FEATURE_MATRIX.md) pendientes de hardware físico.
- **Estado:** `BLOCKED` (`B-001` — `v0.1.0-alpha` empaquetada y documentada; certificación `PASS_HARDWARE` y lanzamiento `v1.0` bloqueados hasta conectar mando físico).
- **Problemas:** Sin unidad física conectada no puede emitirse ningún `PASS_HARDWARE`.
- **Soluciones:** Mantener registro estricto de estado y ejecutar todo el protocolo de seguridad de [HARDWARE_SAFETY.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/HARDWARE_SAFETY.md) en cuanto se disponga del mando.
- **Trabajo pendiente:** Conectar unidad experimental, realizar backup 16 MiB, certificar todas las pruebas de campo y emitir `v1.0`.
- **Próxima acción:** Conectar el mando Stadia por USB-C para desbloquear `B-001`.
