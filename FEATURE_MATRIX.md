# FEATURE_MATRIX — Matriz de Capacidades Técnicas

Inventario completo de funcionalidades del proyecto **SUF** (Firmware + Suite de Escritorio), indicando pista objetivo (*Target Track*) y estado verificado bajo la taxonomía de [GOAL.md](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/GOAL.md).

---

## 1. Firmware Core, Arranque y Memoria (`MIMXRT1061`)

| Característica | Pista / Fase | Estado Actual | Detalle Técnico Verificado |
|---|---|---|---|
| Arranque temporal RAM DTCM (`0x20000000`) vía `ROMC` | Fase 2 (Track RAM) | `UPSTREAM_VERIFIED` (base `stadia-ram-hello`) / `NOT_TESTED` (SUF) | Usa `nxp-sdp-overrun` sin `--permanent`; se borra al apagar con `PMIC_KILL`. |
| Arranque persistente XIP Flash NOR (`0x60040000` / `0x60840000`) | Fase 2 (Track XIP) | `NOT_TESTED` | Requiere `FIELD_RETURN` (o carga firmada); soporta `BuildInfo` (`0x747315A2`/`0x4786CD88`) y Slot A/B. |
| Particionado FlexRAM XIP (`384 KiB DTCM + 128 KiB ITCM`) | Fase 2 | `NOT_TESTED` | `IOMUXC_GPR_GPR17` (`0x400AC044`) = `0xFFAAAAAA` en arranque antes de usar TCM ampliado. |
| Colocación DMA USB1 en OCRAM no cacheado (`0x20200000`) | Fase 2 / 3 | `UPSTREAM_VERIFIED` / `NOT_TESTED` | Obligatorio porque la DMA de USB1 (`0x402E0000`) en RT1060 no puede acceder a DTCM. |
| Consola de diagnóstico USB CDC-ACM (`1FC9:0094`) | Fase 2 | `UPSTREAM_VERIFIED` / `NOT_TESTED` | Permite inspeccionar I2C, ADC, batería y estado BT sin JTAG/SWD. |
| Almacenamiento seguro de ajustes sin dañar `Factory KVS` | Fase 2 / 5 | `NOT_TESTED` | Respeta estrictamente `0x006000`–`0x03FFFF` (BEE Region 1) y usa región segura designada. |

---

## 2. Perfiles USB y Transporte (`TinyUSB` `dcd_ci_hs`)

| Característica | Pista / Fase | Estado Actual | Detalle Técnico Verificado |
|---|---|---|---|
| Perfil Stadia HID nativo (`18D1:9400`) | Fase 3 | `NOT_TESTED` | Report ID 3 (input), Report ID 4 (batería), Report ID 5 (rumble 5 B: `[0x05, s_lo, s_hi, w_lo, w_hi]`). |
| Perfil XInput USB driverless (`045E:02F0` / `045E:028E`) | Fase 3 | `NOT_TESTED` | `usbd_class_driver_t` propio (Apache-2.0 sin `libxsm3` LGPL) + BOS / MS OS 1.0 & 2.0 `XUSB10`. |
| Perfil Switch Pro USB (`057E:2009`) | Fase 3 | `NOT_TESTED` | Handshake `0x80`/`0x81`, ACK subcmd `0x01` (anti-panic `2162-0002`), SPI `0x6000–0x60AF`, MCU `0x21`. |
| Perfil DualShock 4 (`054C:09CC`) y PS3 (`054C:0268`) | Fase 3 | `NOT_TESTED` | Descriptores limpios `GP2040-CE` (MIT) / `joypad-os` (MIT/Apache-2.0); feature reports `0x02`/`0x12`/`0xA3`/`0xF2`. |
| Perfil HID Genérico / Multi-interfaz Linux & Android TV | Fase 3 | `NOT_TESTED` | Interfaces separadas por jugador (nunca multi-Report-ID en una interfaz) para evitar fusión en `hid-input`. |
| Frecuencia de sondeo USB 250 / 500 / 1000 Hz | Fase 3 | `UPSTREAM_VERIFIED` (`rinkehorb`) / `NOT_TESTED` | Ajuste dinámico de `bInterval` + `Stop/Start USB` (`~975–981 Hz` estacionario, mediana `1.000 ms`). |
| Mitigación hardware `ERR050101` (`MIMXRT1061` rev A0) | Fase 3 | `NOT_TESTED` | `CFG_TUSB_MIMXRT1XXX_ERRATA_ERR050101 = 1` + asignación del ISO IN en **`EP 0x87`**. |

---

## 3. Audio (`WM8904` + `TS3A227E` + `SAI1`)

| Característica | Pista / Fase | Estado Actual | Detalle Técnico Verificado |
|---|---|---|---|
| Detección automática jack 3,5 mm (`TS3A227E`, I2C `0x3B`) | Fase 3 | `NOT_TESTED` | Distingue sin jack / 3 polos (auriculares) / 4 polos (auriculares + micrófono). |
| Re-enumeración USB dinámica UAC1 / UAC2 | Fase 3 | `NOT_TESTED` | Expone UAC solo cuando hay jack conectado; evita secuestrar el audio de Windows sin auriculares. |
| Reproducción estéreo 48 kHz 16-bit por `SAI1` -> `WM8904` (`0x1A`) | Fase 3 | `NOT_TESTED` | EP ISO OUT (`EP 0x02`); `TUD_AUDIO10_*` / `TUD_AUDIO20_*` en TinyUSB. |
| Captura de micrófono 3,5 mm y micrófono MEMS interno por USB | Fase 3 / 5 | `NOT_TESTED` | EP ISO IN **`EP 0x87`** (por `ERR050101`); requiere validar encaminamiento en `WM8904`. |
| Audio inalámbrico sobre Bluetooth (`BCM43458F`) | — | `UNSUPPORTED` (BLE HOGP) | BLE 4.2 HOGP no transporta audio bidireccional estándar; audio por cable USB o Wi-Fi Opus. |
| Micrófono por voz BLE ATVV (Android TV / Google TV) | Fase 4 | `UPSTREAM_REPORTED` (`Stadia-CFW-Studio`) / `NOT_TESTED` | Flujo GATT ATVV sobre BLE para comando de voz en Android TV / Google TV. |

---

## 4. Bluetooth (`BCM43458F` vía `LPUART3`)

| Característica | Pista / Fase | Estado Actual | Detalle Técnico Verificado |
|---|---|---|---|
| Secuencia hardware de arranque `BCM43458F` + carga `.hcd` local | Fase 4 | `UPSTREAM_VERIFIED` (`stadia-controller-re`) / `NOT_TESTED` | `BT_REG_ON` (`GPIO3_20`) + CTS LOW 50 ms + 228 comandos HCI (`53.450 B`) extraídos localmente. |
| Bluetooth Classic Switch Pro (`057E:2009`) + Switch 2 | Fase 4 | `UPSTREAM_VERIFIED` (`stadia-controller-re`) / `NOT_TESTED` | SDP paginado (256 B macOS), `Auth=0x04`, Link Policy `0x0005`, eco MTU, HD Rumble `A2 10`/`01`. |
| BLE HOGP Xbox Series (`045E:0B13`) con vibración dual | Fase 4 | `UPSTREAM_REPORTED` / `NOT_TESTED` | Compatible Windows, iOS/iPadOS/tvOS, Android; botón `Capture -> Share`. |
| Modo compatibilidad BLE Samsung Tizen Smart TV | Fase 4 | `UPSTREAM_REPORTED` (`stadia-xbox-v4-mod`) / `NOT_TESTED` | `ADV_IND` MS `06 FF 06 00 03 00 80`, nombre `"Xbox Wireless Controller"`, DIS `"Microsoft"/"1914"`, `Write Without Response`. |
| BLE HOGP Stadia nativo (`18D1:9400`) con fix de vibración | Fase 4 | `UPSTREAM_REPORTED` / `NOT_TESTED` | Parche reporte `0x05` (`0x0A -> 0x0E` en stock); compatible con `hid-google-stadiaff.c`. |
| Persistencia de claves BT (`Link Keys` / LTK) y re-conexión | Fase 4 | `NOT_TESTED` | Almacenamiento persistente entre reinicios + reconexión rápida (`HCI_Create_Connection` / `Assistant` re-pair). |

---

## 5. Wi-Fi y Companion Local (`USDHC1` + `tools/wifi-companion`)

| Característica | Pista / Fase | Estado Actual | Detalle Técnico Verificado |
|---|---|---|---|
| Aprovisionamiento Wi-Fi BLE (`0xFE2C` / `0xFEA0` / RSA-2048) | Fase 6 | `UPSTREAM_VERIFIED` (`stadiacast`) / `NOT_TESTED` | Soporte 2,4 GHz y 5 GHz WPA2-AES (sin PMF ni WPA3). |
| Receptor local compatible Gotham (`DNS`, `SNTP`, `HTTPS`, `DTLS+SRTP`) | Fase 6 | `UPSTREAM_VERIFIED` (`stadiacast`) / `NOT_TESTED` | Bloqueo TLS de `play.googleapis.com` (evita apagado Clearcut a los 6–9 s); juego a 125–250 Hz y watchdog rumble < 5 s. |
| Audio auricular y micrófono integrado Opus 48 kHz por Wi-Fi | Fase 6 | `UPSTREAM_VERIFIED` (`stadiacast`) / `NOT_TESTED` | SRTP en tupla media UDP (PT 111, slots 20 ms); nunca sobre `0x66` `raw_dtls`. |
| Endurecimiento de seguridad del Companion Wi-Fi | Fase 6 | `NOT_TESTED` | Corregir fallos de `stadiacast`: no bindear `0.0.0.0` abierto por defecto, exigir verificación DTLS fingerprint, autenticar API local. |
| Driver SDIO `USDHC1` en firmware bare-metal SUF | Fase 6 (Opcional/Avanzado) | `NOT_TESTED` | Sujeto a disponibilidad limpia de blob WLAN `BCM43458F` extraído localmente por el usuario. |

---

## 6. Entrada Avanzada, Háptica, Energía, LED y Modo Tándem

| Característica | Pista / Fase | Estado Actual | Detalle Técnico Verificado |
|---|---|---|---|
| Lectura de 17 botones digitales activos en LOW + pull-ups (`0xF0B0`) | Fase 2 / 5 | `UPSTREAM_VERIFIED` / `NOT_TESTED` | `L3/R3`, `A/B/X/Y`, `Stadia/Options/Menu/Assistant/Capture`, D-Pad, `L1/R1`. |
| Sticks ADC1 y gatillos Hall (`GPIO2_10 = 0` obligatorio) | Fase 2 / 5 | `UPSTREAM_VERIFIED` / `NOT_TESTED` | Rango útil Hall `~1734..578` con `GPIO2_10 = 0` (si queda en Hi-Z/HIGH cae a `~330`). |
| Geometría de sticks (eliminación salto ~15 cuentas): `circle`, `square`, `ikun` | Fase 5 | `UPSTREAM_VERIFIED` (`Lodolala` / `rinkehorb`) / `NOT_TESTED` | Zonas muertas centro/borde configurables y curvas de sensibilidad. |
| Modo Francotirador / Precisión + mapeo `Assistant`/`Capture` (`L3/R3`, etc.) | Fase 5 | `UPSTREAM_REPORTED` (`v4-mod` / `Lodolala`) / `NOT_TESTED` | Reducción dinámica de deflexión del stick derecho al sostener `Assistant` y perfiles remapeables. |
| Háptica dual `FlexPWM4` (30 kHz + `XBARA1` + sin tocar `DISMAP1`) | Fase 2 / 5 | `UPSTREAM_VERIFIED` / `NOT_TESTED` | Motor izquierdo pesado (`PWMA02`) + derecho ligero (`PWMA03`) con habilitación activa en LOW (`GPIO2_16`/`17`). |
| Gestión energética: `BQ2742X`, `BQ25601`, `STOP` (~15 mA), `PMIC_KILL` | Fase 2 / 5 | `UPSTREAM_VERIFIED` / `NOT_TESTED` | Wake pulse `GPIO_B1_12` para `BQ2742X`; despertar por botón `Stadia` (IRQ 82); apagado por `GPIO4_03`/`GPIO4_02`. |
| Anillo LED `LP5562` (Blanco / Naranja / Rojo — **sin canal B**) | Fase 5 | `UPSTREAM_VERIFIED` / `NOT_TESTED` | `0x0E` Blanco, `0x03` Naranja/Ámbar, `0x04` Rojo (`0x02` Azul sin cablear); modos fijo, reactivo, nocturno y apagado. |
| Modo Tándem (mando auxiliar / passthrough cooperativo) | Fase 5 | `NOT_TESTED` | Diseño de entrada combinada / puente segundo jugador en firmware o companion sin interferir con modo principal. |

---

## 7. Suite de Escritorio: Flasher, Builder, Configurator y Diagnostics

| Característica | Pista / Fase | Estado Actual | Detalle Técnico Verificado |
|---|---|---|---|
| Soporte nativo macOS Apple Silicon (`aarch64-apple-darwin`) + Win + Linux | Fase 7 | `NOT_TESTED` | Rust (`suf-core`) + Tauri 2 + React/Tailwind (ninguna herramienta previa soporta macOS Apple Silicon). |
| Pre-validación de seguridad (serie `91`–`94`, `HAB 0x0505`, slot inactivo) | Fase 7 | `NOT_TESTED` | Captura serie en `18D1:9400` antes de SDP; impide sobrescribir el único slot sano o entrar a flashloader antes de `FIELD_RETURN`. |
| Desbloqueo HAB (`ROMC` temporal y `--permanent` `FIELD_RETURN`) aislado | Fase 7 | `NOT_TESTED` | Invoca `nxp-sdp-overrun` (`GPL-3.0-only`) como subproceso externo; requiere confirmar texto `"REOPEN"` para eFuse. |
| Respaldo NOR cancelable (`flashReadFast32()`, ~10–20 min/MB) y borrado parcial | Fase 7 | `NOT_TESTED` | `8` transacciones USB/word en `flashReadFast32()` vs `16` en `flashRead32()`; borra parciales si se cancela. |
| Recuperación de emergencia de un clic a Slot B (`SRC_GPR7 = 2`) | Fase 7 | `NOT_TESTED` | Escribe `0x400F8038 = 2` y reinicia hacia `Application Slot B`. |
| Parcheo dinámico de nombres USB/BLE y constructor de perfiles | Fase 7 | `NOT_TESTED` | Configura nombre BLE/USB, zonas muertas, tasas, mapeos y verifica SHA-256 antes de flashear. |
| `SUF Configurator` & `Diagnostics` (`RateProbe` Hz/jitter/drops) | Fase 7 | `NOT_TESTED` | Inspector de reportes HID, curvas, prueba de motores, lectura de batería y medición de latencia/tasa real. |
