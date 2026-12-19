# FEATURE_MATRIX — Matriz de Capacidades Técnicas

Inventario completo de funcionalidades del proyecto **SUF** (Firmware + Suite de Escritorio), indicando pista objetivo (*Target Track*) y estado verificado bajo la taxonomía de [GOAL.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/GOAL.md).

---

## 1. Firmware Core, Arranque y Memoria (`MIMXRT1061`)

| Característica | Pista / Fase | Estado Actual | Detalle Técnico Verificado |
|---|---|---|---|
| Arranque temporal RAM DTCM (`0x20000000`) vía `ROMC` | Fase 2 (Track RAM) | `PASS_AUTOMATED` (`suf-ram.bin` 27.792 B) / `BLOCKED` (`B-001` HW) | Unsigned IVT `0xD1002041 @ +0x400`, entry `0x20003A45`; se borra al apagar con `PMIC_KILL`. |
| Arranque persistente XIP Flash NOR (`0x60040000` / `0x60840000`) | Fase 2 (Track XIP) | `PASS_AUTOMATED` (`suf-xip.bin` 28.816 B) / `BLOCKED` (`B-001` HW) | IVT `@ +0x0`, `BuildInfo` `0x747315A2..0x4786CD88 @ +0x400`, `target_hint = "SUF-0.1.0-rt1061-xip"`. |
| Particionado FlexRAM XIP (`384 KiB DTCM + 128 KiB ITCM`) | Fase 2 | `EXPERIMENTAL` (`RT_IOMUXC_GPR_GPR17` definido) | Linker actual `suf_xip.ld` usa 128 KiB DTCM + 128 KiB OCRAM hasta validar reconfiguración `0xFFAAAAAA` en silicio. |
| Colocación DMA USB1 en OCRAM no cacheado (`0x20200000`) | Fase 2 / 3 | `PASS_AUTOMATED` (`.ocram_dma` `3.584 B`) | `tusb_config.h` fija `CFG_TUSB_MEM_SECTION` en `.ocram_dma` e inicializa a 0 en `Reset_Handler`. |
| Consola de diagnóstico USB / Canal Vendor HID (`0xF0–0xF7`) | Fase 2 / 7 | `PASS_AUTOMATED` (`profile_suf_vendor.c` + `protocol.py`) | Canal HID 64 B (ITF 1) para telemetría, perfiles, calibración, háptica y reinicio; CDC-ACM desactivado (`CFG_TUD_CDC=0`). |
| Almacenamiento seguro de ajustes sin dañar `Factory KVS` | Fase 2 / 5 | `EXPERIMENTAL` (`shortcut:` en `main.c`) | Serialización `196 B` + CRC-32 verificada en C; `SUF_VENDOR_PERSIST` guarda en RAM hasta asignar sector NOR en HW. |

---

## 2. Perfiles USB y Transporte (`TinyUSB` `dcd_ci_hs`)

| Característica | Pista / Fase | Estado Actual | Detalle Técnico Verificado |
|---|---|---|---|
| Perfil Stadia HID nativo (`18D1:9400`) | Fase 3 | `PASS_AUTOMATED` (C tests + ARM build) / `BLOCKED` (`B-001`) | Report ID 3 (input 10 B), Report ID 4 (batería), Report ID 5 (`hid-google-stadiaff` rumble 5 B). |
| Perfil XInput USB driverless (`045E:02F0`) | Fase 3 | `PASS_AUTOMATED` (`tud_xinput.c` + MS OS 1.0/2.0) | `usbd_class_driver_t` MIT propio (sin `libxsm3` LGPL) + descriptor 16 B + BOS / `XUSB10`. |
| Perfil Switch Pro USB (`057E:2009`) | Fase 3 | `PASS_AUTOMATED` (`profile_switch_pro.c`) | Handshake `0x80`/`0x81`, ACK subcmd `0x01`/`0x02`/`0x10`/`0x21`, SPI virtual y CRC-8. |
| Perfil DualShock 4 (`054C:09CC`) | Fase 3 | `PASS_AUTOMATED` (`profile_ds4.c`) | Descriptores limpios MIT; feature reports `0x02`/`0x12`/`0xA3`/`0xF2`. |
| Perfil Universal HID (`1209:945F`) | Fase 3 | `PASS_AUTOMATED` (`profile_universal_hid.c`) | Report ID 1 (17 botones, hat, 4 ejes u8, 2 gatillos u16, estado) + Report ID 2 (rumble). |
| Frecuencia de sondeo USB 250 / 500 / 1000 Hz | Fase 3 | `PASS_AUTOMATED` (`bInterval` 4/2/1 + `RateProbe`) | Reconfiguración dinámica con `suf_usb_request_reenum()`; medición real pendiente `B-001`. |
| Mitigación hardware `ERR050101` (`MIMXRT1061` rev A0) | Fase 3 | `PASS_AUTOMATED` (`tusb_config.h` + `usb_descriptors.c`) | `OPT_MCU_MIMXRT1XXX` en TinyUSB `0.17.0` + ISO IN fijado en **`EP 0x87`**. |

---

## 3. Audio (`WM8904` + `TS3A227E` + `SAI1`)

| Característica | Pista / Fase | Estado Actual | Detalle Técnico Verificado |
|---|---|---|---|
| Detección automática jack 3,5 mm (`TS3A227E`, I2C `0x3B`) | Fase 3 | `PASS_AUTOMATED` (`ts3a227e.c`, debounce 50 ms) | Distingue sin jack / 3 polos / 4 polos + botones inline; validación física pendiente `B-001`. |
| Re-enumeración USB dinámica UAC2 | Fase 3 | `PASS_AUTOMATED` (`usb_descriptors.c`, 234 B) | TinyUSB `0.17.0` exige UAC2 (`bInterfaceProtocol=0x20`); oculta interfaces si no hay jack. |
| Reproducción estéreo 48 kHz 16-bit por `SAI1` -> `WM8904` (`0x1A`) | Fase 3 | `EXPERIMENTAL` (`hal_sai1_init_48k_16bit` + `wm8904.c`) | EP ISO OUT (`EP 0x02`) + control volumen/mute I2C `PASS_AUTOMATED`; audio I2S real pendiente `B-001`. |
| Captura de micrófono 3,5 mm por USB (`EP 0x87`) | Fase 3 / 5 | `EXPERIMENTAL` (`shortcut:` en `usb_device.c`) | `tud_audio_tx_done_pre_load_cb` transmite silencio (96 B) hasta verificar anillo DMA RX `SAI1` en hardware. |
| Audio inalámbrico sobre Bluetooth (`BCM43458F`) | — | `UNSUPPORTED` (BLE HOGP) | BLE 4.2 HOGP no transporta audio bidireccional estándar; audio por cable USB o Wi-Fi Opus. |
| Micrófono por voz BLE ATVV (Android TV / Google TV) | Fase 4 | `NOT_TESTED` | Flujo GATT ATVV pendiente de integración tras validar BLE base en hardware (`B-001`). |

---

## 4. Bluetooth (`BCM43458F` vía `LPUART3`)

| Característica | Pista / Fase | Estado Actual | Detalle Técnico Verificado |
|---|---|---|---|
| Secuencia hardware de arranque `BCM43458F` + carga `.hcd` local | Fase 4 | `PASS_AUTOMATED` (`extract_hcd.py` + `bt_protocol.c`) / `BLOCKED` (`B-001`) | `hal_bt_reset_with_cts_strap()` + iterador `0xFC2E/0xFC4C/0xFC4E` + enlace débil `suf_bcm43458f_hcd`. |
| Bluetooth Classic Switch Pro (`057E:2009`) + Switch 2 | Fase 4 | `PASS_AUTOMATED` (SDP + Link Policy) / `BLOCKED` (`B-001`) | SDP paginado (`ContinuationState`), Link Policy `0x080F = 0x0005`, `Auth=0x04`. |
| BLE HOGP Xbox Series (`045E:0B13`) con vibración dual | Fase 4 | `PASS_AUTOMATED` (builders ADV/GATT) / `BLOCKED` (`B-001`) | Builders GATT `0x2A4C`/`0x2A4E` y `ADV_IND` verificados en `bt_protocol.c`; radio real pendiente HW. |
| Modo compatibilidad BLE Samsung Tizen Smart TV | Fase 4 | `PASS_AUTOMATED` (builders ADV/SCAN_RSP) / `BLOCKED` (`B-001`) | `suf_bt_build_xbox_ble_adv()`, `suf_bt_build_xbox_ble_scan_rsp()`, DIS `"Microsoft"`/`"1914"`, `Write Without Response`. |
| BLE HOGP Stadia nativo (`18D1:9400`) con fix de vibración | Fase 4 | `UPSTREAM_REPORTED` / `NOT_TESTED` | Parche `patch-stock` (`bruce_pvt` `0xCB28C`) `PASS_AUTOMATED`; BLE Stadia en firmware SUF pendiente HW. |
| Persistencia de claves BT (`Link Keys` / LTK) y re-conexión | Fase 4 | `EXPERIMENTAL` (`suf_bt_slot_save/switch` en `bt_protocol.c`) | 4 slots de host verificados en RAM; persistencia NOR pendiente con `SUF_VENDOR_PERSIST`. |

---

## 5. Wi-Fi y Companion Local (`USDHC1` + `tools/wifi-companion`)

| Característica | Pista / Fase | Estado Actual | Detalle Técnico Verificado |
|---|---|---|---|
| Aprovisionamiento Wi-Fi BLE (`0xFE2C` / `0xFEA0` / RSA-2048) | Fase 6 | `UPSTREAM_VERIFIED` (`stadiacast`) / `BLOCKED` (`B-001`) | Gestionado por Slot B Gotham `316382` tras handoff `SRC_GPR7 = 2`. |
| Parcheo local `gotham_316382` + handoff `SRC_GPR7 = 2` | Fase 6 | `PASS_AUTOMATED` (`stock_patcher.py` + `wifi_manager.c`) | Verifica SHA-256 original, aplica polling 1000 Hz/`YetiGamePollMs`/`support_no_bat`, valida Slot B no vacío. |
| Endurecimiento de seguridad del Companion Wi-Fi | Fase 6 | `PASS_AUTOMATED` (`suf_wifi_guard.py`) | Bloquea `0.0.0.0`, exige DTLS fail-closed, auth Bearer loopback (`/_status`, `/_rumble`, `/_audio`, `/_mic`), mic mute por defecto y DNS allowlist. |
| Driver SDIO `USDHC1` en firmware bare-metal SUF | Fase 6 (Opcional) | `NOT_TESTED` | Diferido por requerir blob WLAN propietario de `BCM43458F`; cubierto vía Slot B Gotham. |

---

## 6. Entrada Avanzada, Háptica, Energía, LED y Modo Tándem

| Característica | Pista / Fase | Estado Actual | Detalle Técnico Verificado |
|---|---|---|---|
| Lectura de 17 botones digitales activos en LOW + pull-ups (`0xF0B0`) | Fase 2 / 5 | `PASS_AUTOMATED` (`hal_rt1061.c` + `input_pipeline.c`) | Remapeo de 17 botones + acciones corta/larga en `Assistant`/`Capture`. |
| Sticks ADC1 y gatillos Hall (`GPIO2_10 = 0` obligatorio) | Fase 2 / 5 | `PASS_AUTOMATED` (`hal_adc_init` + `input_pipeline.c`) | `GPIO2_10 = 0` en `hal_rt1061.c`; lectura real en hardware pendiente `B-001`. |
| Geometría de sticks y curvas: `NONE`, `CIRCULAR`, `RADIAL`, `SQUARE_IKUN` | Fase 5 | `PASS_AUTOMATED` (`test_suf_firmware.c`) | Zonas muertas configurables, curvas `LINEAR/EXPO/S_CURVE/AGGRESSIVE` y calibración centro/halfspan. |
| Modo Francotirador / Precisión + mapeo `Assistant`/`Capture` | Fase 5 | `PASS_AUTOMATED` (`input_pipeline.c`) | Escala `10..100%` (defecto 50%) y acciones especiales `MIC_MUTE`, `LED_CYCLE`, `PROFILE_CYCLE`, `VOL_UP/DOWN`, `PRECISION`. |
| Háptica dual `FlexPWM4` (30 kHz + `XBARA1` + sin tocar `DISMAP1`) | Fase 2 / 5 | `PASS_AUTOMATED` (`hal_rt1061.c` + `haptics.c`) | Perfiles `LINEAR/SOFT/STRONG`, watchdog de seguridad, HD Rumble -> ERM y habilitación activa LOW (`GPIO2_16`/`17`). |
| Gestión energética: `BQ2742X`, `BQ25601`, `STOP`, `PMIC_KILL` | Fase 2 / 5 | `PASS_AUTOMATED` (`power.c` + `hal_rt1061.c`) / `BLOCKED` (`B-001` consumo) | Wake pulse `GPIO_B1_12`, despertar `Stadia` IRQ 82, `PMIC_KILL` (`GPIO4_03/02`), auto-sleep 0..120 min. |
| Anillo LED `LP5562` (Blanco / Naranja / Rojo — **sin canal B**) | Fase 5 | `PASS_AUTOMATED` (`suf_led_mix` + `suf_lp5562_apply`) | Modos `SOLID`, `REACTIVE`, `NIGHT`, `OFF` y brillo `0..100%` sin usar canal B. |
| Modo Tándem (mando auxiliar / entrada combinada) | Fase 5 | `PASS_AUTOMATED` (`suf_input_merge_tandem` en C) | Fusión cooperativa de botones, ejes y gatillos verificada en `test_suf_firmware.c`. |

---

## 7. Suite de Escritorio: Flasher, Builder, Configurator y Diagnostics

| Característica | Pista / Fase | Estado Actual | Detalle Técnico Verificado |
|---|---|---|---|
| Soporte nativo macOS Apple Silicon (`arm64`) + Linux + Win | Fase 7 | `PASS_AUTOMATED` (`SUF Studio` + `suf-cli` + `launch_macos.sh`) | FastAPI `127.0.0.1:8765` + Web UI ES/EN + `hidapi`/`pyusb` + `--mock`; validación USB física `B-001`. |
| Pre-validación de seguridad (serie `91`–`94`, `HAB 0x0505`, slot inactivo) | Fase 7 | `PASS_AUTOMATED` (`tools/flasher/safety.py`) | Bloqueo estricto `91`–`94`, chequeo slot opuesto no vacío, protección FCB/BEE/Factory KVS y log JSONL. |
| Desbloqueo HAB (`ROMC` temporal y `--permanent` `FIELD_RETURN`) aislado | Fase 7 | `PASS_AUTOMATED` (`tools/flasher/unlock.py`) | Invoca `nxp-sdp-overrun` (`GPL-3.0-only`) como subproceso externo; exige `"REOPEN"` y omite si HAB ya es `OPEN`. |
| Respaldo NOR cancelable (`flashReadFast32()`) y borrado parcial | Fase 7 | `PASS_AUTOMATED` (`tools/flasher/backup.py`) | Lectura 32-bit optimizada + generación `.manifest.json` SHA-256; borra `.bin` parcial al cancelar. |
| Recuperación de emergencia de un clic a Slot B (`SRC_GPR7 = 2`) | Fase 7 | `PASS_AUTOMATED` (`suf-cli recover-slot-b` + `SUF Studio`) | Escribe `0x400F8038 = 2` y reinicia hacia `Application Slot B`. |
| Inspector de imagen, `extract-hcd`, `patch-stock` y empaquetado | Fase 7 | `PASS_AUTOMATED` (`tools/firmware-builder/`) | Inspección IVT/`BuildInfo`, verificación SHA-256, `hygiene_check.py` (0 blobs) y `package_release.py`. |
| `SUF Configurator` & `Diagnostics` (`RateProbe` Hz/jitter/drops + `SelfCheck`) | Fase 7 | `PASS_AUTOMATED` (`protocol.py`, `rate_probe.py`, `selfcheck.py`) | Protocolo binario `0xF0–0xF7` verificado byte-a-byte, exportación/importación JSON, pruebas L/R y auditoría Wi-Fi. |
