# Release Notes — `SUF v0.3.0-alpha`

> [!CAUTION]
> **PRE-RELEASE `0.3.0-alpha` — NO ESTABLE (`installation_allowed=false`, `hardware_certified=false`).**  
> Todos los artefactos han superado compilación cruzada ARM (`arm-none-eabi-gcc 16.2.0`), auditoría de enlazado y baterías automatizadas/simuladas en host (`PASS_AUTOMATED` / `PASS_SIMULATED`), pero **NO han sido ejecutados ni certificados en un mando Google Stadia físico** debido al bloqueo [`B-001`](../../BLOQUEOS.md).

- **Fecha:** 2026-12-19
- **Canal:** `alpha` (`installation_allowed: false`, `hardware_certified: false`)
- **Licencia:** `MIT` (`proprietary_blobs_included: false`)
- **SoC objetivo:** NXP `MIMXRT1061` (`USB_ANALOG_DIGPROG = 0x006C0000`, prefijos de serie bloqueados `91`–`94`, JEDEC `0x17C8` / `0x17EF`)

---

## 1. Artefactos y Sumas de Verificación (`SHA-256`)

| Archivo | Variante | Destino | Tamaño (B) | SHA-256 |
|---|---|---|---:|---|
| `suf-xip.bin` | `default` | `app_a` (`0x60040000`) | 54804 | `65435e0752228d24f2c9745db2d2cbf8d6a38c914e7d60a237c20c57e9b2dfb8` |
| `suf-ram.bin` | `default` | `dtcm_ram` (`0x20000000`) | 53148 | `df9d157e4a33cd7a50e863b46ae3b11fb998359911dc5a307ab0775e7b186525` |
| `suf-xip-integ.bin` | `integration` | `app_a` (`0x60040000`) | 62140 | `b02ca4f594f970c18225f086414044b4841e4a18ea567494826a1c1e609d5e60` |
| `suf-ram-integ.bin` | `integration` | `dtcm_ram` (`0x20000000`) | 60484 | `729fbfa82de53583837cb1031aa37a666acd414f8a54d86d5a1fb89097e96848` |
| `suf-xip-minimal.bin` | `minimal_usb` | `app_a` (`0x60040000`) | 30336 | `47ead85fc6372a33ad7121fa1c153d87f7cc054d8f57c2086bd86d78dce4af01` |
| `suf-ram-minimal.bin` | `minimal_usb` | `dtcm_ram` (`0x20000000`) | 28680 | `283e9f4aae67ad98513203db4e70f2f8103a48a47fdd6a1a1b0deb71a8847969` |
| `manifest.json` | Metadatos (`schema_version=1`) | — | — | `d55e2526337a1bdd3f917e5d76944a08983704ed62bf2d749216df49ccad1472` |

Ver `SHA256SUMS.txt` y `manifest.json` en este mismo directorio.

---

## 2. Novedades principales de `v0.3.0-alpha`

- **Bluetooth Classic y BLE HOGP integrados (`bt_runtime`):** despachador HCI (`hci_dispatch`), servicios SDP + HIDP Classic (`Switch Pro 057E:2009` con HD Rumble y `Universal HID`), pila BLE HOGP (`ble_crypto` + `ble_hogp` con AES-128, `c1`/`s1`, SMP Legacy Pairing, derivación determinista `EDIV`/`Rand` vía `suf_smp_e` con rechazo `0x201B` ante reinicio simulado y `Xbox Series 045E:0B13` con descriptor MSD compatible con Tizen), 4 slots de vinculación y degradación segura `NO_HCD`.
- **Audio `SAI1`/eDMA y variante `integration` TinyUSB UAC2:** `sai_edma` (ping-pong de 48 muestras, `g_sai_dma_buffers` `576 B` alineado 32 B en `.ocram_dma` @ `0x20200060`, `suf_sai_edma_t = 48 B` ARM, descarte de tokens obsoletos y `NULL` fail-closed), `audio_runtime` (detección de 4 polos y consentimiento de captura) y puente UAC2 (`usb_audio`, `241` B) en `suf-*-integ.bin`.
- **Runtime cooperativo `suf_runtime`:** bucle no bloqueante (`1/10/250 ms`) que enlaza todos los subsistemas en los binarios ARM con aislamiento de fallos (`SUF_FAULT_*`).
- **SUF Studio, Vendor `0xF8` y StadiaCast:** comando `0xF8` con diagnósticos redactados (sin exponer LTK ni MAC completas), paneles BT/Audio/Wi-Fi en Studio (re-renderizado instantáneo ES/EN de `state.btStatus`), paquete portátil macOS `arm64` (`PyInstaller==6.22.3`, `SUF-Studio-macOS-arm64.zip`, `15,392,044 B`, SHA-256 `01064c9e9437ae0a06ea593814ec70804c0b9aafdd99ab4546acc412818872d9`, `codesign --verify --strict` OK), validador `stadiacast_proto.py` y auditoría de alcanzabilidad ARM (`arm_linkage_audit.py`).

---

## 3. Resumen de pruebas (`PASS_AUTOMATED` / `PASS_SIMULATED`)

| Verificación | Resultado observado |
|---|---|
| `make -C firmware host-test audit-test` (`clang -Werror -fsanitize=address,undefined`) | **203** unitarios C + **14 suites** `audit-test` (incl. **60** USB, **15/15** audio, Classic SDP/HIDP, **7** BLE HOGP, `test_bt_session`, Escenarios **A–J** + soak **10.000** ticks) **PASSED** |
| `clang --analyze` sobre módulos C del firmware | **0 diagnósticos** |
| `python3 tools/diagnostics/arm_linkage_audit.py --check` | **PASS** (6/6 ELFs: `default` 412/413, `integration` 485/493, `minimal_usb` 235/239) |
| `make -B -C firmware verify-layout` | **6/6 layout OK** (`.ocram_dma = 3584 bytes` en todos) |
| `pytest` (`tests/`) | **77 passed**, 1 aviso de obsolescencia de Starlette `TestClient` |
| `node --check` (`app.js`, `input-monitor.js`) | **OK** |
| `hygiene_check.py` y `suf-cli verify-manifest` | **PASSED** (`0` blobs propietarios, **6/6** binarios válidos en manifiesto) |

---

## 4. Limitaciones abiertas antes de uso físico

1. **Sin certificación física (`B-001`) ni `.hcd` (`B-002`).**
2. **TRNG BLE fail-closed:** `hal_rt1061.c` mantiene `.get_entropy = NULL` hasta habilitar el TRNG físico del `MIMXRT1061`.
3. **Ops físicas `SAI1`/eDMA pendientes:** `g_sai_dma_buffers` (`576 B`, alineado 32 B) ya está en `.ocram_dma` (`0x20200060`); faltan los clocks/TCD y ops D-cache en `hal_rt1061.c`.
4. **Pendientes adicionales:** backend NOR físico para slots/claves BLE (`EDIV`/`Rand` deterministas ya en Wave 6), LE Secure Connections P-256, driver SDIO/firmware Wi-Fi nativo y notarización Apple Developer ID en macOS.

---

## 5. Informes relacionados

- [SOFTWARE_COMPLETION_REPORT.md](../../SOFTWARE_COMPLETION_REPORT.md) — Comparativa completa `audit1` vs `0.2.0-alpha` vs `0.3.0-alpha`.
- [REMAINING_WORK.md](../../REMAINING_WORK.md) — Inventario priorizado de trabajo restante.
- [FEATURE_MATRIX.md](../../FEATURE_MATRIX.md) — Estado verificable por funcionalidad.
- [COMPATIBILITY_MATRIX.md](../../COMPATIBILITY_MATRIX.md) — Compatibilidad por plataforma y bloqueos.
- [TEST_REPORT.md](../../TEST_REPORT.md) — Resultados exactos de pruebas y comandos reproducibles.
- [CHANGELOG.md](../../CHANGELOG.md) — Historial de versiones (`0.1.0-alpha`, `0.2.0-alpha`, `0.3.0-alpha`).
