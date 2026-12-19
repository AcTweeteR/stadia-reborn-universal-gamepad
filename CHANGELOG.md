# CHANGELOG — Stadia Universal Firmware (SUF)

El formato de este historial sigue [Keep a Changelog](https://keepachangelog.com/es-ES/1.1.0/) y versionado semántico.

---

## [Unreleased]

### Planificado
- Fase 2: HAL base `MIMXRT1061`, arranque dual RAM/XIP, FlexRAM (`384 KiB DTCM + 128 KiB ITCM`) y consola CDC-ACM.
- Fase 3–6: Pila USB TinyUSB (`ERR050101` `EP 0x87`), Audio 3,5 mm `WM8904`, Bluetooth `BCM43458F`, entrada avanzada, Modo Tándem y Wi-Fi Companion endurecido.
- Fase 7–9: Suite nativa macOS Apple Silicon (`suf-core` + Tauri 2), CI completo y certificación en hardware real (`PASS_HARDWARE`).

---

## [0.1.0-alpha] - 2026-12-19

### Añadido (Fase 0 y Fase 1)
- Estructura base del proyecto (`firmware/`, `tools/`, `tests/`, `evidence/`, `docs/`, `third_party/`, `releases/`) y `.gitignore` estricto anti-blobs y anti-backups.
- Auditoría técnica y de licencias completada sobre repositorios RE/bare-metal (`stadia-controller-re`, `StadiaController`, `nxp-sdp-overrun`), firmwares (`stadia-xbox-v4-mod`, `wxl0055`, `Lodolala`, `rinkehorb`, `StadiaRemote`), flashers/configuradores (`Stadia-Flasher`, `Stadia-CFW-Studio`, `StadiaToolBox`, `stadia-pad-companion`) y ecosistema Wi-Fi/USB (`stadiacast`, `tinyusb`, `GP2040-CE`, `joypad-os`).
- Documentación de gobernanza y seguridad inicial:
  - [GOAL.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/GOAL.md): misión, taxonomía estricta de verificación, autorización `FIELD_RETURN` para unidad experimental y tracker DoD de 18 puntos.
  - [ROADMAP.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/ROADMAP.md): hoja de ruta en 10 fases (0–9).
  - [COMPATIBILITY_MATRIX.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/COMPATIBILITY_MATRIX.md) y [FEATURE_MATRIX.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/FEATURE_MATRIX.md).
  - [HARDWARE_SAFETY.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/HARDWARE_SAFETY.md): especificación de bloqueo `91`–`94`, tabla NOR de 16 MiB, BEE Region 1, errata `ERR050101`, aviso `DISMAP1` y privacidad.
  - [RECOVERY.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/RECOVERY.md): protocolo de volcado (`flashReadFast32()`), rollback `SRC_GPR7 = 2` y recuperación vía NXP BootROM SDP (`1FC9:0135`).
  - [TEST_REPORT.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/TEST_REPORT.md) y [BLOQUEOS.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/BLOQUEOS.md).
