# Avisos Legales, Atribuciones y Política de No Redistribución (`NOTICE.md`)

Este proyecto (**Stadia Universal Firmware — SUF**) se distribuye bajo la licencia **MIT** ([LICENSE](./LICENSE)) para todo su código original y componentes de Zona 1 y Zona 2. A continuación se detallan las atribuciones SPDX de terceros incorporados o adaptados hasta `0.5.0-alpha`, los límites estrictos de proceso y la política de no redistribución de binarios propietarios.

---

## 1. Aviso de No Redistribución de Firmware Propietario (Google / Broadcom)

**SUF NO incluye, distribuye ni aloja en este repositorio ni en sus releases binarios propietarios de Google LLC ni de Broadcom.** Esto incluye, de forma enunciativa y no limitativa:

- Imágenes firmadas de producción o ingeniería de Google: `bruce_pvt_a_prod_signed.bin`, `bruce_dvt_a_stage_signed.bin`, `bruce_dvt_a_dev_signed.bin`, y cualquier archivo OTA `gotham` (por ejemplo, `ota.316382...bin`, `ota.282115...bin`, `ota.235551...bin`, `ota.169429...bin`).
- Loaders y descriptores FCB propietarios extraídos o distribuidos por Google: `restricted_ivt_flashloader.bin`, `flashloader_fcb_w25q128jw.bin`, `flashloader_fcb_get_vendor_id.bin`.
- Firmware inalámbrico Broadcom `BCM43458F` patchram (`.hcd`, `53,450` bytes, 228 comandos HCI específicos de proveedor) contenido en el tramo CSF firmado de `bruce`/`gotham`.
- Certificados o claves privadas de Google Trust Services (por ejemplo, `identity.bin` / `privkey.pem`).

Cualquier flujo de **Track 2** o extracción local (por ejemplo, `extract_hcd.py`, `RATE-B`, o parcheo local de `Gotham 316382` en Slot B) requiere que **el usuario final aporte localmente** sus propios archivos descargados o volcados desde su propio mando físico. Los directorios `backups/`, `dumps/`, `third_party/stock_blobs/` y el archivo `firmware/bluetooth/bcm43458f_hcd.h` están bloqueados en `.gitignore` y auditados por `tools/firmware-builder/hygiene_check.py`.

---

## 2. Atribuciones Específicas de Código Tercero Incorporado o Adaptado (MIT)

### 2.1 `jkfran/stadiacast` (`0.4.0-alpha` y `0.5.0-alpha`)
- **Copyright (c) 2026 Francisco Jimenez Cabrera and the Stadiacast contributors** — Licencia **MIT** completa en [`tools/wifi-companion/STADIACAST-LICENSE.txt`](tools/wifi-companion/STADIACAST-LICENSE.txt).
- **Alcance en `0.4.0-alpha`:** Los archivos `cast_wire.py` y `cast_gamepad.py` de `tools/wifi-companion/` reproducen respectivamente `src/stadiacast/rtc/wire.py` y `src/stadiacast/gamepad.py` de [`jkfran/stadiacast` @ `8bca563f90cd72161b38940e329474ed4eceba7c`](https://github.com/jkfran/stadiacast/tree/8bca563f90cd72161b38940e329474ed4eceba7c). Se excluyeron los esquemas de Google identificados por su `NOTICE`.
- **Alcance en `0.5.0-alpha`:** El puente opcional de `tools/wifi-companion/` adapta bajo la misma licencia MIT módulos de [`src/stadiacast`](https://github.com/jkfran/stadiacast/tree/8bca563f90cd72161b38940e329474ed4eceba7c/src/stadiacast): se ajustaron los imports de `errors.py`, `ojd_gamepad.py` y `uinput_gamepad.py`, y de `virtual_gamepad.py` se extrajeron la tabla XInput y el adaptador de Windows con sus funciones auxiliares (renombrados con el prefijo `cast_`). No se distribuyen `OpenJoystickDriver`, `ViGEmBus` ni `vgamepad`.

### 2.2 `gomezluisj/stadia-controller-re`
- **Copyright (c) 2026 Luis Gomez Arraga** — Licencia **MIT**.
- Se incorporó y adaptó código MIT de [`gomezluisj/stadia-controller-re` @ `94a19710032d820ab80d636a974c0f32e98e25d9`](https://github.com/gomezluisj/stadia-controller-re) para la base HAL `i.MX RT1061`, arranque DTCM, pila Bluetooth Classic Switch Pro, modo `STOP` y herramientas de análisis local. Véase el detalle archivo por archivo en [`UPSTREAM_INTEGRATION_REPORT.md`](UPSTREAM_INTEGRATION_REPORT.md).

### 2.3 `hathach/tinyusb` (`0.17.0`)
- **Copyright (c) 2018-2024 Ha Thach (tinyusb.org) & Contributors** — Licencia **MIT** en [`third_party/tinyusb/LICENSE`](third_party/tinyusb/LICENSE).
- Incluye un ajuste local bajo MIT en `third_party/tinyusb/src/class/audio/audio_device.c` (búsqueda por descriptor de interfaz actual, validación de longitud y notificación RX lineal documentada en [`VALIDACION_LOCAL.md`](VALIDACION_LOCAL.md)).

### 2.4 Hojas de Datos y Referencias de Registros / Interoperabilidad (`0.4.0-alpha` y `0.5.0-alpha`)
- Las comprobaciones de diseño y simulación de registros se contrastaron frente a la [ficha técnica de Cirrus Logic WM8904](https://www.cirrus.com/docs/ds/wm8904-datasheet.pdf), la [ficha técnica de Texas Instruments TS3A227E](https://www.ti.com/lit/ds/symlink/ts3a227e.pdf), la configuración de registros TRNG/periféricos del SDK MCUXpresso de NXP (revisión `8a289764d763ad06e0c3a05c885644ed98b970af`, cuyos archivos permanecen fuera del paquete) y la [captura pública del descriptor USB del mando Stadia](https://gist.github.com/Sainan/afe4a560b1b3b2fedf7d920a7e39dd19) publicada por **Sainan** (el orden de usos del informe 3 sirve como referencia de interoperabilidad; no implica certificación de identificadores USB).

---

## 3. Tabla General de Proyectos Compatibles con MIT / Apache-2.0 Reconocidos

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

---

## 4. Herramientas Externas con Aislamiento de Proceso (`GPL-3.0-only`)

- **`tchebb/nxp-sdp-overrun`** (`https://codeberg.org/tchebb/nxp-sdp-overrun`) — Copyright 2026 Thomas Hebb — **`GPL-3.0-only`**.
  - **Política de SUF (ADR-002):** Este repositorio **NO** incluye, enlaza ni importa en proceso el código fuente ni el shellcode/payload de `nxp-sdp-overrun` (directorio `third_party/nxp-sdp-overrun/` excluido en `.gitignore`).
  - Cuando en una fase futura autorizada un usuario con un mando en estado `SP Blank` / `SE Blank` (HAB cerrado) requiera desbloqueo temporal `ROMC` o permanente `FIELD_RETURN`, `SUF Studio` / `suf-cli` invocará un binario o script `nxp-sdp-overrun` **instalado externamente por el usuario como subproceso independiente** a través de su interfaz CLI estándar, manteniendo una frontera estricta de licencia entre el núcleo MIT de SUF y la herramienta GPL-3.0-only.

---

## 5. Fuentes de Referencia NO Incorporadas (Licencias Restrictivas, Copyleft o Sin Licencia)

El código de los siguientes proyectos **NO** se copia ni se incorpora en SUF (únicamente se citan datos de protocolo o hallazgos públicos de interoperabilidad en la documentación técnica):

- **Uso No Comercial / Restringido:**
  - `wxl0055/stadia-xbox-controller-firmware` (`LICENSE-v2.3` Non-Commercial para `v2.3-final.bin`; `v1-final.bin` MIT binario sin fuente).
  - `wxl0055/stadia-xbox-flasher` (`LICENSE` uso personal no comercial).
  - `ricardoquesada/bluepad32` (`Apache-2.0` propio, acoplado a BlueKitchen BTstack con restricción comercial).
- **Copyleft (`GPL-2.0` / `GPL-3.0` / `LGPL-2.1`) excluidos del firmware/app MIT:**
  - Linux `drivers/hid/hid-google-stadiaff.c` (`GPL-2.0-or-later`, Copyright 2023 Google LLC) — solo referencia de formato de cable HID Report ID `5`.
  - `KetsuMonda/Stadia-CFW-Studio`, `aisk/WinStadia`, `minysito/StadiaLink`, `szninjacat/StadiaLink-Rev`, `4c304af/StadiaToolBox`, `wxl0055/stadia-fuse-tool`, `nihong2077/stadia-hab-unlock`, `Scalee/stadia-dongle`, `danzig666/stadia-dongle-esp`, `jazz-zzzz/stadia-dongle-esp`, `preciziei/stadia-dongle-esp-atoms3u` (`GPL-3.0` / `GPL-3.0-only`).
  - `libxsm3` (`LGPL-2.1`) en `joypad-ai/joypad-os`.
- **Sin archivo `LICENSE` (*All Rights Reserved* por defecto):**
  - `erikb-lab/stadiacast-esp32`, `TommyLiu06/Stadia-Xbox-Firmware`, `Lodolala/Stadia-Xbox-Firmware`, `YUYEYU1412/Stadia-Xbox-Firmware`, `luannanxian/stadia-v23-recovered`, `ccdyx-001/stadia-hub`, `ChristopherKlay/stadiacontroller`, `hazrpg/stadia-flasher`, `Scyne/stadiaRawBtFw`, `4c304af/stadia-controller-reverse-engineering`.
