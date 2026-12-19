# Stadia Universal Firmware (SUF)

> [!WARNING]
> **Versión actual: `v0.1.0-alpha` (NO ESTABLE — pendiente de certificación física en hardware).**  
> Todos los módulos de firmware y herramientas cuentan con verificación automatizada (`PASS_AUTOMATED`), pero las pruebas en mando físico Google Stadia están bloqueadas actualmente por [`B-001`](BLOQUEOS.md) (sin unidad física conectada al entorno).

**Stadia Universal Firmware (SUF)** es una plataforma abierta, modular y auditable para el mando **Google Stadia Controller (H2B, NXP i.MX RT1061)** y su suite unificada de escritorio (**SUF CLI** + **SUF Studio**), con soporte nativo para **macOS Apple Silicon (`arm64`)**, **Linux** y **Windows x64**.

---

## Resumen de Arquitectura

- **Firmware Bare-Metal C11 (`firmware/`):**
  - Arranque dual **DTCM RAM** (`0x20000000`, `suf-ram.bin`) para pruebas sin modificar eFuses mediante bypass temporal `ROMC`, y **XIP Flash NOR** en Application Slot A (`0x60040000`, `suf-xip.bin`) para ejecución persistente tras `FIELD_RETURN`.
  - Pila USB **TinyUSB `0.17.0`** (`OPT_MCU_MIMXRT1XXX` / `dcd_ci_hs`) con buffers DMA aislados en OCRAM no cacheado (`.ocram_dma` @ `0x20200000`) y mitigación de la errata **`ERR050101`** (`EP 0x87` para micrófono ISO IN).
  - **5 perfiles USB seleccionables:** XInput (`045E:02F0` con MS OS 1.0/2.0), Universal HID (`1209:945F`), Stadia OEM (`18D1:9400`), Nintendo Switch Pro (`057E:2009`) y DualShock 4 (`054C:09CC`), más canal HID de configuración **SUF Vendor (`0xF0–0xF7`)** y tasas de sondeo de **250 / 500 / 1000 Hz**.
  - **Subsistemas HAL y procesamiento:** lectura de 17 botones, sticks ADC1 + gatillos Hall (`GPIO2_10 = 0`), zonas muertas (`NONE`, `CIRCULAR`, `RADIAL`, `SQUARE_IKUN`), curvas de respuesta, modo Francotirador, modo Tándem, háptica dual `FlexPWM4` a 30 kHz (sin tocar `DISMAP1`), anillo LED `LP5562` (Blanco/Naranja/Rojo), gestión de batería/suspensión `STOP` (`BQ2742X` + `PMIC_KILL`), detector de jack `TS3A227E` + códec `WM8904` + `SAI1`, protocolo Bluetooth `BCM43458F` y handoff a Slot B (`SRC_GPR7 = 2`).
- **Suite de Herramientas y Escritorio (`tools/`):**
  - **`suf-cli` (`tools/flasher/cli.py`):** detección USB, diagnóstico, inspección IVT/`BuildInfo`, respaldo NOR cancelable (`flashReadFast32()`), desbloqueo aislado (`ROMC` / `FIELD_RETURN`), flasheo con guardas de seguridad (`91`–`94`, chequeo de slot inactivo), recuperación a Slot B, `extract-hcd`, `patch-stock` y `rate-probe`.
  - **`SUF Studio` (`tools/suf-studio/`):** interfaz web/escritorio local en `127.0.0.1` (FastAPI + UI bilingüe ES/EN) con 4 pestañas (*Asistente Flash*, *Configurador*, *Audio, Háptica y LED*, *Diagnóstico*) y modo simulador `--mock`.
  - **Guarda Wi-Fi (`tools/wifi-companion/suf_wifi_guard.py`):** endurecimiento de seguridad para coexistencia con Gotham `316382` en Slot B y `stadiacast`.

---

## Inicio Rápido en macOS Apple Silicon (`arm64`)

### 1. Requisitos previos
```bash
brew install arm-none-eabi-gcc hidapi libusb python@3.13 node
```

### 2. Compilar el firmware y ejecutar los tests unitarios en host
```bash
make -C firmware host-test xip ram size
```
Artefactos generados en `firmware/build/`:
- `suf-xip.bin` (Slot A XIP `0x60040000`)
- `suf-ram.bin` (DTCM RAM `0x20000000`)

### 3. Preparar entorno Python e inspeccionar herramientas (`suf-cli`)
```bash
python3 -m venv tools/.venv
tools/.venv/bin/pip install fastapi uvicorn pyusb hidapi pytest httpx websockets
```
Comandos principales de `suf-cli`:
```bash
# Comprobar dispositivos conectados (o usar --mock sin hardware físico)
tools/.venv/bin/python tools/flasher/cli.py detect
tools/.venv/bin/python tools/flasher/cli.py detect --mock

# Inspeccionar cabeceras IVT, BuildInfo y SHA-256 de la imagen compilada
tools/.venv/bin/python tools/flasher/cli.py inspect releases/v0.1.0-alpha/suf-xip.bin --json

# Verificar manifiesto e higiene de licencias/blobs
tools/.venv/bin/python tools/flasher/cli.py verify-manifest releases/v0.1.0-alpha/manifest.json
tools/.venv/bin/python tools/firmware-builder/hygiene_check.py
```

### 4. Lanzar SUF Studio
```bash
./tools/suf-studio/launch_macos.sh
# O en modo demo offline sin mando físico:
./tools/suf-studio/launch_macos.sh --mock
```
La interfaz se abre automáticamente en `http://127.0.0.1:8765` (solo loopback local).

### 5. Ejecutar suite completa de pruebas automatizadas
```bash
tools/.venv/bin/pytest -q tests/tools tests/integration
node --check tools/suf-studio/web/app.js
```

---

## Modelo de Licencias e Higiene de Blobs

- **Núcleo SUF (`firmware/`, `tools/`, `tests/`, `releases/v0.1.0-alpha/`):** licencia permisiva **MIT** ([LICENSE](LICENSE)). Incorpora `TinyUSB 0.17.0` (`MIT`) sin modificaciones.
- **Helper externo `GPL-3.0-only` aislado:** `tchebb/nxp-sdp-overrun` se mantiene **strictly isolated** fuera del binario MIT y nunca se enlaza ni importa en proceso. `suf-cli` / `SUF Studio` únicamente lo invocan como subproceso externo opcional cuando el usuario lo aporta y la unidad tiene HAB `CLOSED` (`0x12343412`).
- **Cero blobs propietarios:** el repositorio y los binarios `v0.1.0-alpha` contienen **0 blobs de Google o Broadcom**. El patchram Bluetooth `BCM43458F` (`.hcd`, `53.450 B`) y las imágenes OTA stock para Slot B se extraen/parchean localmente desde archivos del propio usuario mediante `extract-hcd` y `patch-stock`. Consulta [NOTICE.md](NOTICE.md).

---

## Índice de Documentación

### Manuales y Arquitectura
- [docs/MANUAL_ES.md](docs/MANUAL_ES.md) — Manual completo de usuario y desarrollador en español (revisión, SDP, respaldo, desbloqueo `ROMC` vs `FIELD_RETURN`, flasheo, BT/Wi-Fi, `SUF Studio`, combos y recuperación).
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — Arquitectura técnica detallada (módulos, mapa NOR 16 MiB, FlexRAM/OCRAM, endpoints USB `ERR050101`, protocolo Vendor `0xF0–0xF7`, cadena de audio y seguridad Wi-Fi).
- [releases/v0.1.0-alpha/RELEASE_NOTES.md](releases/v0.1.0-alpha/RELEASE_NOTES.md) — Notas oficiales de la pre-release `v0.1.0-alpha`, checksums SHA-256 y limitaciones conocidas.

### Gobernanza, Seguridad y Estado
- [GOAL.md](GOAL.md) — Misión, taxonomía de verificación, autorización `FIELD_RETURN` y Definition of Done (18 criterios).
- [ROADMAP.md](ROADMAP.md) — Hoja de ruta detallada en 10 fases (0–9).
- [HARDWARE_SAFETY.md](HARDWARE_SAFETY.md) — Reglas críticas de hardware (bloqueo `91`–`94`, `FIELD_RETURN`, BEE Region 1, `ERR050101`, `DISMAP1` y privacidad).
- [RECOVERY.md](RECOVERY.md) — Procedimientos de backup seguro (`flashReadFast32()`), rollback `SRC_GPR7 = 2` y recuperación vía BootROM SDP.
- [COMPATIBILITY_MATRIX.md](COMPATIBILITY_MATRIX.md) — Matriz de compatibilidad por plataforma y aplicación.
- [FEATURE_MATRIX.md](FEATURE_MATRIX.md) — Matriz técnica de capacidades verificadas.
- [TEST_REPORT.md](TEST_REPORT.md) — Informe de pruebas automatizadas y estado de certificación física.
- [BLOQUEOS.md](BLOQUEOS.md) — Registro transparente de bloqueos activos (`B-001`) y mitigados.
- [CHANGELOG.md](CHANGELOG.md) — Historial de cambios.
- [NOTICE.md](NOTICE.md) — Atribuciones SPDX y política de no redistribución.
