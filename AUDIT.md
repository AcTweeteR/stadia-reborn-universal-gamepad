> **Archivo histórico de v0.1.0-alpha.** Las propuestas, licencias atribuidas y conclusiones de las fases anteriores requieren contraste. No ejecutar procedimientos de instalación. Para audit1 prevalecen PRE_HARDWARE_CERTIFICATION.md, UPSTREAM_COMPARISON.md y BLOQUEOS.md de la raíz.

# Auditoría Técnica de Fase 0 — Ecosistema Google Stadia Controller (`AUDIT.md`)

**Fecha de auditoría:** 2026-12-18 / 2026-12-19  
**Alcance verificado:** 39 repositorios principales inventariados + repositorios recién descubiertos (`nihong2077/stadia-hab-unlock`, `luannanxian/stadia-v23-recovered`, `ccdyx-001/stadia-hub`, `larsenglund/stadia-s3-bridge`, `tchebb/nxp-sdp-overrun`, `drivers/hid/hid-google-stadiaff.c` de Linux) + reportes de comunidad Reddit (`1yiwkur`, `1ynsned`). Todos los datos proceden de inspección directa de clones, API de GitHub/Codeberg y evidencias hardware registradas.

---

## 1. Resumen Ejecutivo

1. **Hardware base verificado (`H2B`):** NXP `i.MX RT1061` (Cortex-M7 a 600 MHz, `USB_ANALOG_DIGPROG 0x400D8260 = 0x006C0000`), 16 MiB QSPI NOR Flash a `0x60000000` (`GD25Q128`/`GD25LQ128` `0x17C8` o `W25Q128JW` `0x17EF`), Broadcom `BCM43458F` (BT 4.2 + BLE + Wi-Fi 802.11ac), códec `WM8904` (`0x1A`), detector de jack `TS3A227E` (`0x3B`), fuel gauge `BQ2742X` (`0x55`), cargador `BQ25601` (`0x6B`) y driver LED `LP5562` (`0x30`).
2. **Realidad de los firmwares actuales:**
   - Todos los firmwares Xbox basados en `bruce_pvt_a_prod_signed.bin` (`TommyLiu06`, `Lodolala`, `YUYEYU1412`, `rinkehorb`, `wxl0055 v2.3`, `v4-mod`) son parches binarios sobre el firmware Bluetooth oficial de Google, limitados por un hueco de `2,112` bytes (`0x840`) o por direcciones fijas frágiles y la licencia no comercial de `wxl0055 v2.3`.
   - `gomezluisj/stadia-controller-re` (`stadia-ram-hello`) sí compila y ejecuta en hardware real un HAL bare-metal MIT en DTCM (`0x20000000`) con Switch Pro Classic BT (`057E:2009`), modo `STOP` (`-15 mA`), `FlexPWM4`, `BQ2742X`/`BQ25601`, `LP5562` y `ADC1` + `GPIO2_10` Hall enable, pero aún carece de target XIP Flash, USB HID/XInput, BLE HOGP, audio `WM8904`/`SAI1` y Wi-Fi `USDHC1`.
3. **Realidad de herramientas y macOS Apple Silicon:** **Ninguna herramienta de escritorio auditada funciona de forma nativa en macOS Apple Silicon** (todas dependen de Win32, `powershell.exe`, `pnputil.exe`, WinUI 3, WPF+UMDF2 o `ViGEmBus`). Solo `boot_dtcm.py` (invocando `nxp-sdp-overrun` por `hidapi`) y los flashers WebHID/WebUSB en Chrome (únicamente para firmware firmado o `FR Blank`) operan en macOS.
4. **Pila USB recomendada:** `hathach/tinyusb` (`MIT`) soporta nativamente `OPT_MCU_MIMXRT1XXX` (`dcd_ci_hs.c`, 8 endpoints bidireccionales), HID, `UAC1` (`TUD_AUDIO10_*`), `UAC2` (`TUD_AUDIO20_*`) y drivers personalizados vía `usbd_app_driver_get_cb()`, documentando además la errata crítica **`ERR050101`** del RT1061 (mitigable aislando el micrófono ISO IN en `EP 0x87`).

---

## 2. Inventario Completo de los 39 Repositorios Base

### 2.1 Firmwares y Parches (`firmware`, 7 repositorios)

| # | Repositorio | Lenguaje | Licencia (GitHub / Verificada) | Fork / Padre | Stars | Último Push | Resumen Técnico Verificado |
|---|---|---|---|---|---|---|---|
| 1 | [`kleinerluki/stadia-xbox-v4-mod`](https://github.com/kleinerluki/stadia-xbox-v4-mod) | Python / C / ASM | `MIT` / `MIT` | No | 5 | 2026-12-18 | Patcher abierto (y compilación desde C/ASM en hueco `0x106120`, max `0x0EE0` B) sobre `wxl0055 v2.3-final.bin` (SHA-256 fijo `50f9bbc...`). Añade fix BLE Samsung Tizen, LED reactivo 4 modos (`25 Hz`), modo Sniper, zonas muertas (`6.0%`/`2.5%`), `SupportNoBat=1` y GUI Windows DE/EN (`v4.3.0`, `v4.3.1`). |
| 2 | [`wxl0055/stadia-xbox-controller-firmware`](https://github.com/wxl0055/stadia-xbox-controller-firmware) | Binario | `NOASSERTION` (`MIT` v1 / **Non-Commercial** v2.3) | No | 7 | 2026-12-08 | Solo `.bin` sin código fuente (`v1-final.bin` y `v2.3-final.bin`, `1,077,256` B). Parche sobre `bruce_pvt_a_prod_signed.bin` (`0x107008` B). XInput USB `045E:02B2` + MS OS 2.0 + 3.5mm audio + 1000 Hz + BLE Xbox Series `045E:0B13` + `Capture->Share`. Mantiene zona muerta stock de `12.5%`. |
| 3 | [`TommyLiu06/Stadia-Xbox-Firmware`](https://github.com/TommyLiu06/Stadia-Xbox-Firmware) | Python / Zig | **Sin `LICENSE`** | No | 35 | 2026-11-25 | Parche original sobre `bruce_pvt_a_prod_signed.bin` en hueco `0x6013D5A8` (`0x840` B). XUSB `045E:028E` (49 B, **sin audio USB**), BLE `045E:0B13`, fix vibración BLE (`0xCB28C: 0x0A->0x0E`), 250/500/1000 Hz. Guía solo Linux; incluye `nxp-sdp-overrun` y `.bin`. |
| 4 | [`Lodolala/Stadia-Xbox-Firmware`](https://github.com/Lodolala/Stadia-Xbox-Firmware) | Python / C | **Sin `LICENSE`** | Fork de `TommyLiu06/Stadia-Xbox-Firmware` | 2 | 2026-12-09 | Añade 4 variantes (`circle`/`square` × `stock`/`l3r3`, `v1.0.0`–`v1.0.5`) con XUSB `045E:02F0` + MS OS 1.0 `"XUSB10"` + UAC en interfaces 2/3/4 (`KEEP_STOCK_NUMBERS=True`) y re-enumeración dinámica vía `0x2000a804` (`49`/`173`/`256` B). Incluye 7 `.bin`. |
| 5 | [`YUYEYU1412/Stadia-Xbox-Firmware`](https://github.com/YUYEYU1412/Stadia-Xbox-Firmware) | Python / C | **Sin `LICENSE`** | Fork de `TommyLiu06/Stadia-Xbox-Firmware` | 11 | 2026-12-07 | Scripts Windows (`0-prepare.bat`..`3-flash.bat`, `flash_wizard.py`), `src-dz-circle/` & `src-dz-square/` (`STADIA_DEADZONE=15` USB+BLE, sin audio USB), e incluye `src-stadia-dz/` (`rinkehorb` MIT). Empaqueta 5 `.bin`. |
| 6 | [`rinkehorb/stadia-rate-firmware`](https://github.com/rinkehorb/stadia-rate-firmware) | Python / C | `NOASSERTION` (`MIT` código / `CC-BY-4.0` docs / blobs excluidos) | No | 1 | 2026-12-01 | Parche sobre `bruce` preservando identidad `18D1:9400` y audio UAC (`80`/`204`/`287` B), con tasa USB 250/500/1000 Hz (`Stadia + D-Pad Up/Down`) y modos de zona muerta `none/A/B/C`. En `main` el modo `C` desborda por 74 B; en `dz-c-flash-table-ref` compila en `1,607` B usando punteros a flash. |
| 7 | [`nobodon1956/StadiaRemote`](https://github.com/nobodon1956/StadiaRemote) | JS / Python / PS1 | `MIT` (código propio; terceros mixtos) | No | 66 | 2026-12-01 | Kit Wi-Fi `v1.5.0` sobre Gotham `316382` en **Slot B (`0x60840000`)**. Parchea USB 1000 Hz, Wi-Fi 250 Hz (`0x0A50C6` quita `*2`), zonas muertas `3.5%`/`2.0%`, `SupportNoBat=1`. Incluye `tools/flasher/` (arregla `revertToGotham`), `stadiacast 1.4.0` + mic Opus -> `ffmpeg` -> `VB-CABLE`. `enable_ble` y `always_usb_audio` no están enviados/habilitados. |

### 2.2 Ingeniería Inversa y HAL Bare-Metal (`re`, 4 repositorios)

| # | Repositorio | Lenguaje | Licencia Verificada | Fork / Padre | Stars | Último Push | Resumen Técnico Verificado |
|---|---|---|---|---|---|---|---|
| 8 | [`gomezluisj/stadia-controller-re`](https://github.com/gomezluisj/stadia-controller-re) | C / Python / Java | `MIT` | No | 5 | 2026-12-02 | Referencia hardware verificada (`i.MX RT1061`, NOR, BEE, KVS, HAB, pinout, Ghidra scripts) + **`stadia-ram-hello`** en DTCM `0x20000000`: USB CDC `1FC9:0094` (DMA en OCRAM), `BCM43458F` Switch Pro Classic BT (`057E:2009`, macOS + Switch 2), `FlexPWM4` rumble, `BQ2742X`, `BQ25601`, `LP5562`, `STOP` (`-15 mA`), `extract_hcd.py`, `boot_dtcm.py`. |
| 9 | [`GaryOderNichts/StadiaController`](https://github.com/GaryOderNichts/StadiaController) | Python | `MIT` | No | 314 | 2023-01-25 | Herramienta fundacional `stadiatool.py` (`18D1:9400`, `1FC9:0135`, `15A2:0073`), `fcb_parser`, mapeo XIP NOR (`0x60040000`, `0x60800000`, `0x60840000`), `SRC_GPR7` (`0x400F8038`), lectura FlexSPI `0x402A8000` de 4 bytes. |
| 10 | [`JaimeDelgadoNaya/stadia-controller-research`](https://github.com/JaimeDelgadoNaya/stadia-controller-research) | Python / C | `MIT` | No | 4 | 2026-11-24 | Más de 90 fases en `main` (hasta 108 en ramas) de análisis estático/emulado CI de bootloader `169429`, `bruce 337784`, `hab_rvt` (`0x00200300`), corrección `SRC_GPR7` y sonda `ram_probe.c` (no ejecutada en HW real). |
| 11 | [`4c304af/stadia-controller-reverse-engineering`](https://github.com/4c304af/stadia-controller-reverse-engineering) | Python / Docs | **Sin `LICENSE` en raíz** (`NOTICE.md` archivo privado) | No | 0 | 2026-11-25 | Archivo offline de `224` MB: 11 OTAs `gotham`, 3 `bruce`, flashloader, 17 PDFs FCC `A4R-H2B`, 22 snapshots `.zip` comunitarios y compendio técnico `docs/Stadia手柄逆向资料汇编.md`. |

### 2.3 Flashers, Unlockers y Archivos Binarios (`flasher`, 8 repositorios)

| # | Repositorio | Lenguaje | Licencia Verificada | Fork / Padre | Stars | Último Push | Resumen Técnico Verificado |
|---|---|---|---|---|---|---|---|
| 12 | [`Lodolala/Stadia-Flasher`](https://github.com/Lodolala/Stadia-Flasher) | TypeScript / Python | `MIT` (propio; empaqueta Zadig `GPL-3.0`) | Fork de `YUYEYU1412/Stadia-Flasher` | 21 | 2026-12-09 | UI React 19 + FastAPI + pywebview (`v2.0.1`–`v2.1.0`). Solo Windows (`powershell`, `pnputil`, `xinput1_4.dll`, WebView2). Excelente diseño de seguridad UX: bloqueo `91`–`94`, chequeo `FIELD_RETURN` previo, chequeo slot inactivo no vacío, backup FlexSPI cancelable, parche dinámico nombre BT/USB (`0x6013EF9E`/`0x601234D0`), recuperación `GPR6=2`. |
| 13 | [`KetsuMonda/Stadia-CFW-Studio`](https://github.com/KetsuMonda/Stadia-CFW-Studio) | C# (.NET 9 WinUI 3) / Python | **`GPL-3.0-only`** | No | 0 | 2026-12-06 | Solo Windows x64. Diagnóstico limpio (`stadia_detect.py`: `0x0505` HAB status, serial, FW build, batería), `flashReadFast32()` (8 transacciones vs 16), `winusb_auto.py` temporal sin Zadig con limpieza `RunOnce`, builder ATVV con `capstone`/`keystone-engine`. |
| 14 | [`wxl0055/stadia-xbox-flasher`](https://github.com/wxl0055/stadia-xbox-flasher) | Binario (PyInstaller) | **Personal / Non-Commercial Only** | No | 0 | 2026-12-08 | Sin código fuente (`README.md` + `LICENSE`). Exe Windows x64 que solo flashea `v2.3-final.bin` verificando SHA-256 en mandos ya `FR Blank` con Zadig WinUSB. |
| 15 | [`wxl0055/stadia-fuse-tool`](https://github.com/wxl0055/stadia-fuse-tool) | Python (Tkinter) | **`GPL-3.0`** | No | 1 | 2026-12-03 | Basado en `nxp-sdp-overrun`. Solo Windows (`pyusb`, WinUSB INF/CAT, `devclean.py`). Quema `FIELD_RETURN` (eFuse 0 bit 31). Sin backup ni chequeo de serial DVT. |
| 16 | [`luigimannoni/stadia-controller-flasher`](https://github.com/luigimannoni/stadia-controller-flasher) | HTML / JS / Node | `MIT` en `package.json` (sin `LICENSE`; Apache-2.0 Closure + bins Google) | No | 180 | 2026-02-13 | Mirror self-hosted del flasher WebUSB/WebHID oficial de Google (`pkg` incl. `node16-macos` x64). Funciona en Chrome macOS **solo** para firmware firmado o mandos `FR Blank`; WebHID bloquea el overrun de `2047` B. |
| 17 | [`ChristopherKlay/stadiacontroller`](https://github.com/ChristopherKlay/stadiacontroller) | JS / HTML | **Sin `LICENSE`** | No | 160 | 2026-01-26 | Backup estático del sitio oficial `stadia.google.com/controller` (`app_combined.js` + binarios Google). |
| 18 | [`hazrpg/stadia-flasher`](https://github.com/hazrpg/stadia-flasher) | HTML / JS | **Sin `LICENSE`** | No | 107 | 2024-10-17 | Backup localizado del flasher oficial de Google con `ota.282115...bin`. |
| 19 | [`Scyne/stadiaRawBtFw`](https://github.com/Scyne/stadiaRawBtFw) | Binarios | **Sin `LICENSE`** | No | 249 | 2023-02-08 | Repositorio de datos con `bruce_pvt_a_prod_signed.bin`, `restricted_ivt_flashloader.bin` y `flashloader_fcb_get_vendor_id.bin`. |

### 2.4 Herramientas Host, Configuradores y Drivers (`tools`, 7 repositorios)

| # | Repositorio | Lenguaje | Licencia Verificada | Fork / Padre | Stars | Último Push | Resumen Técnico Verificado |
|---|---|---|---|---|---|---|---|
| 20 | [`4c304af/StadiaToolBox`](https://github.com/4c304af/StadiaToolBox) | C# (WPF .NET 4.8) / C++ | **`GPL-3.0`** | No (derivado de `StadiaLink`) | 1 | 2026-12-15 | Solo Windows 11 x64 (`WinStadia` UMDF2). Incluye `Diagnostics.cs` (`RateProbe` de Hz/mediana/jitter/caídas), `Firmware.cs` (SDP+blhost en C# sobre `hid.dll`) y `HabUnlock.cs` (payload base64 `nxp-sdp-overrun`). |
| 21 | [`minysito/StadiaLink`](https://github.com/minysito/StadiaLink) | C# (WPF .NET 4.8) / C++ | **`GPL-3.0`** | No | 38 | 2026-12-13 | Solo Windows 11 x64. Configurador XInput (`045E:02FD`) sobre `WinStadia` UMDF2 (feature reports `0xE1`–`0xE3`), vibración BT, perfiles, overlay OBS. Sin flasheo. |
| 22 | [`aisk/WinStadia`](https://github.com/aisk/WinStadia) | C / C++ | **`GPL-3.0`** | No | 37 | 2026-12-18 | Driver minidriver UMDF 2.31 sin kernel para Windows 11 x64. Emula Xbox One S (`045E:02FD`) o DS4 (`054C:09CC`); evita bloqueo de vibración BLE usando vtable COM privada de `HidOverGatt.dll`. |
| 23 | [`szninjacat/StadiaLink-Rev`](https://github.com/szninjacat/StadiaLink-Rev) | C# (WPF .NET 4.8) / C++ | **`GPL-3.0`** | Fork de `minysito/StadiaLink` | 5 | 2026-11-13 | Derivado multiidioma de `StadiaLink` (`v1.0.0`) con soporte multilenguaje y canal propio de actualización. Solo Windows. |
| 24 | [`Eiza-1/stadia-pad-companion`](https://github.com/Eiza-1/stadia-pad-companion) | Rust / Tauri 2 | `MIT` | No | 4 | 2026-12-11 | Arquitectura más limpia (`crates/pad-core` + `app/src-tauri`), ViGEmBus + HidHide, curvas, overlay Gemini Live, ~8 MB RAM. **Solo Windows** (`windows = "0.62.2"`, macOS/Linux explícitamente fuera de alcance). Sin flasheo. |
| 25 | [`offvault/Stadia-X`](https://github.com/offvault/Stadia-X) | C++ | `NOASSERTION` (`LICENSE.txt`) | No | 21 | 2026-05-08 | Bridge de baja latencia para Windows usando passthrough Bluetooth vía WSL2 (`stadia_bridge.cpp` + `stadia_receiver.cpp`) y sistema de macros. |
| 26 | [`iamlotp/stadia-controller-bridge`](https://github.com/iamlotp/stadia-controller-bridge) | C++ / Python | `NOASSERTION` (`THIRD_PARTY_LICENSES`) | No | 2 | 2026-08-22 | Bridge WSL2 -> `windows_receiver.exe` (`ViGEmClient`) con soporte multi-mando (`stadia-connect-multi.py`). Solo Windows. |

### 2.5 Receptores Wi-Fi y Dongles BLE/PS5 (`wifi_rx`, 7 repositorios)

| # | Repositorio | Lenguaje | Licencia Verificada | Fork / Padre | Stars | Último Push | Resumen Técnico Verificado |
|---|---|---|---|---|---|---|---|
| 27 | [`jkfran/stadiacast`](https://github.com/jkfran/stadiacast) | Python | `MIT` | No | 184 | 2026-12-05 | Receptor local de referencia para modo Wi-Fi Gotham (`v1.4.1`, builds para Linux/macOS arm64/Windows). Implementa DNS sink `:53`, SNTP `:123`, HTTPS `:443` (con bloqueo SNI `play.googleapis.com` contra apagado Clearcut), WebRTC DTLS/SRTP + `WireHeader2`, audio/mic Opus, rumble (`0x66`, watchdog 5 s) y provisionamiento BLE (`0xFE2C`/`0xFEA0`). Presenta 7 hallazgos de seguridad (ver §6 y ADR-005). |
| 28 | [`erikb-lab/stadiacast-esp32`](https://github.com/erikb-lab/stadiacast-esp32) | C (ESP-IDF) | **Sin `LICENSE`** | No | 28 | 2026-12-01 | Dongle Wi-Fi ESP32-S3 (`v1.8.9`) con `esp_tinyusb` (modos Stadia `18D1:9400`, XInput `1209:9401`, DS4 `054C:09CC`, Switch Pro `057E:2009` con PR #1 ACK `0x81`, PS3 `054C:0268`, UAC1 audio), BLE auto-prov y `nanopb`. **No copiable (sin licencia).** Issues abiertos: #4 build roto sin `certs/privkey.pem`, #5/#8 Android TV/Shield falla con multi-Report-ID y `1209:9401`. |
| 29 | [`Scalee/stadia-dongle`](https://github.com/Scalee/stadia-dongle) | C (ESP-IDF) | **`GPL-3.0`** | No | 21 | 2026-09-01 | Firmware ESP32-S3 BLE Central -> USB Xbox 360 (`v1.0.4`, `usb_xbox.c`, `ble_central.c`). |
| 30 | [`danzig666/stadia-dongle-esp`](https://github.com/danzig666/stadia-dongle-esp) | C (ESP-IDF) | **`GPL-3.0`** | Fork de `Scalee/stadia-dongle` | 11 | 2026-08-26 | Extiende `Scalee` para 1–2 mandos Stadia BLE -> XInput + ratón HID, con WebHID (`docs/webhid-transport.js`) y portal cautivo Wi-Fi (`v1.07`). |
| 31 | [`jazz-zzzz/stadia-dongle-esp`](https://github.com/jazz-zzzz/stadia-dongle-esp) | C (ESP-IDF) | **`GPL-3.0`** | Fork de `danzig666/stadia-dongle-esp` | 14 | 2026-08-01 | Variante del dongle BLE ESP32-S3 con `PRODUCT.md` y portal cautivo. |
| 32 | [`preciziei/stadia-dongle-esp-atoms3u`](https://github.com/preciziei/stadia-dongle-esp-atoms3u) | C (ESP-IDF) | **`GPL-3.0`** | Fork de `danzig666/stadia-dongle-esp` | 7 | 2026-11-27 | Adaptado a M5Stack AtomS3U hasta 3 mandos BLE -> XInput + ratón HID. |
| 33 | [`BjornBrorsson/Stadia_Pico_PS5`](https://github.com/BjornBrorsson/Stadia_Pico_PS5) | C (Pico SDK) | `MIT` | No | 0 | 2026-08-19 | Puente RP2040/Pico W BLE Host (BTstack) -> USB (`XInput 045E:028E`, DS4 `054C:05C4`, DualSense `054C:0CE6`, Switch Pro sin handshake `0x80`/`0x01`, PS3 `054C:0268`). |

### 2.6 Pilas USB y Firmwares Universales de Referencia (`general`, 6 repositorios)

| # | Repositorio | Lenguaje | Licencia Verificada | Fork / Padre | Stars | Último Push | Resumen Técnico Verificado |
|---|---|---|---|---|---|---|---|
| 34 | [`jfedor2/portable-gamepad-firmware`](https://github.com/jfedor2/portable-gamepad-firmware) | C (Zephyr) | `MIT` | No | 29 | 2026-11-06 | Structs C compactos para Stadia (`10` B), Switch (`8` B), XUSB (`20` B), Xbox BLE (`16` B) y `app/src/usb_vbus_mcux_ehci.c` para detección VBUS en NXP MCUX. |
| 35 | [`jfedor2/blue-wire-bridge`](https://github.com/jfedor2/blue-wire-bridge) | C (Zephyr) | `MIT` | No | 1 | 2026-11-06 | Puente genérico BLE HOGP -> USB HID (unidireccional, sin vibración). |
| 36 | [`OpenStickCommunity/GP2040-CE`](https://github.com/OpenStickCommunity/GP2040-CE) | C++ | `MIT` | No | 2628 | 2026-12-18 | Descriptores y drivers USB de referencia (`XInputDescriptors.h`, `SwitchProDescriptors.h`, `SwitchDescriptors.h` HORI `0F0D:0092`, `PS4Descriptors.h`, `HIDDescriptors.h`, `PS3Descriptors.h`). Evitar `shared/xsm3/`. |
| 37 | [`joypad-ai/joypad-os`](https://github.com/joypad-ai/joypad-os) | C | `Apache-2.0` (`MIT` en descriptores portados; `LGPL-2.1` en `libxsm3`) | No | 1757 | 2026-12-17 | Drivers TinyUSB limpios en C (`tud_xinput.c`, `usbd.c`, `xinput_descriptors.h`, `switch_descriptors.h`, `ps4_descriptors.h`, `hid_descriptors.h`, `sinput_descriptors.h`). Obligatorio retirar `lib/libxsm3/xsm3.h` (`LGPL-2.1`). |
| 38 | [`ricardoquesada/bluepad32`](https://github.com/ricardoquesada/bluepad32) | C | `NOASSERTION` (`Apache-2.0` propio + **BlueKitchen BTstack comercial**) | No | 1206 | 2026-11-24 | Host Bluetooth para ESP32/PicoW (`uni_hid_parser_stadia.c`). No es stack de dispositivo USB ni utilizable comercialmente por BTstack. |
| 39 | [`hathach/tinyusb`](https://github.com/hathach/tinyusb) | C | `MIT` | No | 7345 | 2026-12-18 | Pila USB Device/Host Tier-1 para `MIMXRT1061` (`dcd_ci_hs.c`, 8 EPs), HID, UAC1 (`TUD_AUDIO10_*`), UAC2 (`TUD_AUDIO20_*`), `usbd_app_driver_get_cb()`, y documentación oficial de errata `ERR050101`. |

---

## 3. Repositorios Recientemente Descubiertos y Referencias Externas

### 3.1 Hallazgos Principales Auditados en Profundidad

1. **[`tchebb/nxp-sdp-overrun`](https://codeberg.org/tchebb/nxp-sdp-overrun) (Codeberg — `GPL-3.0-only`, Thomas Hebb):**
   - Exploit de desbordamiento de 3 bytes en `sdp_hid_callback()` (`0x0020ea7e`) de BootROM `HAB 4.3.7` en i.MX RT1060 (`sdp_hid_request` `0x2020723c` + `3` -> sobrescribe `sdp_dev` `0x20207a3c` mediante reporte HID `0xFF` de `2047` bytes). Aprovecha fallo de `enable_mpu()` (`0x0020cab8`) que deja OCRAM/DTCM ejecutable.
   - Modos: `ROMC` temporal (`ROMPATCH0D/0A` sobre `hab_get_config()` `0x002147f8`) o `--permanent` (`FIELD_RETURN` eFuse 0 bit 31). Verificado en macOS vía `hidapi` desde `gomezluisj/stadia-controller-re/tools/boot_dtcm.py`.
2. **[`nihong2077/stadia-hab-unlock`](https://github.com/nihong2077/stadia-hab-unlock) (GitHub — `GPL-3.0-or-later`, pushed 2026-12-03):**
   - Envoltorio VirtualBox + Tiny Core Linux 16.2 (`24 MB`, `GPL-2.0`) para esquivar en Windows el límite de `1025` bytes de `hidusb`/WebHID y falsos positivos de antivirus, usando `payload/payload.bin` derivado de `nxp-sdp-overrun --permanent`, más copia archivada en `flash/official/` de los blobs sin licencia del actualizador de Google.
3. **[`luannanxian/stadia-v23-recovered`](https://github.com/luannanxian/stadia-v23-recovered) (GitHub — Sin `LICENSE`, pushed 2026-12-18):**
   - Reconstrucción limpia en ensamblador/C (`src/v23_exact.S`, `ld/v23.ld`, `patches.json`) que reproduce byte a byte `wxl0055 v2.3-final.bin` (`50f9bbc...`), además de una versión C evolutiva (`build/v24-c.bin`), `tools/flash_hid.py` (`hidapi`) y docs de análisis estático de audio, háptica y LED breathing. **No reutilizable directamente por falta de `LICENSE`** y por incluir `nxp-sdp-overrun` (`GPL-3.0`) y `.bin` commiteados.
4. **[`ccdyx-001/stadia-hub`](https://github.com/ccdyx-001/stadia-hub) (GitHub — Sin `LICENSE`, pushed 2026-12-18):**
   - Consola Windows 11 x64 (`v0.3.1`, .NET 7 ASP.NET Core + WPF WebView2 + Three.js + Python). Gestiona `stadiacast`, coexistencia con proxy Clash TUN (`\\.\pipe\verge-mihomo`), hotspot WinRT, telemetría 3D, test Raw HID ~980 Hz y flasheo experimental llamando a `win_sdp_overrun.py` + `stadiatool.py`. **No copiable por carecer de `LICENSE`** y ser exclusivo de Windows.
5. **[`larsenglund/stadia-s3-bridge`](https://github.com/larsenglund/stadia-s3-bridge) (GitHub — `MIT`, 10 stars, pushed 2026-12-18):**
   - Firmware ESP32-S3 en C que expone mandos Stadia BLE como hasta 4 mandos Xbox 360 (XInput) por USB con página de control WebUSB.
6. **Linux `drivers/hid/hid-google-stadiaff.c` (`GPL-2.0-or-later`, Copyright 2023 Google LLC):**
   - Driver oficial del kernel Linux para vibración de `18d1:9400` en USB y Bluetooth. Confirma exactamente el formato de reporte de salida: `HID_REQ_SET_REPORT`, **`STADIA_FF_REPORT_ID = 5`**, 5 bytes `[0x05, strong_lo, strong_hi, weak_lo, weak_hi]`.

### 3.2 Otros Repositorios Relevantes del Barrido de Descubrimiento (`repo_audit.json["discovered"]`)

*(Excluyendo falsos positivos de búsqueda como `stadiamaps/*`, `judero01col/GMap.NET`, `DStacyy/Stadia`, `Kiprotich-Franklin/*` y `BRABcraft/Stadia-IP`.)*

- **Dongles Wi-Fi/BT alternativos:** `dinoyoshi/stadiacast-dongle` (`MIT`, C, ESP32-P4 Wi-Fi + audio + mic + 4P), `Zacolgame/stadia-pico-wifi-dongle` (`MIT`, C, Pico 2 W Wi-Fi + audio + rumble), `linlinvae/pico2w-receiver` (`Apache-2.0`, C, Pico 2 W BT), `Espeer5/Esp32StadiaCon` (sin licencia, ESP32-C6 Bluedroid), `SerjTargarien/stadiacast-esp32-decky` (`NOASSERTION`, plugin Steam Deck Decky).
- **Diagnóstico / Utilidades / Guías:** `imcmurray/stadiaController` (`MIT`, TS, inspector web Linux BT), `cappsyco/stadia-controller-reconnect` (`MIT`, Python, systemd/BlueZ Linux), `danzig666/stadia-controller-guide` (sin licencia, guía ilustrada Windows para `v4.3`), `r3pwn/stadia-controller-flasher` (sin licencia, demake React), `nileshchakraborty/stadia-bluetooth-vibration` (sin licencia), `mroberts19vibe/stadia-BT-windows` (`NOASSERTION`), `tentacle-pro/stadia_wave` (`NOASSERTION`, voz sobre Wi-Fi).
- **Archivos de dumps binarios Google (sin licencia):** `vouiren/StadiaFW`, `merlinschumacher/Stadia-Controller-Bluetooth-Firmware-Bin`, `ricky8k/Stadia-Controller-Firmware`, `StadiaMemories/firmware`, `VipexMA/Stadia_Controller_Firmware`, `gabrielbauman/stadia-firmware`.

---

## 4. Árbol de Forks y Linajes Técnicos

```text
[NXP BootROM / Tools]
├── GaryOderNichts/StadiaController (MIT, stadiatool) ──> base de protocolo SDP/Flashloader en casi todos los flashers
└── tchebb/nxp-sdp-overrun (GPL-3.0-only)
    ├── wxl0055/stadia-fuse-tool (GPL-3.0)
    ├── nihong2077/stadia-hab-unlock (GPL-3.0-or-later)
    ├── 4c304af/StadiaToolBox (GPL-3.0, HabUnlock.cs base64)
    ├── KetsuMonda/Stadia-CFW-Studio (GPL-3.0-only, win_sdp_overrun.py)
    ├── nobodon1956/StadiaRemote (sdp_win/ GPL-3.0-only)
    └── gomezluisj/stadia-controller-re (MIT, boot_dtcm.py lo invoca como subproceso)

[Parches binarios sobre bruce_pvt_a_prod_signed.bin]
├── TommyLiu06/Stadia-Xbox-Firmware (sin LICENSE)
│   ├── Lodolala/Stadia-Xbox-Firmware (sin LICENSE) ──> + UAC 2/3/4, 045E:02F0, 4 variantes
│   └── YUYEYU1412/Stadia-Xbox-Firmware (sin LICENSE) ──> + Windows batch/wizard + src-stadia-dz (rinkehorb MIT)
│       └── YUYEYU1412/Stadia-Flasher ──> Lodolala/Stadia-Flasher (MIT propio)
├── wxl0055/stadia-xbox-controller-firmware (v1 MIT / v2.3 Non-Commercial)
│   ├── kleinerluki/stadia-xbox-v4-mod (MIT, patcher abierto sobre v2.3)
│   └── luannanxian/stadia-v23-recovered (sin LICENSE, reconstrucción exacta de v2.3)
└── rinkehorb/stadia-rate-firmware (MIT código, conserva 18D1:9400 + audio)

[Drivers / Configuradores Windows]
└── aisk/WinStadia (GPL-3.0, UMDF2)
    └── minysito/StadiaLink (GPL-3.0)
        ├── szninjacat/StadiaLink-Rev (GPL-3.0, fork GitHub)
        └── 4c304af/StadiaToolBox (GPL-3.0, derivado)

[Receptores Wi-Fi / Dongles BLE]
├── jkfran/stadiacast (MIT) ──> protocolo base para nobodon1956/StadiaRemote, erikb-lab/stadiacast-esp32 (sin LICENSE), dinoyoshi, Zacolgame
└── Scalee/stadia-dongle (GPL-3.0)
    └── danzig666/stadia-dongle-esp (GPL-3.0)
        ├── jazz-zzzz/stadia-dongle-esp (GPL-3.0)
        └── preciziei/stadia-dongle-esp-atoms3u (GPL-3.0)
```

---

## 5. Evidencia de Comunidad (Reddit)

| Hilo Reddit | Tema / Reporte | Estado de Verificación Técnica |
|---|---|---|
| **`1yiwkur`** | Reportes de desbloqueo en macOS bajo el nombre **LaCipe** | **Sin repositorio fuente público verificado hasta la fecha.** Sin embargo, la viabilidad técnica en macOS queda independientemente confirmada por `gomezluisj/stadia-controller-re/tools/boot_dtcm.py`, que ejecuta `nxp-sdp-overrun/main.py` vía `hidapi` (`IOHIDDeviceSetReport` admite >1025 B en macOS a diferencia de Windows `hidusb`/WebHID), sujeto a validación empírica en Apple Silicon frente a `IOUSBHIDDriver` (`audit_tools.md` §4). |
| **`1ynsned`** | Mod asistido por IA sobre Xbox v2.3 (`stadia-xbox-v4-mod`) | **Verificado completamente** en [`kleinerluki/stadia-xbox-v4-mod`](https://github.com/kleinerluki/stadia-xbox-v4-mod) (`MIT`, releases `v4.3.0` y `v4.3.1` del 2026-12-18). Código fuente real en `src/stadia_v4_mod.c`, `src/stadia_v4_stubs.s`, `patch_v23.py` y `gui/`. |

---

## 6. Verificación de Hallazgos Preliminares (Sección 7)

| # | Hallazgo / Hipótesis Preliminar | Veredicto | Evidencia Verificada en Auditoría |
|---|---|---|---|
| 1 | **`wxl0055 v2.3` está basado en Gotham Wi-Fi (`316382`) vs Bruce BT (`337784`)** | **Corregido (es Bruce)** | `audit_fw.md` §2 confirma que `v1-final.bin` y `v2.3-final.bin` (`1,077,256` B) son parches sobre `bruce_pvt_a_prod_signed.bin` (`1,050,984` B extendido a `0x107008` B). Las cadenas `gotham_pvt` / `GothamYeti_a_img` ya existen dentro del binario oficial `bruce` de Google. |
| 2 | **`wxl0055 v2.3` no puede redistribuirse en un proyecto MIT/GPL** | **Confirmado** | `LICENSE-v2.3` restringe `v2.3-final.bin` exclusivamente a *"personal, non-commercial research and study only"*, prohibiendo uso o redistribución comercial. Solo `v1-final.bin` lleva `MIT` (`LICENSE`). |
| 3 | **`kleinerluki/stadia-xbox-v4-mod` es limpio en binario pero frágil en offsets** | **Confirmado** | Repo y release `StadiaModFlasher-Windows-x64.zip` no contienen binarios de Google ni de `wxl0055`; pero `patch_v23.py` exige el SHA-256 exacto de `v2.3-final.bin`, 16 offsets fijos y 4 direcciones RAM/ROM exactas (`0x2000a7c4`, `0x2001a430`, `0x2002a9c0`, `0x60142281`). |
| 4 | **`Lodolala/Stadia-Xbox-Firmware` mantiene audio UAC y XInput driverless en Windows** | **Confirmado (con restricción de licencia)** | Usa `045E:02F0` + MS OS 1.0 `"XUSB10"` + UAC en interfaces **2, 3, 4** (`KEEP_STOCK_NUMBERS=True`, evitando Error Code 10) con re-enumeración vía `0x2000a804` (`49`/`173`/`256` B). Pero **carece de `LICENSE`** y distribuye 7 `.bin`. |
| 5 | **`rinkehorb/stadia-rate-firmware` desborda en `main` pero funciona en rama `dz-c-flash-table-ref`** | **Confirmado** | En `main`, el modo `C` ocupa `2,186` B y excede en `+74` B el hueco `0x840` (`2,112` B). En `dz-c-flash-table-ref` usa punteros a flash (`0x6011E45A`, `0x6011E4D2`, `0x6011E59E`), reduciendo modo `C` a `1,607` B y logrando `946.7 Hz` promedio (`1.000 ms` mediana) con audio UAC y BLE `124.6 Hz`. |
| 6 | **`nobodon1956/StadiaRemote` tiene `enable_ble` y `always_usb_audio` listos en `v1.5.0`** | **Refutado / No enviado** | En `build_316382_custom.py:119-122`, ambos targets compilados pasan `ble=False, usb_audio=False`. `HidOverGatt=1` ralentiza el arranque Wi-Fi y `always_usb_audio` no está expuesto ni probado ni soportado en `v1.5.0`. |
| 7 | **`gomezluisj/stadia-controller-re` es ya un reemplazo completo de firmware** | **Matizado** | Es una base **real y verificada en HW** (HAL RT1061, USB CDC OCRAM, Switch Pro Classic BT en macOS/Switch 2, `FlexPWM4`, `BQ2742X`, `BQ25601`, `LP5562`, `STOP` `-15 mA`), pero hoy es **solo DTCM RAM** y le falta XIP Flash, USB HID/XInput, BLE HOGP, audio `WM8904`/`SAI1` y Wi-Fi `USDHC1`. |
| 8 | **`hathach/tinyusb` soporta RT1061 + UAC1/UAC2 pero tiene una errata crítica** | **Confirmado** | `OPT_MCU_MIMXRT1XXX` (`dcd_ci_hs.c`, 8 EPs) soporta HID + `TUD_AUDIO10_*`/`TUD_AUDIO20_*` + `usbd_app_driver_get_cb()`, pero **`ERR050101`** exige colocar el micrófono ISO IN en **`EP 0x87`** para no desactivar EPs OUT en hubs compartidos. |
| 9 | **`nxp-sdp-overrun` contamina con GPL-3.0-only si se importa/enlaza y funciona sin VM en macOS** | **Confirmado (con prueba M-series pendiente)** | Licencia `GPL-3.0-only` confirmada (`main.py`, `targetmemory.py`). `boot_dtcm.py` ya lo invoca como subproceso con `hidapi` en macOS, aunque `audit_tools.md` recomienda validar en hardware Apple Silicon `IOHIDDeviceSetReport` vs `sudo` + `libusb` para `1FC9:0135` (`0xFF`, `2047` B). |
| 10 | **Existen flashers o configuradores nativos para macOS Apple Silicon** | **Refutado** | 0 de los flashers/configuradores de escritorio auditados corren nativamente en macOS Apple Silicon; todos dependen de APIs/drivers Windows (WinUI 3, WPF, UMDF2, `ViGEmBus`, `powershell.exe`, `pnputil.exe`). |
| 11 | **`erikb-lab/stadiacast-esp32` es reutilizable en MIT y funciona en Android TV** | **Refutado (doble)** | **Sin `LICENSE`** (*All Rights Reserved* por defecto). Además presenta fallo de compilación (#4 `privkey.pem` ausente) e incompatibilidad en Android TV/Shield (#5/#8 por multi-ID HID y `1209:9401`). |
| 12 | **`jkfran/stadiacast` es seguro para uso directo sin endurecimiento** | **Refutado** | Expone puertos en `0.0.0.0`, plano HTTP/HTTPS sin autenticar (`/_status`, `/_rumble`, `/_audio`), cero autenticación de mando y `rtc/endpoint.py` **no corta la sesión en mismatch de fingerprint DTLS**. |

---

## 7. Comparativa Objetiva de Opciones Base (Opciones A, B, C, D, E)

| Criterio | Opción A: Parcheo Binario `bruce` (`TommyLiu06` / `Lodolala` / `v4-mod` / `rinkehorb`) | Opción B: Parcheo Binario `gotham 316382` (`StadiaRemote` Slot B) | Opción C: Bare-Metal Puro desde Cero (`stadia-controller-re` + `TinyUSB` en Slot A / DTCM) | Opción D: Híbrida Dual-Track (Track 1 Bare-Metal MIT Slot A/DTCM + Track 2 Parcheadores Locales Stock/Slot B) | Opción E: Solo Dongle / Bridge Externo (`stadiacast` / `ESP32` / `WinStadia` / `pad-companion`) |
|---|---|---|---|---|---|
| **Base técnica** | Inyección binaria en hueco `0x840` o offsets fijos de `bruce` | Parches quirúrgicos en OTA `316382` (Slot B `0x60840000`) | C bare-metal MIT sobre HAL `RT1061` + `TinyUSB` + descriptores MIT/`Apache-2.0` | **Track 1:** Opción C (`0x60040000` / `0x20000000`) · **Track 2:** `extract_hcd`, `RATE-B`, `Gotham 316382` Slot B | Software en PC/Mac o dongle ESP32/Pico comunicando con firmware stock |
| **Licencia resultante** | Problemática (`NO LICENSE` en `TommyLiu06`/`Lodolala`; Non-Commercial en `v2.3`) | `MIT` en scripts locales; dependiente de binario Google en ejecución | **100% `MIT` limpia** (excluyendo `libxsm3` y aislando `nxp-sdp-overrun`) | **100% `MIT` limpia** (separación en 4 zonas + subproceso Zona 4) | Mixta (`MIT` en `stadiacast`/`pad-companion`, `GPL-3.0` en `WinStadia`/`stadia-dongle`, sin licencia en `erikb-lab`) |
| **Espacio de código / RAM** | Crítico: `2,112` B (`0x840`) o `3,808` B (`0x0EE0`) | Parches mínimos sobre 4.16 MB propietarios | Completo: **7.75 MiB** Slot A + `384K DTCM / 128K ITCM` | Completo en Slot A (`7.75 MiB`) + Slot B reservado (`7.75 MiB`) | N/A en el mando (limitado por MCU dongle o host) |
| **Audio USB 3.5 mm + Mic** | Sí en `Lodolala`/`v2.3`/`rinkehorb`; ausente en `TommyLiu06`/`YUYEYU1412` | Mic integrado Wi-Fi (`VB-CABLE`); `3.5mm` solo en modo cableado; `always_usb_audio` roto/deshabilitado | Implementable vía `TinyUSB` UAC1 (`EP 0x87` / `0x02`) + `WM8904` + `TS3A227E` (requiere bring-up) | **Inmediato vía Track 2 (`RATE-B`/Slot B) y nativo limpio en Track 1** | Solo vía `stadiacast` Opus en Wi-Fi; nulo en BT stock |
| **Perfiles USB / BT / BLE** | XInput + BLE Xbox o Stadia HID (no ambos a la vez sin reflashear) | Stadia HID + Wi-Fi; BLE deshabilitado (`HidOverGatt=0`) | Multi-perfil nativo (`XInput`, `Switch Pro`, `DS4`, `Stadia HID`, `Universal HID`) + BT Classic + futuro BLE HOGP | **Track 1 multi-perfil evolutivo + Track 2 Wi-Fi/Stock inmediato** | Limitado por firmware stock (`12.5%` deadzone BLE, sin XInput nativo al enchufar) |
| **Wi-Fi (`stadiacast`)** | No (en Slot A `bruce` elimina stack Wi-Fi) | **Sí** (nativo en `316382` Slot B) | Requeriría traer pila SDIO `USDHC1` + TLS/WebRTC en RT1061 (muy costoso) | **Sí, preservado intacto en Slot B (`316382`)** | Sí (con `stadiacast` en host o dongle) |
| **Soporte macOS Apple Silicon** | Parcial (solo como dispositivo Xbox BT / Stadia HID; sin tool nativo) | Sí como cliente `stadiacast` v1.4.1 (`macos-arm64`), sin flasheador nativo | Total con `SUF Studio` / `suf-cli` + Switch Pro / HID / Audio UAC1 nativos | **Total** (`SUF Studio` nativo + Switch Pro/HID/Audio + companion Wi-Fi endurecido) | Nulo para `WinStadia`/`pad-companion`/`StadiaToolBox` (solo Windows) |
| **Mantenibilidad / Fragilidad** | Muy alta fragilidad (offsets mágicos, sin fuentes reales de la base) | Media-Alta (parches sobre binario cerrado `316382`) | Alta mantenibilidad (C modular con CI y tests) | **Óptima:** núcleo limpio mantenible + red de seguridad dual-slot | Alta fragilidad en drivers Windows (`HidOverGatt.dll` privado) |
| **Veredicto** | **Descartada** como base principal (deuda técnica y legal) | **Insuficiente sola** (sin BLE ni perfiles USB nativos) | **Correcta para el firmware, pero lenta para entregar Wi-Fi/audio día 1** | **ELEGIDA (ADR-001)** | **Solo complemento** (opcional Wi-Fi companion endurecido) |
