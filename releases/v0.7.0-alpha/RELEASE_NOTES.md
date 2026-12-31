# Stadia Universal Firmware (SUF) — `v0.7.0-alpha`

## 🇬🇧 English

### Highlights (`PASS_HARDWARE` on real `PVT` unit `9B13**********` / macOS Apple Silicon)

- **Autonomous Persistent Cold-Boot from Internal NOR Flash Slot A (`0x60040000`):**
  - Verified on real silicon through Google Bootloader A (`0x6080200C(0x60040000) == 0` with `FIELD_RETURN` permanent `HAB = OPEN`).
  - Matches Google Bootloader A's exact XIP contract: Cortex-M7 vector table at `0x60040000` with `+0x3FC = 0xFFFFFFFF` end sentinel, `vector[7] -> IVT @ 0x60040600`, `BuildInfo @ 0x60040400`, minimal 4-byte open-source empty HAB 4.2 CSF header (`D4 00 04 42`) at `IVT+0x30`, Cortex-M7 MPU + I/D-Cache cleanup on XIP startup, and `SRC_GPR7` (`kSwitchToAppA` / `kBootAttemptPassed`) handoff.
- **Real Bluetooth Classic (`BCM43458F` on `LPUART3`) + `TRNG` from Persistent NOR Flash:**
  - User-extracted local `bcm43458f.hcd` (`53,450 B`, 228 HCI commands) boots cleanly to **`bt_state = 4 (READY)` with `0` faults** directly from internal Flash.
  - Real `1000 Hz` USB (`992.31 Hz` measured), live profile switching, real `BQ2742X` battery telemetry (`3975 mV`, `32%`), centered 12-bit ADC sticks & Hall-effect triggers, and software SDP reboot (`0xF7 -> 0x03`).
- **Slot-A-Only NOR Flasher (`0xFA`/`0xFB`) + Full SHA-256 Readback (`0xF9`):**
  - Firmware C code strictly locks erase/program operations to Slot A (`0x040000..0x7FFFFF`); `FCB`, `Factory KVS`, `Bootloader A`, and `Slot B` (`0x840000`, stock fallback) remain 100% untouched.
- **SUF Studio All-in-One (`SUF-Studio-macOS-arm64.zip` + `SUF-Studio-Windows-x64.zip`):**
  - Adds **Step 5 · Persistent Flash to Slot A (`POST /api/wizard/flash-slot-a`)** with explicit `FLASH_SLOT_A` confirmation and full SHA-256 verification.
- **Zero Proprietary Blobs:** Only MIT-licensed open-source SUF artifacts and TinyUSB are distributed.

---

## 🇪🇸 Español

### Novedades (`PASS_HARDWARE` en unidad real `PVT` `9B13**********` / macOS Apple Silicon)

- **Arranque Autónomo Persistente desde Flash NOR interna Slot A (`0x60040000`):**
  - Verificado en silicio real a través de Google Bootloader A (`0x6080200C(0x60040000) == 0` con `FIELD_RETURN` permanente `HAB = OPEN`).
  - Cumple el contrato XIP exacto de Bootloader A: tabla de vectores en `0x60040000` con centinela `0xFFFFFFFF` en `+0x3FC`, `vector[7] -> IVT @ 0x60040600`, `BuildInfo @ 0x60040400`, cabecera CSF vacía HAB 4.2 de 4 bytes open-source (`D4 00 04 42`) en `IVT+0x30`, limpieza de MPU y cachés I/D Cortex-M7 al arranque XIP y señalización `SRC_GPR7` (`kSwitchToAppA` / `kBootAttemptPassed`).
- **Bluetooth Classic real (`BCM43458F` en `LPUART3`) + `TRNG` desde Flash NOR persistente:**
  - El `.hcd` extraído localmente por el usuario (`53,450 B`, 228 comandos HCI) arranca hasta **`bt_state = 4 (READY)` con `0` fallos** directamente desde la Flash interna.
  - USB real a `1000 Hz` (`992.31 Hz` medidos), cambio de perfil en vivo, telemetría real de batería `BQ2742X` (`3975 mV`, `32 %`), sticks ADC 12-bit centrados y gatillos Hall, más reinicio software a SDP (`0xF7 -> 0x03`).
- **Flasheador NOR exclusivo de Slot A (`0xFA`/`0xFB`) + Verificación SHA-256 (`0xF9`):**
  - El código C bloquea estrictamente borrado y escritura a Slot A (`0x040000..0x7FFFFF`); `FCB`, `Factory KVS`, `Bootloader A` y `Slot B` (`0x840000`, respaldo original) quedan 100 % intactos.
- **SUF Studio Todo-en-Uno (`SUF-Studio-macOS-arm64.zip` + `SUF-Studio-Windows-x64.zip`):**
  - Incorpora el **Paso 5 · Instalación Persistente en Slot A (`POST /api/wizard/flash-slot-a`)** con confirmación explícita `FLASH_SLOT_A` y verificación SHA-256 completa.
- **Cero binarios propietarios:** Solo se distribuyen artefactos open-source MIT de SUF y TinyUSB.
