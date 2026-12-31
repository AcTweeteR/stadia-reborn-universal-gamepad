# SUF v0.6.0-alpha — All-in-One Guided Studio & First Physical Hardware Bring-Up

🌐 **[🇬🇧 English](#english)** · **[🇪🇸 Español](#español)**

---

<a id="english"></a>

## 🇬🇧 English

### Highlights
- **All-in-One Guided Wizard (`SUF Studio` Tab `00`):** step-by-step automated workflow for macOS (`SUF Studio.app`) and Windows (`SUF Studio.exe`) covering controller auto-detection (`OEM 18D1:9400`, `Google Bootloader 18D1:946B`, `NXP SDP 1FC9:0135`, and live `SUF 0xFF53`), zero-risk reversible RAM boot (`ROMC` + `suf-ram-minimal.bin`), read-only NOR flash backup + local Bluetooth `.hcd` extraction (`0xF9`), and live 1000 Hz USB profile switching.
- **First Real Physical Hardware Bring-Up (`PASS_HARDWARE` on a `PVT` `9B13**********` unit, macOS Apple Silicon):**
  - Native `hidapi` SDP detection (`SP Blank RT Family` `1FC9:0135`) and live `HAB` query (`CLOSED` → `OPEN` via temporary RAM-only `ROMC`, zero eFuses touched).
  - Real SoC register reads via `SdpClient`: `DIGPROG = 0x006C0000` (`MIMXRT1061` rev A0) and `OCOTP_CFG0 = 0x40B28C03`.
  - Volatile DTCM RAM boot of `suf-ram-minimal.bin` (`0x20000000`): live `0xF0` telemetry (`BQ2742X` + `BQ25601` `3772–3901 mV`, charging), resting ADC stick centering (`129, 128, 128, 128`), live profile switch (`045E:02F0` → `1209:945F`), and real USB polling rate measured at **`992.31 Hz`** (`1.000 ms` median, `0.019 ms` MAD jitter).
  - Open-source MIT ROM-API NOR reader (`0xF9`): verified real `"FCFB"` FCB, `0x412000D1` Boot IVT, private backup of `low_256k.bin`, `bootloader_a_128k.bin`, and `app_a_1m.bin`, and local extraction of genuine `bcm43458f.hcd` (`53,450 B`, `228` HCI commands) + clean `private-hcd-check` link (`122,320 B` in DTCM).
- **Safety Boundaries Unchanged:** Persistent NOR flash writes and irreversible `FIELD_RETURN` eFuse burning remain disabled (`installation_allowed: false`, `hardware_certified: false`).

---

<a id="español"></a>

## 🇪🇸 Español

### Novedades
- **Asistente Guiado Todo-en-Uno (`SUF Studio`, pestaña `00`):** flujo paso a paso para macOS (`SUF Studio.app`) y Windows (`SUF Studio.exe`) con autodetección (`OEM 18D1:9400`, `Google Bootloader 18D1:946B`, `NXP SDP 1FC9:0135` y `SUF 0xFF53`), arranque volátil en RAM 100 % reversible (`ROMC` + `suf-ram-minimal.bin`), copia de seguridad NOR en solo lectura + extracción local de `.hcd` Bluetooth (`0xF9`) y cambio de perfil USB a 1000 Hz en vivo.
- **Primera validación física en hardware real (`PASS_HARDWARE` en unidad `PVT` `9B13**********`, macOS Apple Silicon):**
  - Detección nativa `hidapi` de `SP Blank RT Family` (`1FC9:0135`) y lectura real de `HAB` (`CLOSED` → `OPEN` mediante `ROMC` temporal en RAM, sin quemar eFuses).
  - Lectura real de registros vía `SdpClient`: `DIGPROG = 0x006C0000` (`MIMXRT1061` rev A0) y `OCOTP_CFG0 = 0x40B28C03`.
  - Arranque volátil en DTCM (`0x20000000`) de `suf-ram-minimal.bin`: telemetría `0xF0` real (`BQ2742X` + `BQ25601` `3772–3901 mV`, carga activa), sticks centrados (`129, 128, 128, 128`), cambio de perfil en vivo (`045E:02F0` → `1209:945F`) y sondeo USB real medido a **`992.31 Hz`** (`1.000 ms` mediana, `0.019 ms` jitter MAD).
  - Lector NOR abierto MIT por ROM API (`0xF9`): verificación real de `FCB` (`"FCFB"`), `Boot IVT` (`0x412000D1`), copia de seguridad privada de `low_256k.bin`, `bootloader_a_128k.bin` y `app_a_1m.bin`, y extracción local de `bcm43458f.hcd` (`53,450 B`, `228` comandos HCI) con enlace limpio en `private-hcd-check` (`122,320 B` en DTCM).
- **Seguridad física sin cambios:** La escritura persistente en Flash NOR y el quemado irreversible del eFuse `FIELD_RETURN` permanecen bloqueados (`installation_allowed: false`, `hardware_certified: false`).
