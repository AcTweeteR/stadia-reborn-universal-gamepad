# Legal Notices, Attributions & Non-Redistribution Policy / Avisos Legales, Atribuciones y Política de No Redistribución (`NOTICE.md`)

🌐 **Languages / Idiomas:** **[🇬🇧 English](#english)** · **[🇪🇸 Español](#español)**

---

<a id="english"></a>

## 🇬🇧 Legal Notices, Attributions & Non-Redistribution Policy

This project (**Stadia Universal Firmware — SUF**) is distributed under the **MIT License** ([LICENSE](./LICENSE)) for all original code and Zone 1 / Zone 2 components. Below are the SPDX attributions for third-party permissive components integrated or adapted through `0.5.0-alpha`, strict process boundaries, and our non-redistribution policy for proprietary binaries.

### 1. Non-Redistribution Notice for Proprietary Firmware (Google / Broadcom)

**SUF DOES NOT bundle, distribute, or host proprietary Google LLC or Broadcom binaries in this repository or its releases.** This includes, without limitation:

- Signed Google production or engineering images: `bruce_pvt_a_prod_signed.bin`, `bruce_dvt_a_stage_signed.bin`, `bruce_dvt_a_dev_signed.bin`, and any `gotham` OTA file (e.g., `ota.316382...bin`, `ota.282115...bin`, `ota.235551...bin`, `ota.169429...bin`).
- Proprietary loaders and FCB descriptors extracted or distributed by Google: `restricted_ivt_flashloader.bin`, `flashloader_fcb_w25q128jw.bin`, `flashloader_fcb_get_vendor_id.bin`.
- Broadcom `BCM43458F` wireless patchram firmware (`.hcd`, `53,450` bytes, 228 vendor-specific HCI commands) contained in the signed CSF section of `bruce`/`gotham`.
- Google Trust Services certificates or private keys (e.g., `identity.bin` / `privkey.pem`).

Any **Track 2** or local extraction workflow (e.g., `extract_hcd.py`, `RATE-B`, or local `Gotham 316382` Slot B patching) requires the **end user to locally supply** their own files downloaded or dumped from their own physical controller. Directories `backups/`, `dumps/`, `third_party/stock_blobs/`, and `firmware/bluetooth/bcm43458f_hcd.h` are git-ignored and audited by `tools/firmware-builder/hygiene_check.py`.

### 2. Specific Attributions for Integrated or Adapted Third-Party MIT Code

#### 2.1 `jkfran/stadiacast` (`0.4.0-alpha` & `0.5.0-alpha`)
- **Copyright (c) 2026 Francisco Jimenez Cabrera and the Stadiacast contributors** — Full **MIT** license text in [`tools/wifi-companion/STADIACAST-LICENSE.txt`](tools/wifi-companion/STADIACAST-LICENSE.txt).
- **Scope in `0.4.0-alpha`:** `cast_wire.py` and `cast_gamepad.py` in `tools/wifi-companion/` reproduce `src/stadiacast/rtc/wire.py` and `src/stadiacast/gamepad.py` from [`jkfran/stadiacast` @ `8bca563f90cd72161b38940e329474ed4eceba7c`](https://github.com/jkfran/stadiacast/tree/8bca563f90cd72161b38940e329474ed4eceba7c), excluding Google schemas identified by its `NOTICE`.
- **Scope in `0.5.0-alpha`:** The optional virtual gamepad bridge in `tools/wifi-companion/` adapts modules under the same MIT license from [`src/stadiacast`](https://github.com/jkfran/stadiacast/tree/8bca563f90cd72161b38940e329474ed4eceba7c/src/stadiacast): imports were adjusted for `errors.py`, `ojd_gamepad.py`, and `uinput_gamepad.py`, and the XInput mapping table and Windows adapter helpers were extracted from `virtual_gamepad.py` (prefixed locally with `cast_`). `OpenJoystickDriver`, `ViGEmBus`, and `vgamepad` are not distributed.

#### 2.2 `gomezluisj/stadia-controller-re`
- **Copyright (c) 2026 Luis Gomez Arraga** — **MIT** License.
- MIT code from [`gomezluisj/stadia-controller-re` @ `94a19710032d820ab80d636a974c0f32e98e25d9`](https://github.com/gomezluisj/stadia-controller-re) was integrated and adapted for the `i.MX RT1061` HAL, DTCM boot, Classic Bluetooth Switch Pro stack, `STOP` sleep mode, and local analysis tools. See file-by-file details in [`UPSTREAM_INTEGRATION_REPORT.md`](UPSTREAM_INTEGRATION_REPORT.md).

#### 2.3 `hathach/tinyusb` (`0.17.0`)
- **Copyright (c) 2018-2024 Ha Thach (tinyusb.org) & Contributors** — **MIT** License in [`third_party/tinyusb/LICENSE`](third_party/tinyusb/LICENSE).
- Includes a documented local MIT fix in `third_party/tinyusb/src/class/audio/audio_device.c` (interface lookup by current interface descriptor, length validation, and linear RX notification; see [`VALIDACION_LOCAL.md`](VALIDACION_LOCAL.md)).

#### 2.4 Datasheets & Register / Interoperability References (`0.4.0-alpha` & `0.5.0-alpha`)
- Design checks and register simulations were cross-checked against the [Cirrus Logic WM8904 datasheet](https://www.cirrus.com/docs/ds/wm8904-datasheet.pdf), the [Texas Instruments TS3A227E datasheet](https://www.ti.com/lit/ds/symlink/ts3a227e.pdf), NXP MCUXpresso SDK TRNG/peripheral register definitions (revision `8a289764d763ad06e0c3a05c885644ed98b970af`, SDK files remain outside the package), and the [public Stadia USB descriptor capture](https://gist.github.com/Sainan/afe4a560b1b3b2fedf7d920a7e39dd19) published by **Sainan** (Report ID 3 usage order serves as an interoperability reference; no certification of USB identifiers is implied).

### 3. General Table of Acknowledged MIT / Apache-2.0 Compatible Projects

| Project / Component | Author / Maintainer | SPDX License | Scope in SUF |
|---|---|---|---|
| `gomezluisj/stadia-controller-re` | Luis Gomez Arraga (2026) | `MIT` | Hardware HAL (`i.MX RT1061`), pinout/I2C/FlexPWM4/ADC/GPIO map, DTCM boot (`stadia-ram-hello`), Classic BT Switch Pro (`bt_hid.h`), `STOP` mode & local tools (`extract_hcd.py`, `ivt_csf_inspect.py`, `kvs_parse.py`). |
| `hathach/tinyusb` | Ha Thach & TinyUSB Contributors | `MIT` | `third_party/tinyusb/`: USB Device stack (`dcd_ci_hs.c` for `MIMXRT1061`, HID, UAC2 `TUD_AUDIO20_*`, `usbd_app_driver_get_cb()`, and `ERR050101` mitigation). |
| `jkfran/stadiacast` | Francisco Jimenez Cabrera & Contributors (2026) | `MIT` | `cast_*.py` virtual gamepad bridge adapters in `tools/wifi-companion/` & Gotham local Wi-Fi protocol spec (DTLS/SRTP, Opus audio, BLE `0xFE2C`/`0xFEA0` provisioning) hardened per ADR-005. |
| `GaryOderNichts/StadiaController` | GaryOderNichts (2023) | `MIT` | `stadiatool` protocol specification and logic (`NXP SDP 1FC9:0135`, flashloader `15A2:0073`, FlexSPI `0x402A8000` reads, `fcb_parser`). |
| `OpenStickCommunity/GP2040-CE` | OpenStickCommunity | `MIT` | USB descriptor references (`XInputDescriptors.h`, `SwitchProDescriptors.h`, `SwitchDescriptors.h`, `PS4Descriptors.h`, `HIDDescriptors.h`). Explicitly excludes `headers/drivers/shared/xsm3/`. |
| `joypad-ai/joypad-os` | Joypad-OS Contributors | `Apache-2.0` / `MIT` | `tud_xinput.c` and descriptor references (`xinput_descriptors.h`, `switch_descriptors.h`, `ps4_descriptors.h`, `hid_descriptors.h`). **Mandatory exclusion:** `lib/libxsm3/xsm3.h` (`LGPL-2.1`) is not used. |
| `rinkehorb/stadia-rate-firmware` | rinkehorb (2026) | `MIT` (`rate-firmware/`, `tools/`) / `CC-BY-4.0` (`docs/`) | 250/500/1000 Hz USB polling rate logic and deadzone geometries (`stadia_dz.c` modes `none/A/B/C`). Excludes `.bin` files in `dist/`. |
| `kleinerluki/stadia-xbox-v4-mod` | kleinerluki (2026) | `MIT` | BLE advertising/GATT reference for Samsung Tizen / Xbox (`ADV_IND`, `SCAN_RSP`, GAP/DIS/GATT) and reactive LED / Sniper mode logic. |
| `Lodolala/Stadia-Flasher` | YUYEYU1412 / Lodolala (2026) | `MIT` (own UI/server code) | Pre-flash UX safety patterns (early DVT `91`–`94` block, inactive slot check, discarding incomplete backups, Slot B recovery). Excludes bundled GPL tools. |
| `nobodon1956/StadiaRemote` | Stadia WiFi Kit contributors (2026) | `MIT` (own scripts & `build_316382_custom.py`) | Local patching recipe for OTA `316382` in Slot B (Track 2 local-only). Excludes `VB-CABLE`, Google binaries, and GPL-3.0 `sdp_win/`. |
| `JaimeDelgadoNaya/stadia-controller-research` | JaimeDelgadoNaya (2026) | `MIT` | Verified boot architecture documentation, `SRC_GPR7` (`0x400F8038`), `hab_rvt` (`0x00200300`), and protocol analysis. |
| `Eiza-1/stadia-pad-companion` | Eiza-1 (2026) | `MIT` | Modular core (`pad-core`) / UI separation reference. |
| `jfedor2/portable-gamepad-firmware` & `blue-wire-bridge` | jfedor2 (2026) | `MIT` | Compact HID/XUSB report structs and `usb_vbus_mcux_ehci.c` reference. |
| `BjornBrorsson/Stadia_Pico_PS5` | BjornBrorsson (2026) | `MIT` | BLE/USB input mapping reference. |
| `imcmurray/stadiaController` | imcmurray (2026) | `MIT` | Web HID/BLE report inspector reference. |

### 4. Process-Isolated External Tools (`GPL-3.0-only`)

- **`tchebb/nxp-sdp-overrun`** (`https://codeberg.org/tchebb/nxp-sdp-overrun`) — Copyright 2026 Thomas Hebb — **`GPL-3.0-only`**.
  - **SUF Policy (ADR-002):** This repository **DOES NOT** bundle, link, or import in-process the source code or shellcode/payload of `nxp-sdp-overrun` (`third_party/nxp-sdp-overrun/` is git-ignored).
  - When in a future authorized hardware phase a user with an `SP Blank` / `SE Blank` (closed HAB) unit requires temporary `ROMC` or permanent `FIELD_RETURN` unlock, `SUF Studio` / `suf-cli` invokes a user-installed `nxp-sdp-overrun` executable/script **as an independent external subprocess** via its standard CLI, preserving a strict license boundary between the MIT core and the GPL-3.0-only tool.

### 5. Non-Incorporated Reference Sources (Restrictive, Copyleft, or Unlicensed)

No code from the following projects is copied or incorporated into SUF (only public protocol facts or interoperability findings are cited in technical documentation):

- **Non-Commercial / Restricted Use:** `wxl0055/stadia-xbox-controller-firmware` (`LICENSE-v2.3` Non-Commercial for `v2.3-final.bin`), `wxl0055/stadia-xbox-flasher`, `ricardoquesada/bluepad32` (coupled with BlueKitchen BTstack commercial restriction).
- **Copyleft (`GPL-2.0` / `GPL-3.0` / `LGPL-2.1`) excluded from MIT firmware/app:** Linux `drivers/hid/hid-google-stadiaff.c` (`GPL-2.0-or-later`, wire format reference for HID Report ID `5` only), `KetsuMonda/Stadia-CFW-Studio`, `aisk/WinStadia`, `minysito/StadiaLink`, `szninjacat/StadiaLink-Rev`, `4c304af/StadiaToolBox`, `wxl0055/stadia-fuse-tool`, `nihong2077/stadia-hab-unlock`, `Scalee/stadia-dongle`, `danzig666/stadia-dongle-esp`, `jazz-zzzz/stadia-dongle-esp`, `preciziei/stadia-dongle-esp-atoms3u`, and `libxsm3` (`LGPL-2.1`).
- **No `LICENSE` file (*All Rights Reserved* by default):** `erikb-lab/stadiacast-esp32`, `TommyLiu06/Stadia-Xbox-Firmware`, `Lodolala/Stadia-Xbox-Firmware`, `YUYEYU1412/Stadia-Xbox-Firmware`, `luannanxian/stadia-v23-recovered`, `ccdyx-001/stadia-hub`, `ChristopherKlay/stadiacontroller`, `hazrpg/stadia-flasher`, `Scyne/stadiaRawBtFw`, `4c304af/stadia-controller-reverse-engineering`.

---

<a id="español"></a>

## 🇪🇸 Avisos Legales, Atribuciones y Política de No Redistribución

Este proyecto (**Stadia Universal Firmware — SUF**) se distribuye bajo la licencia **MIT** ([LICENSE](./LICENSE)) para todo su código original y componentes de Zona 1 y Zona 2. A continuación se detallan las atribuciones SPDX de terceros incorporados o adaptados hasta `0.5.0-alpha`, los límites estrictos de proceso y la política de no redistribución de binarios propietarios.

### 1. Aviso de No Redistribución de Firmware Propietario (Google / Broadcom)

**SUF NO incluye, distribuye ni aloja en este repositorio ni en sus releases binarios propietarios de Google LLC ni de Broadcom.** Esto incluye, de forma enunciativa y no limitativa:

- Imágenes firmadas de producción o ingeniería de Google: `bruce_pvt_a_prod_signed.bin`, `bruce_dvt_a_stage_signed.bin`, `bruce_dvt_a_dev_signed.bin`, y cualquier archivo OTA `gotham` (por ejemplo, `ota.316382...bin`, `ota.282115...bin`, `ota.235551...bin`, `ota.169429...bin`).
- Loaders y descriptores FCB propietarios extraídos o distribuidos por Google: `restricted_ivt_flashloader.bin`, `flashloader_fcb_w25q128jw.bin`, `flashloader_fcb_get_vendor_id.bin`.
- Firmware inalámbrico Broadcom `BCM43458F` patchram (`.hcd`, `53,450` bytes, 228 comandos HCI específicos de proveedor) contenido en el tramo CSF firmado de `bruce`/`gotham`.
- Certificados o claves privadas de Google Trust Services (por ejemplo, `identity.bin` / `privkey.pem`).

Cualquier flujo de **Track 2** o extracción local (por ejemplo, `extract_hcd.py`, `RATE-B`, o parcheo local de `Gotham 316382` en Slot B) requiere que **el usuario final aporte localmente** sus propios archivos descargados o volcados desde su propio mando físico. Los directorios `backups/`, `dumps/`, `third_party/stock_blobs/` y el archivo `firmware/bluetooth/bcm43458f_hcd.h` están bloqueados en `.gitignore` y auditados por `tools/firmware-builder/hygiene_check.py`.

### 2. Atribuciones Específicas de Código Tercero Incorporado o Adaptado (MIT)

#### 2.1 `jkfran/stadiacast` (`0.4.0-alpha` y `0.5.0-alpha`)
- **Copyright (c) 2026 Francisco Jimenez Cabrera and the Stadiacast contributors** — Licencia **MIT** completa en [`tools/wifi-companion/STADIACAST-LICENSE.txt`](tools/wifi-companion/STADIACAST-LICENSE.txt).
- **Alcance en `0.4.0-alpha`:** Los archivos `cast_wire.py` y `cast_gamepad.py` de `tools/wifi-companion/` reproducen respectivamente `src/stadiacast/rtc/wire.py` y `src/stadiacast/gamepad.py` de [`jkfran/stadiacast` @ `8bca563f90cd72161b38940e329474ed4eceba7c`](https://github.com/jkfran/stadiacast/tree/8bca563f90cd72161b38940e329474ed4eceba7c). Se excluyeron los esquemas de Google identificados por su `NOTICE`.
- **Alcance en `0.5.0-alpha`:** El puente opcional de `tools/wifi-companion/` adapta bajo la misma licencia MIT módulos de [`src/stadiacast`](https://github.com/jkfran/stadiacast/tree/8bca563f90cd72161b38940e329474ed4eceba7c/src/stadiacast): se ajustaron los imports de `errors.py`, `ojd_gamepad.py` y `uinput_gamepad.py`, y de `virtual_gamepad.py` se extrajeron la tabla XInput y el adaptador de Windows con sus funciones auxiliares (renombrados con el prefijo `cast_`). No se distribuyen `OpenJoystickDriver`, `ViGEmBus` ni `vgamepad`.

#### 2.2 `gomezluisj/stadia-controller-re`
- **Copyright (c) 2026 Luis Gomez Arraga** — Licencia **MIT**.
- Se incorporó y adaptó código MIT de [`gomezluisj/stadia-controller-re` @ `94a19710032d820ab80d636a974c0f32e98e25d9`](https://github.com/gomezluisj/stadia-controller-re) para la base HAL `i.MX RT1061`, arranque DTCM, pila Bluetooth Classic Switch Pro, modo `STOP` y herramientas de análisis local. Véase el detalle archivo por archivo en [`UPSTREAM_INTEGRATION_REPORT.md`](UPSTREAM_INTEGRATION_REPORT.md).

#### 2.3 `hathach/tinyusb` (`0.17.0`)
- **Copyright (c) 2018-2024 Ha Thach (tinyusb.org) & Contributors** — Licencia **MIT** en [`third_party/tinyusb/LICENSE`](third_party/tinyusb/LICENSE).
- Incluye un ajuste local bajo MIT en `third_party/tinyusb/src/class/audio/audio_device.c` (búsqueda por descriptor de interfaz actual, validación de longitud y notificación RX lineal documentada en [`VALIDACION_LOCAL.md`](VALIDACION_LOCAL.md)).

#### 2.4 Hojas de Datos y Referencias de Registros / Interoperabilidad (`0.4.0-alpha` y `0.5.0-alpha`)
- Las comprobaciones de diseño y simulación de registros se contrastaron frente a la [ficha técnica de Cirrus Logic WM8904](https://www.cirrus.com/docs/ds/wm8904-datasheet.pdf), la [ficha técnica de Texas Instruments TS3A227E](https://www.ti.com/lit/ds/symlink/ts3a227e.pdf), la configuración de registros TRNG/periféricos del SDK MCUXpresso de NXP (revisión `8a289764d763ad06e0c3a05c885644ed98b970af`, cuyos archivos permanecen fuera del paquete) y la [captura pública del descriptor USB del mando Stadia](https://gist.github.com/Sainan/afe4a560b1b3b2fedf7d920a7e39dd19) publicada por **Sainan** (el orden de usos del informe 3 sirve como referencia de interoperabilidad; no implica certificación de identificadores USB).

### 3. Tabla General de Proyectos Compatibles con MIT / Apache-2.0 Reconocidos

| Proyecto / Componente | Autor / Mantenedor | Licencia SPDX | Alcance en SUF |
|---|---|---|---|
| `gomezluisj/stadia-controller-re` | Luis Gomez Arraga (2026) | `MIT` | Base de hardware HAL (`i.MX RT1061`), mapa de pines/I2C/FlexPWM4/ADC/GPIO, arranque DTCM (`stadia-ram-hello`), pila Classic BT Switch Pro (`bt_hid.h`), modo `STOP` y herramientas (`extract_hcd.py`, `ivt_csf_inspect.py`, `kvs_parse.py`). |
| `hathach/tinyusb` | Ha Thach & TinyUSB Contributors | `MIT` | Árbol en `third_party/tinyusb/`: pila USB Device (`dcd_ci_hs.c` para `MIMXRT1061`, HID, UAC2 `TUD_AUDIO20_*`, `usbd_app_driver_get_cb()` y mitigación `ERR050101`). |
| `jkfran/stadiacast` | Francisco Jimenez Cabrera & Contributors (2026) | `MIT` | Módulos `cast_*.py` del puente de mando virtual en `tools/wifi-companion/` y especificación del protocolo local Wi-Fi de Gotham (DTLS/SRTP, audio Opus, provisionamiento BLE `0xFE2C`/`0xFEA0`) con endurecimiento ADR-005. |
| `GaryOderNichts/StadiaController` | GaryOderNichts (2023) | `MIT` | Especificación y lógica de `stadiatool` (protocolo SDP `1FC9:0135`, flashloader `15A2:0073`, lectura FlexSPI `0x402A8000`, `fcb_parser`). |
| `OpenStickCommunity/GP2040-CE` | OpenStickCommunity | `MIT` | Referencia de descriptores USB (`XInputDescriptors.h`, `SwitchProDescriptors.h`, `SwitchDescriptors.h`, `PS4Descriptors.h`, `HIDDescriptors.h`). Se excluye explícitamente `headers/drivers/shared/xsm3/`. |
| `joypad-ai/joypad-os` | Joypad-OS Contributors | `Apache-2.0` / `MIT` | Referencia de `tud_xinput.c` y descriptores (`xinput_descriptors.h`, `switch_descriptors.h`, `ps4_descriptors.h`, `hid_descriptors.h`). **Exclusión obligatoria:** no se utiliza `lib/libxsm3/xsm3.h` (`LGPL-2.1`). |
| `rinkehorb/stadia-rate-firmware` | rinkehorb (2026) | `MIT` (código `rate-firmware/`, `tools/`) / `CC-BY-4.0` (`docs/`) | Lógica de cambio de tasa USB 250/500/1000 Hz y geometría de zona muerta (`stadia_dz.c` modos `none/A/B/C`). Se excluyen los `.bin` en `dist/` y `bruce_pvt_rate_stadia.rate-b.bin`. |
| `kleinerluki/stadia-xbox-v4-mod` | kleinerluki (2026) | `MIT` | Referencia de parches BLE para compatibilidad Samsung Tizen / Xbox (`ADV_IND`, `SCAN_RSP`, GAP/DIS/GATT) y lógica de LED reactivo / modo Sniper. |
| `Lodolala/Stadia-Flasher` | YUYEYU1412 / Lodolala (2026) | `MIT` (código propio UI/servidor) | Patrones de seguridad UX en flasheo (bloqueo DVT `91`–`94`, comprobación de slot inactivo, borrado de backups incompletos, recuperación Slot B). Sin reutilizar dependencias GPL empaquetadas. |
| `nobodon1956/StadiaRemote` | Stadia WiFi Kit contributors (2026) | `MIT` (scripts y `build_316382_custom.py`) | Receta de parcheo local sobre OTA `316382` en Slot B (Track 2 local-only). Sin redistribuir `VB-CABLE` ni binarios de Google ni `sdp_win/` GPL-3.0. |
| `JaimeDelgadoNaya/stadia-controller-research` | JaimeDelgadoNaya (2026) | `MIT` | Documentación verificada de arquitectura de arranque, corrección `SRC_GPR7` (`0x400F8038`), `hab_rvt` (`0x00200300`) y análisis de protocolos. |
| `Eiza-1/stadia-pad-companion` | Eiza-1 (2026) | `MIT` | Referencia de separación modular entre núcleo (`pad-core`) e interfaz de usuario. |
| `jfedor2/portable-gamepad-firmware` & `blue-wire-bridge` | jfedor2 (2026) | `MIT` | Estructuras compactas de reportes HID/XUSB y referencia `usb_vbus_mcux_ehci.c`. |
| `BjornBrorsson/Stadia_Pico_PS5` | BjornBrorsson (2026) | `MIT` | Referencia de mapeo de entradas BLE/USB. |
| `imcmurray/stadiaController` | imcmurray (2026) | `MIT` | Referencia de inspector web HID/BLE para diagnóstico. |

### 4. Herramientas Externas con Aislamiento de Proceso (`GPL-3.0-only`)

- **`tchebb/nxp-sdp-overrun`** (`https://codeberg.org/tchebb/nxp-sdp-overrun`) — Copyright 2026 Thomas Hebb — **`GPL-3.0-only`**.
  - **Política de SUF (ADR-002):** Este repositorio **NO** incluye, enlaza ni importa en proceso el código fuente ni el shellcode/payload de `nxp-sdp-overrun` (directorio `third_party/nxp-sdp-overrun/` excluido en `.gitignore`).
  - Cuando en una fase futura autorizada un usuario con un mando en estado `SP Blank` / `SE Blank` (HAB cerrado) requiera desbloqueo temporal `ROMC` o permanente `FIELD_RETURN`, `SUF Studio` / `suf-cli` invocará un binario o script `nxp-sdp-overrun` **instalado externamente por el usuario como subproceso independiente** a través de su interfaz CLI estándar, manteniendo una frontera estricta de licencia entre el núcleo MIT de SUF y la herramienta GPL-3.0-only.

### 5. Fuentes de Referencia NO Incorporadas (Licencias Restrictivas, Copyleft o Sin Licencia)

El código de los siguientes proyectos **NO** se copia ni se incorpora en SUF (únicamente se citan datos de protocolo o hallazgos públicos de interoperabilidad en la documentación técnica):

- **Uso No Comercial / Restringido:** `wxl0055/stadia-xbox-controller-firmware` (`LICENSE-v2.3` Non-Commercial para `v2.3-final.bin`), `wxl0055/stadia-xbox-flasher`, `ricardoquesada/bluepad32` (acoplado a BlueKitchen BTstack con restricción comercial).
- **Copyleft (`GPL-2.0` / `GPL-3.0` / `LGPL-2.1`) excluidos del firmware/app MIT:** Linux `drivers/hid/hid-google-stadiaff.c` (`GPL-2.0-or-later`, solo referencia de formato de cable HID Report ID `5`), `KetsuMonda/Stadia-CFW-Studio`, `aisk/WinStadia`, `minysito/StadiaLink`, `szninjacat/StadiaLink-Rev`, `4c304af/StadiaToolBox`, `wxl0055/stadia-fuse-tool`, `nihong2077/stadia-hab-unlock`, `Scalee/stadia-dongle`, `danzig666/stadia-dongle-esp`, `jazz-zzzz/stadia-dongle-esp`, `preciziei/stadia-dongle-esp-atoms3u` y `libxsm3` (`LGPL-2.1`).
- **Sin archivo `LICENSE` (*All Rights Reserved* por defecto):** `erikb-lab/stadiacast-esp32`, `TommyLiu06/Stadia-Xbox-Firmware`, `Lodolala/Stadia-Xbox-Firmware`, `YUYEYU1412/Stadia-Xbox-Firmware`, `luannanxian/stadia-v23-recovered`, `ccdyx-001/stadia-hub`, `ChristopherKlay/stadiacontroller`, `hazrpg/stadia-flasher`, `Scyne/stadiaRawBtFw`, `4c304af/stadia-controller-reverse-engineering`.
