# Stadia Universal Firmware (SUF) — `v0.8.0-alpha`

## 🇬🇧 English

### Highlights (`PASS_HARDWARE` — Zero-Compiler Persistent USB + Bluetooth Install)

- **Zero-Compiler Bluetooth `.hcd` Injection (`HCD1` Slot @ `0x60080000`):**
  - Stock MIT open-source `suf-xip.bin` (`57,108 B`, hardware `TRNG` enabled) automatically reads the user's locally extracted `bcm43458f.hcd` from dedicated Flash slot `0x60080000` with IEEE CRC-32 verification (fail-closed to `NO_HCD` if absent or corrupt).
  - Verified on real physical `PVT` hardware (`9B13**********`): stock `suf-xip.bin` (`0.8.0`) + local `HCD1` injection passed `Bootloader A 0x6080200C == 0`, cold-booted autonomously in `1.5 s`, and reached **`bt_state = 4 (READY)` (`faults = 0`, `boot_err = 0`) + `1000 Hz` USB + `4093 mV / 63%` real battery telemetry**.
- **SUF Studio All-in-One (`SUF-Studio-macOS-arm64.zip` + `SUF-Studio-Windows-x64.zip`):**
  - Guided **Step 5 · Unlock & Flash Slot A**: auto-boots RAM flasher if needed, flashes `suf-xip.bin` (`0x040000`) + local `bcm43458f.hcd` (`0x080000`), SHA-256 verifies both regions, probes Bootloader A (`val_rc == 0`), and auto-reboots into persistent NOR Flash.
  - Optional `POST /api/wizard/unlock-permanent` (`REOPEN` confirmation) invokes an external user-installed `nxp-sdp-overrun` helper without bundling GPL-3.0 code.
- **Zero Proprietary Blobs:** 100% MIT open-source distribution (`hygiene_check.py` passing).

---

## 🇪🇸 Español

### Novedades (`PASS_HARDWARE` — Instalación Persistente USB + Bluetooth Sin Compilador)

- **Inyección local de Bluetooth `.hcd` sin compilador ARM (`HCD1` @ `0x60080000`):**
  - El binario open-source MIT `suf-xip.bin` (`57,108 B`, con `TRNG` hardware habilitado) lee automáticamente el `bcm43458f.hcd` extraído localmente por el usuario desde el hueco Flash dedicado `0x60080000` con verificación CRC-32 IEEE (cierre seguro a `NO_HCD` si falta o está corrupto).
  - Verificado en hardware físico real `PVT` (`9B13**********`): el `suf-xip.bin` estándar (`0.8.0`) + inyección local `HCD1` superó `Bootloader A 0x6080200C == 0`, arrancó de forma autónoma en `1.5 s` y alcanzó **`bt_state = 4 (READY)` (`faults = 0`, `boot_err = 0`) + USB `1000 Hz` + telemetría real de batería (`4093 mV / 63 %`)**.
- **SUF Studio Todo-en-Uno (`SUF-Studio-macOS-arm64.zip` + `SUF-Studio-Windows-x64.zip`):**
  - **Paso 5 guiado · Unlock & Flash Slot A**: arranca el flasheador RAM si hace falta, graba `suf-xip.bin` (`0x040000`) + `bcm43458f.hcd` local (`0x080000`), verifica SHA-256 de ambas regiones, comprueba `Bootloader A (val_rc == 0)` y reinicia automáticamente al arranque autónomo desde Flash.
  - Paso opcional `POST /api/wizard/unlock-permanent` (confirmación `REOPEN`) para invocar `nxp-sdp-overrun` externo sin redistribuir código GPL-3.0.
- **Cero binarios propietarios:** distribución 100 % open-source MIT (`hygiene_check.py` en verde).
