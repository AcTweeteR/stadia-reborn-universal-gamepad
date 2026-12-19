> **Archivo histórico de v0.1.0-alpha.** Las propuestas, licencias atribuidas y conclusiones de las fases anteriores requieren contraste. No ejecutar procedimientos de instalación. Para audit1 prevalecen PRE_HARDWARE_CERTIFICATION.md, UPSTREAM_COMPARISON.md y BLOQUEOS.md de la raíz.

# Arquitectura Técnica — Stadia Universal Firmware (SUF)

Documentación de arquitectura verificada directamente sobre el código fuente en `firmware/`, `tools/`, `third_party/` y `tests/`.

---

## 1. Estructura Modular del Repositorio

```text
Stadia-controller/
├── firmware/                      # Firmware C11 bare-metal (MIMXRT1061, MIT)
│   ├── Makefile                   # Targets: host-test, xip, ram, size, clean
│   ├── core/                      # startup.c (IVT/BuildInfo/VTOR), main.c, suf_types.h
│   ├── hardware/                  # rt1061_regs.h, hal_rt1061.{c,h}, freestanding/
│   ├── linker/                    # suf_xip.ld (Slot A 0x60040000), suf_ram.ld (DTCM 0x20000000)
│   ├── usb/                       # tusb_config.h, usb_descriptors.{c,h}, usb_device.{c,h}, tud_xinput.{c,h}
│   ├── profiles/                  # XInput, Universal HID, Stadia, Switch Pro, DS4, SUF Vendor (0xF0..0xF7)
│   ├── audio/                     # ts3a227e.{c,h}, wm8904.{c,h}, audio_manager.{c,h}
│   ├── bluetooth/                 # bt_protocol.{c,h} (HCD iter, SDP paginado, BLE Xbox/Tizen, 4 slots)
│   ├── input/                     # input_pipeline.{c,h} (calibración, DZ, curvas, precisión, tándem)
│   ├── haptics/                   # haptics.{c,h} (FlexPWM4 + watchdog + HD Rumble -> ERM)
│   ├── power/                     # power.{c,h} (BQ2742X/BQ25601, LP5562 W/O/R, auto-sleep STOP)
│   ├── recovery/                  # recovery.{c,h} (decodificación de combos de arranque)
│   ├── settings/                  # settings.{c,h} (suf_settings_t, wire 196 B + CRC-32 IEEE)
│   └── wifi/                      # wifi_manager.{c,h} (handoff seguro SRC_GPR7 = 2 -> Slot B)
├── third_party/tinyusb/           # Submódulo TinyUSB 0.17.0 (MIT) sin modificaciones
├── tools/
│   ├── flasher/                   # suf-cli: transport, sdp, flashloader, safety, backup, unlock
│   ├── firmware-builder/          # extract_hcd.py, stock_patcher.py, manifest.py, package_release.py, hygiene_check.py
│   ├── configurator/              # protocol.py (códec binario 0xF0..0xF7 idéntico a firmware)
│   ├── diagnostics/               # rate_probe.py, selfcheck.py
│   ├── suf-studio/                # server.py (FastAPI 127.0.0.1), app.py, launch_macos.sh, web/
│   └── wifi-companion/            # suf_wifi_guard.py (política endurecida para Slot B + stadiacast)
├── tests/
│   ├── firmware/                  # test_suf_firmware.c (179 aserciones C en host)
│   ├── tools/                     # test_flasher.py, test_builder_and_diag.py, test_studio_and_config.py
│   └── integration/               # test_end_to_end.py
└── releases/v0.1.0-alpha/         # suf-xip.bin, suf-ram.bin, manifest.json, SHA256SUMS.txt, RELEASE_NOTES.md
```

---

## 2. Mapa de Memoria NOR Flash (16 MiB QSPI @ `0x60000000`)

La memoria Flash externa de 16 MiB (JEDEC `0x17C8` GigaDevice / `0x17EF` Winbond vía FlexSPI `0x402A8000`) mantiene el particionado dual-slot de fábrica para preservar calibración e identidad por unidad y permitir rollback por `SRC_GPR7`:

| Offset Flash | Dirección XIP | Tamaño | ID | Contenido | Política de Seguridad SUF |
|---|---|---|---|---|---|
| `0x000000–0x000FFF` | `0x60000000` | 4 KiB | — | **FCB** (`"FCFB"`) | **Protegido** (`PROTECTED_RANGES`) — nunca sobrescribir en flasheo normal. |
| `0x001000–0x001FFF` | `0x60001000` | 4 KiB | `0x12` | **Boot IVT** | **Protegido** — apunta a Bootloader A (`0x60801000`). |
| `0x002000–0x005FFF` | `0x60002000` | 16 KiB | `7`, `10` | Crash Store B / Reserved Low | Sin uso por SUF. |
| `0x006000–0x037FFF` | `0x60006000` | 200 KiB | `8,9,11,17` | Bug Reports, User KVS, BT NVRAM, Aux | **BEE Region 1 cifrado (AES-128-ECB único por SoC)** — **Protegido**. |
| `0x038000–0x03BFFF` | `0x60038000` | 16 KiB | `5` | **Factory KVS** (`serial`, calibración) | **CRÍTICO — PROHIBIDO BORRAR** (`PROTECTED_RANGES`). |
| `0x03C000–0x03FFFF` | `0x6003C000` | 16 KiB | `4` | **Bootloader KVS** | **Protegido** — metadatos de Bootloader A. |
| **`0x040000–0x7FFFFF`** | **`0x60040000`** | **7,75 MiB** | `1` | **Application Slot A (`suf-xip.bin`)** | IVT @ `+0x000` (`0xD1002041`), `BuildInfo` @ `+0x400`, `.isr_vector` @ `+0x600`. |
| `0x800000–0x81FFFF` | `0x60800000` | 128 KiB | `3` | **Bootloader A** (2ª etapa Google) | Intacto para conmutación `SRC_GPR7` (`0x400F8038`). |
| `0x820000–0x83FFFF` | `0x60820000` | 128 KiB | `19` | Bootloader B | Reservado. |
| **`0x840000–0xFFFFFF`** | **`0x60840000`** | **7,75 MiB** | `2` | **Application Slot B** (ej. Gotham `316382`) | Respaldo / modo Wi-Fi (`SRC_GPR7 = 2`). |

---

## 3. Mapa RAM, FlexRAM y Sección `.ocram_dma`

- **Configuración de enlace en `v0.1.0-alpha` (`suf_xip.ld` / `suf_ram.ld`):**
  - `DTCM` (`0x20000000`, `128 KiB`): pila (`_estack = 0x20020000`), `.data` (`48 B`) y `.bss` (`5.632 B`). En `suf-ram.bin`, también aloja `.isr_vector` @ `0x20000000`, `.ivt` sin firmar @ `0x20000400` y `.text` @ `0x20000440` (`entry = 0x20003A45`).
  - `OCRAM_DMA` (`0x20200000`, `128 KiB`, `NOLOAD`, alineada a `2048 B`): sección `.ocram_dma` (`3.584 B` medidos en ELF `v0.1.0-alpha`) inicializada a cero en `Reset_Handler` vía `hal_ocram_dma_init()`.
- **Por qué `.ocram_dma` es obligatoria:** el controlador DMA de `USB_OTG1` (`0x402E0000` / `dcd_ci_hs`) en i.MX RT1061 **no puede acceder a DTCM**. `tusb_config.h` fuerza `CFG_TUSB_MEM_SECTION` y `CFG_TUD_MEM_SECTION` a `__attribute__((section(".ocram_dma")))` con alineación de 32 bytes.
- **FlexRAM (`IOMUXC_GPR_GPR17 = 0x400AC044`):** definido en `rt1061_regs.h`; los scripts actuales mantienen los bancos conservadores de arranque de 128 KiB DTCM + 128 KiB OCRAM hasta validar la reconfiguración ampliada (`0xFFAAAAAA`) en hardware físico.

---

## 4. Pila USB TinyUSB, Perfiles y Mitigación `ERR050101`

El dispositivo se configura en Full-Speed (`OPT_MODE_FULL_SPEED`, trama de 1 ms para soportar `bInterval` de `4 / 2 / 1 ms` = `250 / 500 / 1000 Hz`) y `bcdUSB = 0x0210` (habilita descriptor BOS / MS OS 2.0).

### 4.1 Tabla de Perfiles USB (`usb_descriptors.c`)

| Perfil | `VID:PID` | Producto | Clase / Interfaz 0 | Particularidades |
|---|---|---|---|---|
| `SUF_PROFILE_XINPUT` | `045E:02F0` | `Xbox Controller` | Vendor `0xFF/0x5D/0x01` (`tud_xinput.c`) | Descriptor XInput 16 B (`0x21`) + MS OS 1.0 (`0x20` → `XUSB10`) + MS OS 2.0 (`0x21`). |
| `SUF_PROFILE_UNIVERSAL_HID` | `1209:945F` | `SUF Universal Gamepad` | HID Gamepad | Report ID 1 (16 B input: 17 botones, hat, 4 ejes u8, 2 gatillos u16, 3 B estado) + Report ID 2 (rumble 5 B). |
| `SUF_PROFILE_STADIA` | `18D1:9400` | `Stadia Controller rev. A` | HID Gamepad | Report ID 3 (input 10 B), Report ID 4 (batería cada 5 s), Report ID 5 (`hid-google-stadiaff` rumble 5 B). |
| `SUF_PROFILE_SWITCH_PRO` | `057E:2009` | `Pro Controller` | HID 64 B (`raw64`) | Handshake USB `0x80`/`0x81`, subcomandos `0x01`/`0x02`/`0x10`/`0x21` y CRC-8. |
| `SUF_PROFILE_DS4` | `054C:09CC` | `Wireless Controller` | HID 64 B (`raw64`) | Feature reports `0x02`, `0x12`, `0xA3`, `0xF2`. |

### 4.2 Asignación de Interfaces y Endpoints (`ERR050101` Safe)

En `MIMXRT1061` rev `A0` (`DIGPROG = 0x006C0000`), la errata **`ERR050101`** provoca que tokens IN dirigidos por el host al mismo número de endpoint en otro dispositivo del hub USB puedan desarmar endpoints OUT si el RT1061 usa un EP ISO IN bajo. Por ello SUF fija el micrófono ISO IN en **`EP 0x87`**:

| Interfaz | Función | Endpoint(s) | Tipo | Tamaño Máx. |
|---|---|---|---|---|
| `ITF 0` (`SUF_ITF_GAMEPAD`) | Gamepad / XInput | `0x81` IN, `0x01` OUT | Interrupt | 64 B (HID) / 32 B (XInput) |
| `ITF 1` (`SUF_ITF_VENDOR_HID`) | Configurador SUF (`0xF0–0xF7`) | `0x83` IN, `0x03` OUT | Interrupt | 64 B |
| `ITF 2` (`SUF_ITF_AUDIO_CTRL`) | Audio Control UAC2 (`bInterfaceProtocol = 0x20`) | — | Control | IAD + UAC2 (`234 B` totales cuando hay jack) |
| `ITF 3` (`SUF_ITF_AUDIO_SPK`) | Auriculares 48 kHz 16-bit estéreo | **`0x02` OUT** | Isochronous Adaptive | `196 B/ms` |
| `ITF 4` (`SUF_ITF_AUDIO_MIC`) | Micrófono 48 kHz 16-bit mono | **`0x87` IN** (`ERR050101`) | Isochronous Async | `98 B/ms` |

*Nota:* TinyUSB `0.17.0` (`audio_device.c`) exige UAC2 (`0x20`); además, `ITF 2..4` solo se exponen cuando `usb_audio_enable = 1` y `TS3A227E` detecta un jack conectado (`SUF_JACK_NONE` oculta las interfaces de audio mediante `suf_usb_request_reenum()`).

---

## 5. Protocolo Binario Vendor HID (`0xF0–0xF7`, 64 Bytes)

Implementado de forma idéntica en `firmware/profiles/profile_suf_vendor.c` y `tools/configurator/protocol.py` sobre `ITF 1` (`Usage Page 0xFF53`). El byte `0` es siempre el `Report ID`, el byte `1` en petición es `op` (`0x00 = GET`, `0x01 = SET`, salvo `0xF6`/`0xF7`) y en respuesta es el estado (`0x00 = OK`, `0x01 = ERR_ARG`, `0x02 = ERR_CMD`):

| Report ID | Constante | Dirección / Ops | Payload principal |
|---|---|---|---|
| `0xF0` | `SUF_VENDOR_INFO_TELEMETRY` | `GET` | Versión (`major, minor, patch`), perfil activo, tasa Hz (`u16`), batería (`soc_pct`, `voltage_mv`, `current_ma`, flags), audio (`jack`, flags mute/active/uac, volumen), `uptime_ms` (`u32`). |
| `0xF1` | `SUF_VENDOR_PROFILE_RATE` | `GET` / `SET` | `profile` (`0..4`) + `poll_rate_hz` (`250 / 500 / 1000`). |
| `0xF2` | `SUF_VENDOR_STICK_CONFIG` | `GET` / `SET` | `dz_left/right` (`0..15000`), `dz_mode` (`0..3`), `curve` (`0..3`), `sens_left/right` (`50..200%`), `precision_scale_pct` (`10..100%`), `trig_dz_left/right` (`0..30000`), calibración `stick_center[4]` / `stick_halfspan[4]` y `trig_idle/full[2]`. |
| `0xF3` | `SUF_VENDOR_REMAP` | `GET` / `SET` | Tabla `remap[17]` (`0..16` o `0xFF`) + 4 acciones especiales (`assistant_short`, `assistant_long`, `capture_short`, `capture_long`). |
| `0xF4` | `SUF_VENDOR_HW_OPTIONS` | `GET` / `SET` | `haptics_intensity_pct` (`0..100`), `haptics_profile` (`0..2`), `led_mode` (`0..3`), `led_brightness_pct` (`0..100`), `auto_sleep_min` (`0..120`), `support_no_bat`, `mic_default_muted`, `usb_audio_enable`, `mic_muted` actual. |
| `0xF5` | `SUF_VENDOR_SELF_TEST` | `SET` | Prueba directa de háptica y LED: `left` (`u16`), `right` (`u16`), `duration_ms` (`u16`), `led_pattern` (`u8`). |
| `0xF6` | `SUF_VENDOR_PERSIST` | `0x01=Save`, `0x02=Reset` | `0x01` solicita guardado (actualmente en RAM — `shortcut:` pendiente de sector NOR dedicado); `0x02` exige mágico `0x5253` (`"RS"`) para ejecutar `suf_settings_factory_reset()`. |
| `0xF7` | `SUF_VENDOR_REBOOT` | `1..3` | `1 = NORMAL`, `2 = SLOT_B_WIFI` (`SRC_GPR7 = 2`), `3 = SDP_RECOVERY` (`runBootloader(0xEB100000)`). |

---

## 6. Cadena de Audio (`TS3A227E` + `WM8904` + `SAI1`)

```text
Jack 3,5 mm ──► TS3A227E (LPI2C1 @ 0x3B, reg 0x0B, debounce 50 ms)
                   │  ├─ Estado jack: NONE / 3-pole / 4-pole
                   │  └─ Botones inline: Play/Pause, Vol+, Vol-
                   ▼
             audio_manager.c ──► WM8904 (LPI2C1 @ 0x1A, escala HP 0..63, mic mute por defecto)
                   │                ▲
                   ▼                │ I2S 48 kHz 16-bit (SAI1 @ 0x40384000)
             suf_usb_request_reenum │
                   │                ▼
                   └──► TinyUSB UAC2 (EP 0x02 OUT estéreo / EP 0x87 IN mono)
```

- **Privacidad por diseño:** `suf_audio_init()` fuerza el silenciado hardware del micrófono al arrancar cuando `mic_default_muted = 1` y `suf_audio_poll()` vuelve a silenciarlo ante cualquier desconexión o inserción nueva de jack.
- **Limitación actual (`shortcut:`):** en `firmware/usb/usb_device.c`, `tud_audio_tx_done_pre_load_cb()` envía tramas de silencio de 96 bytes hasta conectar un anillo DMA RX de `SAI1` validado sobre hardware real.

---

## 7. Seguridad del Wi-Fi Companion (`tools/wifi-companion/suf_wifi_guard.py`)

`WifiSecurityGuard` y `validate_config()` aplican 7 controles obligatorios (*fail-closed*) al envolver el receptor local `stadiacast` contra Gotham `316382`:

1. **Prohibición de `0.0.0.0` / IP pública:** `bind_ip` debe ser RFC1918, link-local o loopback y pertenecer a `allowed_cidr` (privada/link-local).
2. **DTLS `fail-closed` obligatorio:** `enforce_dtls_fingerprint` no puede desactivarse; `verify_dtls_fingerprint()` usa `hmac.compare_digest` y exige hashes ≥ 32 caracteres.
3. **Plano de control aislado:** `control_bind_ip` debe ser loopback (`127.0.0.1`) y todas las rutas sensibles (`/_status`, `/_input`, `/_events`, `/_rumble`, `/_audio`, `/_mic`, `/_start_game`, `/_shutdown`) exigen token Bearer efímero por sesión (≥ 24 caracteres).
4. **Micrófono silenciado por defecto:** `mic_enabled_by_default = True` lanza `SecurityPolicyError`; desmutear requiere token válido en `127.0.0.1` (`/_mic`).
5. **DNS sink restringido:** solo permite `googleapis.com` y `time.google.com` (`ALLOWED_DNS_REDIRECTS`).
6. **Sin capturas en claro por defecto:** `allow_cleartext_captures = False` genera `--no-capture` y emite advertencia explícita si se habilita.
7. **Clasificación separada de transporte:** el modo Wi-Fi opera aislado en Slot B (`SRC_GPR7 = 2`) sin mezclarse con perfiles USB/HID nativos.
