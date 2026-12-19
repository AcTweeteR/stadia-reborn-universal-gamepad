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
- Captura de micrófono en vivo vía anillo DMA RX `SAI1` (`tud_audio_tx_done_pre_load_cb`) y persistencia NOR dedicada para `SUF_VENDOR_PERSIST`.
- Lanzamiento reproducible `v1.0` tras validación completa.

---

## [0.1.0-alpha] - 2026-12-19

> **Pre-release `alpha` (NO ESTABLE — pendiente de certificación física en hardware [`B-001`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/BLOQUEOS.md)).**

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
  - Documentación completa: [README.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/README.md), [docs/MANUAL_ES.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/docs/MANUAL_ES.md), [docs/ARCHITECTURE.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/docs/ARCHITECTURE.md) y documentos rectores actualizados.
