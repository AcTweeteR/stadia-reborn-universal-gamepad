# 0.9.0-alpha

- **Selección automática de transporte Bluetooth por perfil + recuperación por botones en `suf-xip`:**
  - En `suf-xip`, `Xbox/XInput` (`Stadia + A`) y `Universal HID` (`Stadia + L1`) arrancan automáticamente en **BLE HOGP** (`"Xbox Wireless Controller"` / `"SUF Universal Gamepad"`) para **Apple (macOS/iOS/iPadOS/tvOS), Android/Google TV/Fire TV, Smart TVs, Windows, Linux y Steam**.
  - `Switch Pro` (`Stadia + B`), `DS4` (`Stadia + X`) y `Stadia` (`Stadia + Y`) arrancan en **Bluetooth Classic HID** (`"Pro Controller"` / `"Wireless Controller"` / `"Stadia Controller"`) para **Nintendo Switch / Switch 2, PXPlay/Remote Play, PC, macOS y Android**.
  - Combinaciones de recuperación en arranque activadas en `suf-xip`: `Stadia + Capture + L1 + R1` vuelve a **Google Slot B (`SRC_GPR7 = 0x02`)** y `Options + Assistant + A + Y` entra en **NXP SDP**.
- **Documentación y Guía de Modos bilingüe (EN → ES) integrada en el repo y en la app:**
  - Nuevo [MODES.md](MODES.md), secciones actualizadas en `README.md`, `PORTABLE_ES.md` (`LEEME.md` dentro de los zips de macOS y Windows) y **Paso 6 · Modos y Atajos** directamente dentro del Asistente Todo-en-Uno de **SUF Studio**.

# 0.8.0-alpha

- **Inyección local de Bluetooth `.hcd` sin compilador ARM (`HCD1` @ `0x60080000`, `PASS_HARDWARE`):**
  - El binario open-source MIT `suf-xip.bin` (`57,108 B`, con `TRNG` hardware habilitado) lee automáticamente el `bcm43458f.hcd` local del usuario desde el hueco Flash dedicado `0x60080000` (`HCD1` + longitud + CRC-32 IEEE), verificado en hardware real (`ver = 0.8.0`, `rate = 1000 Hz`, `soc = 63 %`, `4093 mV`, `bt_state = 4 READY`, `faults = 0`, `boot_err = 0`, `Bootloader A val_rc = 0`).
- **SUF Studio All-in-One (`v0.8.0-alpha`, `macOS arm64` + `Windows x64`):**
  - `POST /api/wizard/flash-slot-a`: flashea `suf-xip.bin` en `0x040000` + inyecta automáticamente `bcm43458f.hcd` en `0x080000` + verifica SHA-256 de ambas regiones + valida `Bootloader A (val_rc = 0)` + reinicio autónomo automático (`auto_reboot = true`).
  - `POST /api/wizard/unlock-permanent`: paso guiado opcional para invocar `nxp-sdp-overrun --permanent` externo con confirmación `REOPEN` (sin redistribuir código GPL-3.0).

# 0.7.0-alpha

- **Arranque autónomo persistente desde NOR Flash Slot A + Bluetooth Classic real (`PASS_HARDWARE`, unidad `PVT` `9B13**********` en macOS Apple Silicon):**
  - **Desbloqueo permanente `FIELD_RETURN` verificado:** `FR Blank RT Family` (`1FC9:0135`, `HAB = OPEN` permanente sin `ROMC`).
  - **Flasheador NOR exclusivo de Slot A (`0xFA` borrado 4 KiB, `0xFB` programación 256 B) + verificación SHA-256 bit a bit (`0xF9`):** bloqueado en firmware C estrictamente a `0x040000..0x7FFFFF` (FCB `0x000000`, Factory KVS, Bootloader A `0x800000` y Slot B `0x840000` quedan 100 % intactos).
  - **Contrato real de Google Bootloader A (`0x6080200C`) implementado y validado en silicio (`val_rc = 0`):** tabla de vectores en `0x60040000` con centinela `0xFFFFFFFF` en `+0x3FC`, `vector[7] -> IVT @ 0x60040600`, `BuildInfo @ 0x60040400`, cabecera CSF vacía HAB 4.2 (`D4 00 04 42`) en `IVT+0x30`, limpieza de MPU y cachés I/D Cortex-M7 al arranque XIP, y señalización `SRC_GPR7` (`kSwitchToAppA` / `kBootAttemptPassed`).
  - **Bluetooth Classic `BCM43458F` real operativo desde Flash NOR:** carga de los 228 comandos del `.hcd` local en `LPUART3` (`IOMUXC_GPR28/29`, `BT_DEV_WAKE` activo a nivel bajo, `TRNG`) alcanzando `bt_state = 4 (READY)` con `faults = 0` y `boot_err = 0`, junto con USB a `1000 Hz`, telemetría real de batería (`BQ2742X`, `3975 mV`, `32 %`) y reinicio software a SDP (`0xF7 -> 0x03`).
- **SUF Studio All-in-One (`v0.7.0-alpha`, `macOS arm64` + `Windows x64`):**
  - Paso 5 integrado en el Asistente Guiado Todo-en-Uno: **Flasheo persistente a Slot A (`POST /api/wizard/flash-slot-a`)** con confirmación explícita `FLASH_SLOT_A` y verificación SHA-256 completa, dejando Slot B intacto como respaldo.

# 0.6.0-alpha

- **Primera validación física en hardware real (`PASS_HARDWARE`, unidad `PVT` `9B13**********` en macOS Apple Silicon):**
  - Lectura SDP (`1FC9:0135` `HAB CLOSED` → `OPEN` vía `ROMC` temporal, `DIGPROG = 0x006C0000`, `OCOTP_CFG0 = 0x40B28C03`).
  - Arranque volátil en DTCM (`suf-ram-minimal.bin`): telemetría real `BQ2742X`/`BQ25601`, lectura ADC centrada, cambio de perfil en vivo (`045E:02F0` → `1209:945F`) y sondeo USB real a `992.31 Hz` (`1.000 ms` mediana).
  - Lector NOR en solo lectura por ROM API (`0xF9`): respaldo privado de `low_256k.bin` (`FCB` + `Boot IVT` + `Factory KVS`), `bootloader_a_128k.bin` y `app_a_1m.bin`, más extracción local de `bcm43458f.hcd` (`53,450 B`, `228` comandos) y enlace limpio `private-hcd-check`.
- **SUF Studio All-in-One (`macOS arm64` + `Windows x64`):**
  - Asistente Guiado Todo-en-Uno (`00 · Asistente Todo-en-Uno`, `/api/wizard/{state,ram-boot,nor-backup,profile}`, detección `18D1:946B` por `pyusb`).
  - Empaquetado automático en GitHub Releases (`SUF-Studio-macOS-arm64.zip` y `SUF-Studio-Windows-x64.zip`). La instalación persistente en Flash NOR y el eFuse `FIELD_RETURN` siguen deshabilitados (`installation_allowed: false`).

# 0.5.0-alpha

- Consulta de audio macOS y prueba del gamepad por USB en Studio sin cambiar el firmware.
- [Puente opcional](PUENTE_ES.md) para USB o eventos de Stadiacast, con adaptadores de macOS, Linux y Windows.
- Relojes, protección de motores y correcciones del WM8904 y del informe USB de Stadia.
- Seis imágenes de análisis. La instalación continúa bloqueada. [Pruebas y limitaciones](VALIDACION_050.md).

# 0.4.0-alpha

- SUF Studio para Apple Silicon con ventana Swift y WebKit, modo de simulación y diagnóstico de lectura.
- Integración de colas SAI1/eDMA, parada ante fallos y modelo de inicialización TRNG. Periféricos sin habilitar en placa.
- Lectura local de dos tipos de eventos de Stadiacast, validación de WireHeader2 y revisión de identidad NOR por página.
- Verificación de los seis pares BIN/ELF, comparación local de respaldos y pruebas negativas. [Evidencia](VALIDACION_040.md).

# 0.2.0-alpha

Inversión de ejes, migración de ajustes, adaptador NOR, transporte HCI/ACL, ruta PCM y monitor de Studio.

# 0.1.0-alpha.audit1 · experimental

Correcciones de arranque, USB y diagnóstico. Retirada de audio artificial y bloqueo de mutaciones físicas. Diario y verificación de copias simulados. Sin promoción a 0.2.0. Ver FIXES.md.

# CHANGELOG — Stadia Universal Firmware (SUF)

El formato de este historial sigue [Keep a Changelog](https://keepachangelog.com/es-ES/1.1.0/) y versionado semántico.

---

## [Unreleased]

### Planificado (Fase 9 — bloqueado por `B-001`)
- Certificación física en hardware real (`PASS_HARDWARE`) sobre mando Stadia experimental en macOS Apple Silicon, Windows y Linux.
- Conexión de clocks/TCD `SAI1`/eDMA y TRNG físico en `hal_rt1061.c`, persistencia NOR física de slots/claves y firmware Wi-Fi SDIO nativo.
- Lanzamiento reproducible `v1.0` tras validación completa.

---

## [0.3.0-alpha] - 2026-12-19

> **Pre-release `alpha` (`installation_allowed=false`, `hardware_certified=false` — pendiente de certificación física [`B-001`](BLOQUEOS.md) y `.hcd` [`B-002`](BLOQUEOS.md)).**

### Añadido y Cambiado (Waves 1–6)
- **Bluetooth Classic y BLE HOGP (`009be76`, `586efe0`):**
  - Despachador HCI (`hci_dispatch.c`), servicios SDP y HIDP Classic (`sdp_classic.c`, `hid_classic.c`) para `Switch Pro` (`057E:2009` + HD Rumble) y `Universal HID`.
  - Cifrado SMP (`ble_crypto.c`: AES-128 FIPS-197, `c1`, `s1`, comparación en tiempo constante) y servicio BLE HOGP (`ble_hogp.c`: ATT/GATT, SMP Legacy Pairing, `Xbox Series 045E:0B13` con descriptor MSD compatible con Samsung Tizen y fallback Universal BLE).
  - Máquina de estados unificada `bt_runtime.c` con gestión de 4 slots de host, degradación segura `NO_HCD`, suspensión y recuperación ante fallos.
- **Audio `SAI1`/eDMA y variante TinyUSB UAC2 (`009be76`, `586efe0`):**
  - Controlador ping-pong `sai_edma.c` (48 muestras/bloque, tokens de descarte obsoleto) y `audio_runtime.c` con estados de jack de 4 polos y consentimiento explícito de captura.
  - Puente TinyUSB UAC2 (`usb_audio.c`, descriptor de `241` B, `SUF_BUILD_INTEGRATION=1`) y endurecimiento de perfiles USB `Switch Pro` y `DS4`.
- **Runtime cooperativo y 6 variantes de compilación ARM (`f14e1e8`):**
  - `suf_runtime` (`core/runtime.c`) integrado en `main.c` y `hal_rt1061.c` con ticks `1/10/250 ms`, arranque BT HCD no bloqueante con USB activo, aislamiento de fallos (`SUF_FAULT_*`) y 6 artefactos ARM (`default`, `integration`, `minimal_usb` en XIP y DTCM RAM).
- **Herramientas, Studio, StadiaCast y auditoría ARM (`29031c1`, Wave 6):**
  - Protocolo Vendor `0xF8` redactado (diagnóstico BT/Audio sin filtrar LTK ni MAC completas), paneles BT/Audio/Wi-Fi en SUF Studio (con re-renderizado instantáneo ES/EN de `state.btStatus` en `app.js`), paquete macOS `arm64` portátil (`PyInstaller==6.22.3`, `SUF-Studio-macOS-arm64.zip`, `15,392,044 B`), validador `stadiacast_proto.py` y auditoría de alcanzabilidad `arm_linkage_audit.py`.
  - **Wave 6 (endurecimiento DMA y SMP):** reubicación de `g_sai_dma_buffers` (`576 B`, alineado 32 B) en `.ocram_dma` (`0x20200060` en `suf-xip-integ.elf`, reduciendo `suf_sai_edma_t` a `48 B` ARM; `15/15` en `test_audio_integration` incl. `NULL` fail-closed) y derivación determinista de `EDIV`/`Rand` (`suf_ble_hogp_derive_ediv_rand` vía `suf_smp_e`) con verificación en reinicio simulado y respuesta negativa `0x201B` en desacuerdo.
  - Verificación integral en host (`203` C unitarios, `14` suites `audit-test` con Escenarios A–J + soak `10.000` ticks bajo ASan/UBSan, `clang --analyze` limpio, `77` pytest, `verify-layout` 6/6, `verify-manifest` 6/6).

---

## [0.1.0-alpha] - 2026-12-19

> **Pre-release `alpha` (NO ESTABLE — pendiente de certificación física en hardware [`B-001`](BLOQUEOS.md)).**

### Añadido (Fases 0–9 documental y automatizada)
- **Firmware Bare-Metal `MIMXRT1061` (`firmware/`, 100% MIT):**
  - Arranque dual XIP Slot A (`0x60040000`, `suf-xip.bin` `28.816 B`) y DTCM RAM (`0x20000000`, `suf-ram.bin` `27.792 B`) con DMA USB1 aislado en `.ocram_dma` (`3.584 B @ 0x20200000`).
  - Integración limpia de `TinyUSB 0.17.0` (`MIT`, sin modificar, `OPT_MCU_MIMXRT1XXX` / `dcd_ci_hs`) con mitigación `ERR050101` (`EP 0x87` para micrófono ISO IN en descriptor UAC2 de `234 B`).
  - 5 perfiles USB (`XInput 045E:02F0` con MS OS 1.0/2.0, `Universal HID 1209:945F`, `Stadia 18D1:9400`, `Switch Pro 057E:2009`, `DS4 054C:09CC`), canal `SUF Vendor HID` (`0xF0–0xF7`) y polling configurable `250 / 500 / 1000 Hz`.
  - Pipeline de entrada (`17` botones, ADC1 sticks, gatillos Hall con `GPIO2_10 = 0`, zonas muertas `NONE/CIRCULAR/RADIAL/SQUARE_IKUN`, curvas, modo Precisión y modo Tándem), háptica `FlexPWM4` a 30 kHz (sin acceso a `DISMAP1`), LED `LP5562` (W/O/R), audio `TS3A227E` + `WM8904` + `SAI1`, protocolo BT `BCM43458F`, energía `BQ2742X`/`STOP`/`PMIC_KILL`, combos de arranque (`recovery.c`) y handoff `SRC_GPR7 = 2` a Slot B (`wifi_manager.c`).
- **Suite de Herramientas y Escritorio (`tools/`, MIT):**
  - `suf-cli` (`tools/flasher/cli.py`) con guardas de seguridad (`91`–`94`, `HAB 0x0505`, chequeo slot inactivo, `flashReadFast32()` cancelable, `unlock` aislado con `nxp-sdp-overrun` `GPL-3.0-only` externo, `recover-slot-b`, `extract-hcd`, `patch-stock`, `rate-probe`, `selfcheck`).
  - `SUF Studio` (`tools/suf-studio/`): servidor FastAPI loopback (`127.0.0.1:8765`), launcher `launch_macos.sh` e interfaz web de 4 pestañas con modo `--mock`.
  - `suf_wifi_guard.py` (`tools/wifi-companion/`): endurecimiento de seguridad para coexistencia Gotham Slot B / `stadiacast`.
- **Empaquetado, CI y Documentación:**
  - Artefactos `releases/v0.1.0-alpha/` (`suf-xip.bin`, `suf-ram.bin`, `manifest.json`, `SHA256SUMS.txt`, `RELEASE_NOTES.md`) sin blobs propietarios.
  - Pipeline CI `.github/workflows/ci.yml` con `179` tests C en host, `40` tests Python/integración, compilación ARM `0` warnings, `node --check` y `hygiene_check.py`.
  - Documentación completa: [README.md](README.md), [docs/MANUAL_ES.md](docs/MANUAL_ES.md), [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) y documentos rectores actualizados.
