# TEST_REPORT — Informe Estructurado de Pruebas y Certificación

> [!NOTE]
> Este informe sigue estrictamente la taxonomía de [GOAL.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/GOAL.md): `PASS_HARDWARE`, `PASS_AUTOMATED`, `UPSTREAM_VERIFIED`, `UPSTREAM_REPORTED`, `EXPERIMENTAL`, `BLOCKED`, `UNSUPPORTED`, `NOT_TESTED`. Ninguna casilla puede pasar a `PASS_HARDWARE` sin evidencia real guardada en `evidence/`.

---

## 1. Resumen Ejecutivo

| Indicador | Estado | Última actualización |
|---|---|---|
| Fase actual | Fases 0–8 completadas (`PASS_AUTOMATED`), `v0.1.0-alpha` empaquetada; Fase 9 en espera de hardware | 2026-12-19 |
| Pruebas automatizadas (`PASS_AUTOMATED`) | **179 tests C + 40 tests Python/integración + ARM XIP/RAM (0 warnings) + JS check + Hygiene** | 2026-12-19 |
| Certificación en hardware real (`PASS_HARDWARE`) | **`BLOCKED` (`B-001`)** — sin mando físico conectado por USB | 2026-12-19 |
| Higiene de repositorio (0 blobs propietarios / 0 dumps) | `PASS_AUTOMATED` (`tools/firmware-builder/hygiene_check.py`) | 2026-12-19 |

---

## 2. Resultados Verificados de Fases 0–8 (`PASS_AUTOMATED`)

### 2.1 Compilación Cruzada ARM Cortex-M7 y Artefactos `v0.1.0-alpha`
- **Toolchain:** `arm-none-eabi-gcc 16.2.0` + `TinyUSB 0.17.0` (`MIT`, sin modificar, `OPT_MCU_MIMXRT1XXX` / `dcd_ci_hs`) → **`0` errores, `0` warnings**.
- **Comando:** `make -C firmware xip ram`

| Artefacto | Tamaño | Secciones ELF (`size`) | Cabeceras y Direcciones Verificadas | SHA-256 |
|---|---|---|---|---|
| `releases/v0.1.0-alpha/suf-xip.bin` | `28.816` B | `text=27520, data=48, bss=5632`, `.ocram_dma=3584 @ 0x20200000` | App Slot A `0x60040000`, IVT `0xD1002041 @ +0x0`, `BuildInfo` `0x747315A2..0x4786CD88 @ +0x400`, `target_hint = "SUF-0.1.0-rt1061-xip"` | `b374982debf75b95d678ca7d3ccbcb2351df95afb002a2e98a75be6606ae330c` |
| `releases/v0.1.0-alpha/suf-ram.bin` | `27.792` B | `text=27264, data=48, bss=5632` | DTCM `0x20000000`, IVT sin firmar `0xD1002041 @ +0x400`, entry `0x20003A45` | `0dda7b2e96284a8788abfb50eddda784a92dc8abf5ee942a6de4537e5b9313c9` |
| `releases/v0.1.0-alpha/manifest.json` | `832` B | — | `hardware_certified: false`, `release_channel: "alpha"`, `proprietary_blobs_included: false` | `79a072018c5f475aa1bd4c8b7022dc990e0df41decbd26f5b1a060c1d886c414` |

### 2.2 Baterías de Pruebas Automatizadas Ejecutadas

| Suite / Verificación | Comando Ejecutado | Resultado | Cobertura / Alcance |
|---|---|---|---|
| **Fase 0–1 (Auditoría e Higiene)** | `tools/firmware-builder/hygiene_check.py` | `PASS_AUTOMATED` | **0 blobs propietarios** ni dumps en árbol fuente; `.gitignore` y licencias MIT/externa GPL-3.0 verificados. |
| **Tests unitarios C en host** | `make -C firmware host-test` (`clang -std=c11 -Wall -Wextra`) | `PASS_AUTOMATED` (**179 passed, 0 failed**) | `test_settings`, `test_input_pipeline` (incl. `tandem`), `test_haptics`, `test_profiles`, `test_vendor_protocol` (`0xF0–0xF7`), `test_audio` (`TS3A227E`/`WM8904`), `test_bluetooth` (HCD/SDP/BLE/slots), `test_power_recovery_wifi` (`SRC_GPR7=2`/combos). |
| **Python Flasher, Builder, Diagnostics, SUF Studio & Integración** | `tools/.venv/bin/pytest -q tests/tools tests/integration` | `PASS_AUTOMATED` (**40 passed, 0 failed**, `0.68 s`) | `tests/tools/test_flasher.py`, `tests/tools/test_builder_and_diag.py`, `tests/tools/test_studio_and_config.py`, `tests/integration/test_end_to_end.py` (incl. bloqueo `91`–`94`, `HAB 0x0505`, borrado parcial backup, `extract_hcd`, `patch-stock`, `RateProbe`, `SelfCheck`, `WifiSecurityGuard`, API FastAPI `SUF Studio`). |
| **Sintaxis JS SUF Studio** | `node --check tools/suf-studio/web/app.js` | `PASS_AUTOMATED` (**OK**) | Verificación sintáctica de la UI web de 4 pestañas. |

---

## 3. Atajos Documentados Pendientes de Hardware (`shortcut:`)

- `firmware/usb/usb_device.c` (`tud_audio_tx_done_pre_load_cb`): transmite tramas de silencio de `96` bytes hasta validar el anillo DMA RX de `SAI1` sobre hardware físico (`EXPERIMENTAL`).
- `firmware/core/main.c` (`SUF_VENDOR_PERSIST`): mantiene los ajustes en RAM hasta asignar y verificar en hardware un sector NOR dedicado fuera de `BEE Region 1` / `Bootloader KVS` (`EXPERIMENTAL`).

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
