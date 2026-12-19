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
- **Estado:** `EXPERIMENTAL` (Activa — generando documentación base).
- **Problemas:** Ausencia física de mando Stadia (`B-001`) impide validación en vivo de `IOHIDDeviceSetReport` en macOS Apple Silicon durante esta fase.
- **Soluciones:** Documentar explícitamente `B-001` y diseñar la arquitectura de transporte USB con doble backend (`hidapi` + fallback `libusb` elevado para el reporte 2047 B `0xFF`).
- **Trabajo pendiente:** Revisar artefactos generados y definir esqueletos de compilación para Fase 2.
- **Próxima acción:** Iniciar Fase 2 creando el esqueleto HAL RT1061 (`firmware/core`, `firmware/linker`, `firmware/hardware`) compilable con `arm-none-eabi-gcc`.

---

## Fase 2: HAL Base RT1061, Arranque XIP Dual-Slot y Diagnóstico USB
- **Objetivo:** Llevar la base HAL bare-metal DTCM (`stadia-ram-hello` MIT) a un firmware estructurado para `MIMXRT1061` capaz de ejecutarse tanto en RAM (`0x20000000` vía `ROMC`) como en Flash NOR XIP (`0x60040000` Slot A / `0x60840000` Slot B tras `FIELD_RETURN`), con consola CDC-ACM y lector seguro de telemetría I2C/ADC/GPIO.
- **Requisitos:** Toolchain `arm-none-eabi-gcc` (`-mcpu=cortex-m7 -mthumb`), configuración FlexRAM `IOMUXC_GPR_GPR17` (`0xFFAAAAAA`: 384 KiB DTCM + 128 KiB ITCM para modo XIP), buffers USB1 DMA en OCRAM no cacheado (`0x20200000`), y soporte de cabecera `BuildInfo` (`0x747315A2` / `0x4786CD88`) + IVT.
- **Evidencias:** Código fuente en `firmware/core/`, `firmware/hardware/`, `firmware/linker/`, binarios ELF/BIN compilados en CI y logs de prueba unitaria de parsers.
- **Pruebas:** Compilación cruzada automatizada (objetivos DTCM RAM y XIP Slot A/B), verificación de mapa de memoria (`.ocram_dma` fuera de DTCM) y tests unitarios de lectura/escritura de estructuras `BuildInfo`/IVT.
- **Estado:** `NOT_TESTED`.
- **Problemas:** La carga RAM por `ROMC` se borra tras `PMIC_KILL`; la ejecución XIP persistente exige `FIELD_RETURN` o preservación de `Bootloader A` + `Bootloader KVS`.
- **Soluciones:** Soportar ambos perfiles de enlazado (`ram_dtcm.ld` para pruebas sin fusibles y `xip_slot_a.ld` / `xip_slot_b.ld` para unidades con `FIELD_RETURN`).
- **Trabajo pendiente:** Portar inicialización de relojes, GPIO (17 botones + `GPIO2_10` Hall enable + `PMIC_KILL`), ADC1 (6 canales), `LPI2C1`/`LPI2C2` (`BQ2742X` wake pulse `GPIO_B1_12`, `BQ25601`, `LP5562`, `WM8904`, `TS3A227E`) y `FlexPWM4` (`XBARA1` sin tocar `DISMAP1`).
- **Próxima acción:** Implementar `firmware/linker/` y `firmware/hardware/` con test de compilación CI.

---

## Fase 3: Pila USB TinyUSB y Perfiles Compuestos + Audio UAC1/UAC2
- **Objetivo:** Integrar `hathach/tinyusb` (`dcd_ci_hs.c`) sobre USB1 (`0x402E0000`) con perfiles intercambiables (Stadia HID `18D1:9400`, XInput `045E:02F0` con MS OS 1.0/2.0 driverless, Switch Pro `057E:2009`, DS4 `054C:09CC`, HID estándar) y audio USB bidireccional de 3,5 mm (`WM8904` + `SAI1` + `TS3A227E`).
- **Requisitos:**
  - Activar `CFG_TUSB_MIMXRT1XXX_ERRATA_ERR050101 = 1` y asignar el endpoint ISO IN de micrófono a **`EP 0x87`** (nunca EP1/EP2).
  - Numeración o descriptores UAC1/UAC2 dinámicos según estado del jack (`sin jack` = solo gamepad, `3 polos` = salida auriculares, `4 polos` = auriculares + micrófono).
  - Polling configurable 250 / 500 / 1000 Hz.
  - Descriptores limpios (`GP2040-CE` MIT / `joypad-os` Apache-2.0 sin `libxsm3` LGPL).
- **Evidencias:** `firmware/usb/`, `firmware/profiles/`, `firmware/audio/`, tests de validación de descriptores USB y prueba de handshake Switch Pro (`0x80`/`0x81`/subcmd `0x01`).
- **Pruebas:** Tests en host/emulación de descriptores USB (longitud, endpoints <= 8, asignación `EP 0x87`), serialización de reportes XInput/Switch/DS4/Stadia y lógica de re-enumeración por detección `TS3A227E`.
- **Estado:** `NOT_TESTED`.
- **Problemas:** Errata `ERR050101` en RT1061 rev A0 (`106XA0`); límite de 8 endpoints bidireccionales en `CHIPIDEA_HS`; pánico Horizon OS `2162-0002` en Switch si falta ACK correcto en subcomando `0x01`; choque de driver `xpad` en Android TV si se usa VID/PID no listado en `xpad_device[]`.
- **Soluciones:** Fijar ISO IN en `EP 0x87`; usar 4 EPs en 1P+Audio (EP0, EP1 gamepad, EP2 ISO OUT, EP7 ISO IN); implementar respuesta completa `0x01`/`0x02`/`0x10`/`0x21` en Switch Pro; ofrecer modo XInput estándar (`045E:028E`/`02F0`) y modo DS4/HID separado por interfaz (no multi-Report-ID) para Android TV/Linux.
- **Trabajo pendiente:** Integrar TinyUSB submodule/vendor, driver `usbd_class_driver_t` XInput sin `libxsm3`, codec `WM8904` + `SAI1` + DMA I2S.
- **Próxima acción:** Definir `firmware/usb/usb_descriptors.c` y pruebas unitarias de descriptores.

---

## Fase 4: Bluetooth Classic + BLE HOGP (`BCM43458F`)
- **Objetivo:** Implementar la pila inalámbrica sobre `BCM43458F` (`LPUART3` 115200+ baud, secuencia de arranque `BT_REG_ON` / `BT_DEV_WAKE` / CTS bootstrap LOW) soportando Bluetooth Classic (Switch Pro / Switch 2) y BLE HOGP (`045E:0B13` Xbox Series / Stadia BLE `18D1:9400` / modo compatible Samsung Tizen / ATVV para Android TV).
- **Requisitos:** Extractor local `tools/extract_hcd.py` (para obtener `bcm43458f_hcd.h` de 53.450 B desde un volcado local del usuario), paginación SDP (`ContinuationState` 256 B para macOS), `Auth=0x04` + Link Policy `0x0005` + calibración `0x603D`/`0x6086`/`0x6098` para Switch 2, parche de publicidad BLE para Samsung Tizen (`ADV_IND` + `SCAN_RSP` + `Write Without Response` en `0x2A4C`/`0x2A4E`) y almacenamiento persistente de `Link Keys` fuera de la región BEE destructiva.
- **Evidencias:** `firmware/bluetooth/`, `tools/extract_hcd.py`, pruebas de parseo HCI/L2CAP/SDP/GATT y trama de publicidad BLE.
- **Pruebas:** Pruebas unitarias de máquina de estados HCI, fragmentos SDP paginados, codificación/decodificación de reportes BLE HID/rumble (`0x05` Stadia / Xbox BLE) y verificación de tamaño/checksum del `.hcd` generado localmente.
- **Estado:** `NOT_TESTED`.
- **Problemas:** No se puede redistribuir `.hcd` en Git (`B-002`); los televisores Samsung Tizen pierden reconexión automática tras ciclo de energía en implementaciones actuales; la pila Classic y BLE deben coexistir limpiamente sobre `BCM43458F`.
- **Soluciones:** Extractor obligatorio en build local con verificación SHA-256; almacenamiento estructurado de `Link Keys` y LTK BLE; flujo rápido de re-emparejamiento con `Assistant` o `Stadia + Y`.
- **Trabajo pendiente:** Implementar controlador UART+DMA `LPUART3`, cargador `.hcd`, gestor GATT/HOGP y perfiles BT.
- **Próxima acción:** Portar driver `LPUART3` + cargador `.hcd` desde `stadia-controller-re` y diseñar abstracción de perfiles BT.

---

## Fase 5: Entrada Avanzada, Háptica, Energía, LED y Modo Tándem
- **Objetivo:** Completar el motor de procesamiento de entradas, háptica dual, gestión energética, efectos LED en `LP5562` y el Modo Tándem nativo/companion.
- **Requisitos:**
  - Calibración de sticks, eliminación del salto central de ~15 cuentas (11,8%), zonas muertas circulares y cuadradas (`circle` / `square` / `ikun`), curvas de respuesta, gatillos de pelo (*hair triggers*) y modo Francotirador (ej. `Assistant` sostenido).
  - Vibración dual `FlexPWM4` (30 kHz, conversión HD Rumble -> ERM L/R y traducción XInput/DS4/Stadia Report `0x05`) con watchdog de seguridad.
  - LED `LP5562` (`W_PWM` blanco, `G_PWM` naranja/ámbar, `R_PWM` rojo; **canal B sin cablear**) con modos estándar, reactivo a vibración/gatillos, nocturno y sigilo.
  - Batería `BQ2742X` + carga `BQ25601`, suspensión `STOP` (~15 mA con despertar por botón `Stadia` IRQ 82) y apagado seguro `PMIC_KILL`.
  - **Modo Tándem**: permitir conectar/combinar un segundo controlador o puente auxiliar (ej. USB HID passthrough / entrada cooperativa o mapeo dual) en el flujo de perfiles.
- **Evidencias:** `firmware/input/`, `firmware/haptics/`, `firmware/power/`, `firmware/settings/`, tests de matemática de punto fijo.
- **Pruebas:** Pruebas unitarias en C/Python de curvas de sticks (límites `±127`/`±32767`, ausencia de overflow en `circle`/`square`), máquina de estados de batería/LED y persistencia de ajustes en NOR/NVS.
- **Estado:** `NOT_TESTED`.
- **Problemas:** Escribir en `FlexPWM4.DISMAP1` (+0x2E) provoca `BusFault` en RT1061; los triggers Hall (`ADC1_IN8`/`IN13`) flotan a ~330 si `GPIO2_10` no está en `0`; el canal azul del `LP5562` no tiene LED conectado en el PCB.
- **Soluciones:** Aserciones en tiempo de compilación/test que prohíban accesos a `DISMAP1`; inicialización obligatoria de `GPIO2_10 = 0`; paleta LED restringida a blanco/ámbar/rojo.
- **Trabajo pendiente:** Implementar `firmware/input/`, `firmware/haptics/`, `firmware/power/` y diseño de protocolo Modo Tándem.
- **Próxima acción:** Escribir biblioteca de matemática de sticks/gatillos en punto fijo con suite de tests.

---

## Fase 6: Modo Wi-Fi / Companion Local (`stadiacast`-compatible)
- **Objetivo:** Habilitar conectividad Wi-Fi (`USDHC1` en `BCM43458F`) y un compañero Wi-Fi multiplataforma (`tools/wifi-companion/`) compatible con el protocolo Gotham (`DNS` `:53`, `SNTP` `:123`, `HTTPS` `:443`, `DTLS 1.2 + SRTP`, WebRTC/ICE y audio/micrófono Opus 48 kHz), corrigiendo las brechas de seguridad detectadas en `stadiacast`.
- **Requisitos:**
  - En firmware/stock Gotham: compatibilidad con aprovisionamiento BLE (`0xFE2C`/`0xFEA0`), bloqueo TLS de Clearcut (`play.googleapis.com`), juego a 250 Hz (`YetiGamePollMs = 4` en stock parcheado o nativo en SUF), háptica con refresco < 5 s y micrófono integrado Opus mono.
  - En `tools/wifi-companion/` (derivado limpio de `jkfran/stadiacast` MIT): **bind configurable (no `0.0.0.0` sin aviso)**, verificación estricta de huella DTLS (cerrar sesión en mismatch), autenticación de endpoints de control (`/_status`, `/_rumble`, `/_audio`), y sin almacenamiento de secretos/audio en claro por defecto.
- **Evidencias:** `firmware/wifi/`, `tools/wifi-companion/`, esquemas protobuf y pruebas de handshake local loopback.
- **Pruebas:** Tests automatizados de DNS sink, SNTP, handshake DTLS+SRTP loopback, codificación/decodificación Opus y pruebas de seguridad de endpoints HTTP.
- **Estado:** `NOT_TESTED`.
- **Problemas:** No reutilizar código de `erikb-lab/stadiacast-esp32` (sin licencia); soporte Wi-Fi requiere firmware WLAN en `BCM43458F` por `USDHC1` (aún no implementado en bare-metal `stadia-controller-re`).
- **Soluciones:** Fasear el companion Wi-Fi primero contra stock Gotham (`316382` en Slot B) y posteriormente integrar driver `USDHC1` en firmware SUF si aporta valor sobre BLE/USB.
- **Trabajo pendiente:** Evaluar driver SDIO `BCM43458F` para `USDHC1` y construir `tools/wifi-companion/` endurecido en seguridad.
- **Próxima acción:** Definir interfaz de `tools/wifi-companion/` sobre `jkfran/stadiacast` MIT con endurecimiento DTLS/HTTP.

---

## Fase 7: Suite de Escritorio Unificada (macOS Apple Silicon + Windows + Linux)
- **Objetivo:** Construir **SUF Studio** (`tools/suf-studio/`, `tools/flasher/`, `tools/firmware-builder/`, `tools/configurator/`, `tools/diagnostics/`) en **Rust (`suf-core`) + Tauri 2 + React/Tailwind**, nativo para **macOS Apple Silicon (`aarch64-apple-darwin`)**, Windows y Linux.
- **Requisitos:**
  - **Flasher**: Pre-captura de serie en `18D1:9400` y bloqueo `91`–`94`, chequeo vivo de HAB (`0x0505`), validación previa de `FIELD_RETURN` antes de flashloader, chequeo de slot inactivo no vacío, respaldo cancelable con `flashReadFast32()` y borrado de parciales, recuperación `SRC_GPR7 = 2` (App B), parcheo dinámico de nombres USB/BLE, e invocación aislada de `nxp-sdp-overrun` (`GPL-3.0-only`) como helper externo.
  - **Firmware Builder**: Selección de perfiles, zonas muertas, mapeo `Assistant`/`Capture`, frecuencia 250/500/1000 Hz y compilación/parcheo verificable por SHA-256.
  - **Configurator & Diagnostics**: Inspector HID en tiempo real, `RateProbe` (Hz, mediana, jitter, paquetes perdidos), probador de vibración dual, estado de batería y gestor de perfiles/curvas.
- **Evidencias:** Código fuente en `tools/`, builds nativos `aarch64-apple-darwin`, `x86_64-pc-windows-msvc` y `x86_64-unknown-linux-gnu`.
- **Pruebas:** Tests unitarios Rust (`cargo test`) de protocolos SDP (`0x0505`, `0x0404`, `0x0B0B`), `blhost` (`15A2:0073`), parser `BuildInfo`/`FCB`, mock HID y tests de UI.
- **Estado:** `NOT_TESTED`.
- **Problemas:** En macOS, `IOUSBHIDDriver` captura `1FC9:0135` y requiere verificar si `IOHIDDeviceSetReport` permite el reporte 2047 B (`0xFF`) o si el desbloqueo único `nxp-sdp-overrun` necesita elevación temporal `sudo` + `libusb` (`B-001`).
- **Soluciones:** Implementar abstracción `TransportBackend` con soporte `hidapi` nativo (para `FR Blank` / Flashloader / OEM) y ruta aislada privilegiada opcional en macOS/Windows (WinUSB temporal) solo para el desbloqueo único de `SP/SE Blank`.
- **Trabajo pendiente:** Inicializar workspace Cargo + Tauri 2 y módulos Python auxiliares si se requieren.
- **Próxima acción:** Crear arquitectura de `suf-core` en Rust con traits de transporte HID/USB y tests mock.

---

## Fase 8: Pruebas Automatizadas, Regresión e Integración CI
- **Objetivo:** Consolidar una suite CI completa que verifique compilación de firmware, análisis estático, pruebas unitarias de herramientas, simuladores de protocolo y verificación de licencias/privacidad en cada commit.
- **Requisitos:** Workflows en `.github/workflows/`, cobertura en `tests/firmware/`, `tests/tools/` y `tests/integration/`, comprobación automática de que no existan `.bin`/`.hcd`/dumps en Git.
- **Evidencias:** Logs de CI en verde (`PASS_AUTOMATED`) y actualización de [TEST_REPORT.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/TEST_REPORT.md).
- **Pruebas:** `arm-none-eabi-gcc` build matrix, `cargo test`, `pytest`, verificador de tamaños de secciones ELF/Flash y escáner de higiene binaria/licencias.
- **Estado:** `NOT_TESTED`.
- **Problemas:** Ninguno de CI puro; la validación hardware real pertenece a la Fase 9.
- **Soluciones:** Usar mocks de transporte HID/SDP/Flashloader para validar toda la lógica de seguridad (bloqueo `91`–`94`, slot vacío, `BuildInfo`, `flashReadFast32`, rollback `SRC_GPR7 = 2`) sin arriesgar hardware ni depender de USB conectado.
- **Trabajo pendiente:** Configurar pipelines CI y baterías de regresión.
- **Próxima acción:** Añadir esqueleto de tests en `tests/` junto con los primeros módulos de Fase 2.

---

## Fase 9: Certificación en Hardware Real (`PASS_HARDWARE`) y Lanzamiento `v1.0`
- **Objetivo:** Ejecutar la certificación completa en la unidad experimental física (y plataformas P0/P1/P2 disponibles), capturar evidencias en `evidence/` y publicar el lanzamiento reproducible `v1.0`.
- **Requisitos:** Resolución de [`B-001`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/BLOQUEOS.md) (conexión física de mando Stadia H2B al MacBook Pro M1 Pro), volcado NOR de 16 MiB resguardado, prueba controlada de `nxp-sdp-overrun` en macOS Apple Silicon, quema de `FIELD_RETURN` en la unidad experimental, y cumplimiento de los 18 puntos de [GOAL.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/GOAL.md).
- **Evidencias:** Capturas USB/HID/BT, logs `cdc` / `RateProbe`, mediciones de consumo en `STOP`, pruebas reales en plataformas P0 y artefactos finales en `releases/`.
- **Pruebas:** Matriz completa de [COMPATIBILITY_MATRIX.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/COMPATIBILITY_MATRIX.md) y [FEATURE_MATRIX.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/FEATURE_MATRIX.md).
- **Estado:** `BLOCKED` (Bloqueado por `B-001` — sin hardware físico conectado).
- **Problemas:** Sin unidad física conectada no puede emitirse ningún `PASS_HARDWARE`.
- **Soluciones:** Mantener registro estricto de estado y ejecutar todo el protocolo de seguridad de [HARDWARE_SAFETY.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/HARDWARE_SAFETY.md) en cuanto se disponga del mando.
- **Trabajo pendiente:** Conectar unidad experimental, realizar backup 16 MiB, certificar todas las pruebas de campo y emitir `v1.0`.
- **Próxima acción:** Conectar el mando Stadia por USB-C para desbloquear `B-001`.
