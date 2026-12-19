# BLOQUEOS — Registro Honesto de Bloqueos e Impedimentos

Registro transparente de bloqueos activos y mitigados. Ningún avance en código o simulación sustituye a la resolución física de un bloqueo activo.

---

## Bloqueos Activos

### `B-001` — Sin mando físico Google Stadia conectado por USB al MacBook Pro M1 Pro
- **Estado:** **ACTIVO (Crítico)**
- **Impacto:**
  - Bloquea toda certificación **`PASS_HARDWARE`** en [COMPATIBILITY_MATRIX.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/COMPATIBILITY_MATRIX.md), [FEATURE_MATRIX.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/FEATURE_MATRIX.md) y [TEST_REPORT.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/TEST_REPORT.md).
  - Impide validar en hardware real la pila de transporte `nxp-sdp-overrun` sobre **macOS Apple Silicon (`aarch64-apple-darwin`)**: concretamente si `IOHIDDeviceSetReport` vía `hidapi` acepta el paquete de 2.047 bytes (`Report ID 0xFF`) frente a `IOUSBHIDDriver`, o si el desbloqueo inicial requiere elevación puntual `sudo` + `libusb` para el control transfer `0x21/0x09`.
  - Impide ejecutar el volcado real de 16 MiB NOR (`0x60000000`–`0x61000000`), la quema controlada de `FIELD_RETURN` en la unidad experimental y las capturas en vivo de USB/UAC (`EP 0x87`), Bluetooth (`BCM43458F`), háptica (`FlexPWM4`), consumo en `STOP` y Wi-Fi.
- **Trabajo que SÍ puede avanzar sin desbloquear `B-001`:**
  - Fases 1–8: diseño de arquitectura, firmware C/ASM compilable en CI (`arm-none-eabi-gcc`), descriptores TinyUSB, lógica matemática de entrada/háptica, companion Wi-Fi, suite de escritorio Rust/Tauri 2 y pruebas unitarias/mock.
- **Criterio de cierre:** Conectar físicamente el mando experimental al MacBook Pro M1 Pro por USB-C, registrar el número de serie en `18D1:9400`, completar el respaldo de 16 MiB y guardar evidencia real en `evidence/`.

---

## Bloqueos Mitigados / Resueltos por Arquitectura

### `B-002` — Prohibición de redistribuir blobs propietarios (`BCM43458F` `.hcd`, WLAN y binarios Google)
- **Estado:** **MITIGADO (Resuelto por diseño)**
- **Causa raíz:** El firmware de radio Bluetooth `BCM43458F` (`53.450 B`, 228 comandos HCI ubicados en `0x6012f5d0..0x6013c69a` dentro de `bruce 337784`), el firmware WLAN SDIO y los binarios stock `bruce`/`gotham`/`restricted_ivt_flashloader.bin` tienen copyright propietario (Google LLC / Broadcom) y no pueden incluirse en un repositorio abierto.
- **Solución adoptada:**
  - Excluir estrictamente `*.hcd`, `bcm43458f_hcd.h`, `*.bin`, `third_party/stock_blobs/` en `.gitignore`.
  - Implementar un extractor local (`tools/extract_hcd.py`) y descargador/verificador SHA-256 local en tiempo de compilación/instalación por parte del usuario final.

### `B-003` — Incompatibilidad de licencia de `tchebb/nxp-sdp-overrun` (`GPL-3.0-only`) con núcleo MIT / Apache-2.0
- **Estado:** **MITIGADO (Resuelto por aislamiento)**
- **Causa raíz:** El exploit de desbordamiento USB SDP en BootROM (`tchebb/nxp-sdp-overrun`) y sus payloads binarios derivados están licenciados exclusivamente bajo **`GPL-3.0-only`**. Incorporarlos estáticamente o en proceso dentro de SUF obligaría a relicenciar todo el binario combinado como `GPL-3.0-only`.
- **Solución adoptada:**
  - Mantener el núcleo de firmware SUF y `suf-core` / `suf-studio` bajo licencia permisiva (`MIT` / `Apache-2.0`).
  - Aislar `nxp-sdp-overrun` como una **herramienta/subproceso externo opcional** (excluida de vendoring directo en `third_party/nxp-sdp-overrun/` salvo ejecución separada documentada), invocada únicamente cuando el controlador se encuentre en estado `SP/SE Blank` cerrado.

### `B-004` — Código de terceros sin licencia, no comercial o con copyleft incompatible (`stadiacast-esp32`, `wxl0055 v2.3`, `libxsm3`)
- **Estado:** **MITIGADO (Política de origen limpio)**
- **Causa raíz:** Varios repositorios de referencia carecen de `LICENSE` (`erikb-lab/stadiacast-esp32`, `4c304af/stadia-controller-reverse-engineering`, `TommyLiu06`, `luannanxian`, `ccdyx-001/stadia-hub`), `wxl0055 v2.3-final.bin` impone licencia no comercial y `joypad-os/tud_xinput.c` incluye `libxsm3` (`LGPL-2.1`).
- **Solución adoptada:**
  - Política estricta de **cero copia** desde fuentes sin licencia o no comerciales (se estudian únicamente datos técnicos públicos y erratas/issues documentadas).
  - Reutilizar solo bases permisivas auditadas (`stadia-controller-re` MIT, `hathach/tinyusb` MIT, `GP2040-CE` MIT, `joypad-os` Apache-2.0 eliminando la ruta `libxsm3`, `jkfran/stadiacast` MIT, `Lodolala/Stadia-Flasher` MIT, `Eiza-1/stadia-pad-companion` MIT).
