## Componentes incorporados en 0.5.0-alpha

El puente opcional de tools/wifi-companion adapta bajo la [licencia MIT](tools/wifi-companion/STADIACAST-LICENSE.txt) el código de [Stadiacast](https://github.com/jkfran/stadiacast/tree/8bca563f90cd72161b38940e329474ed4eceba7c/src/stadiacast). Copyright (c) 2026 Francisco Jimenez Cabrera and the Stadiacast contributors. Se ajustaron los imports de errors.py, ojd_gamepad.py y uinput_gamepad.py. De virtual_gamepad.py se extrajeron la tabla XInput y el adaptador de Windows con sus funciones auxiliares. Sus nombres locales llevan el prefijo cast_. No se distribuyen OpenJoystickDriver, ViGEmBus ni vgamepad.

Las comprobaciones de diseño usaron la [ficha de WM8904](https://www.cirrus.com/docs/ds/wm8904-datasheet.pdf), la [ficha de TS3A227E](https://www.ti.com/lit/ds/symlink/ts3a227e.pdf), los registros del SDK de NXP indicado más abajo y una [captura pública del descriptor USB](https://gist.github.com/Sainan/afe4a560b1b3b2fedf7d920a7e39dd19) publicada por Sainan. El orden de usos del informe 3 sirve como referencia de interoperabilidad. No hay certificación de los identificadores USB.

## Componentes incorporados en 0.4.0-alpha

Los archivos cast_wire.py y cast_gamepad.py de tools/wifi-companion reproducen respectivamente src/stadiacast/rtc/wire.py y src/stadiacast/gamepad.py de [jkfran/stadiacast](https://github.com/jkfran/stadiacast/tree/8bca563f90cd72161b38940e329474ed4eceba7c). Copyright (c) 2026 Francisco Jimenez Cabrera and the Stadiacast contributors. Se incluye la [licencia MIT](tools/wifi-companion/STADIACAST-LICENSE.txt). Se excluyeron los esquemas de Google identificados por su NOTICE.

El modelo TRNG se contrastó con la configuración del SDK MCUXpresso de NXP, revisión 8a289764d763ad06e0c3a05c885644ed98b970af. Los archivos del SDK usados para la comparación permanecen fuera del paquete.

Se incorporó código MIT de Luis Gomez Arraga, stadia-controller-re 94a19710032d820ab80d636a974c0f32e98e25d9. Véase [integración](UPSTREAM_INTEGRATION_REPORT.md).

> **Archivo histórico de v0.1.0-alpha.** Las propuestas, licencias atribuidas y conclusiones de las fases anteriores requieren contraste. No ejecutar procedimientos de instalación. Para audit1 prevalecen PRE_HARDWARE_CERTIFICATION.md, UPSTREAM_COMPARISON.md y BLOQUEOS.md de la raíz.

# Avisos Legales, Atribuciones y Política de No Redistribución (`NOTICE.md`)

Este proyecto (**Stadia Universal Firmware — SUF**) se distribuye bajo la licencia **MIT** ([LICENSE](./LICENSE)) para todo su código original y componentes de Zona 1 y Zona 2. A continuación se detallan las atribuciones SPDX de terceros, los límites estrictos de proceso y la política de no redistribución de binarios propietarios.

---

## 1. Aviso de No Redistribución de Firmware Propietario (Google / Broadcom)

**SUF NO incluye, distribuye ni aloja en este repositorio ni en sus releases binarios propietarios de Google LLC ni de Broadcom.** Esto incluye, de forma enunciativa y no limitativa:

- Imágenes firmadas de producción o ingeniería de Google: `bruce_pvt_a_prod_signed.bin`, `bruce_dvt_a_stage_signed.bin`, `bruce_dvt_a_dev_signed.bin`, y cualquier archivo OTA `gotham` (por ejemplo, `ota.316382...bin`, `ota.282115...bin`, `ota.235551...bin`, `ota.169429...bin`).
- Loaders y descriptores FCB propietarios extraídos o distribuidos por Google: `restricted_ivt_flashloader.bin`, `flashloader_fcb_w25q128jw.bin`, `flashloader_fcb_get_vendor_id.bin`.
- Firmware inalámbrico Broadcom `BCM43458F` patchram (`.hcd`, `53,450` bytes, 228 comandos HCI específicos de proveedor) contenido en el tramo CSF firmado de `bruce`/`gotham`.
- Certificados o claves privadas de Google Trust Services (por ejemplo, `identity.bin` / `privkey.pem`).

Cualquier flujo de **Track 2** o extracción local (por ejemplo, `extract_hcd.py`, `RATE-B`, o parcheo local de `Gotham 316382` en Slot B) requiere que **el usuario final aporte localmente** sus propios archivos descargados o volcados desde su propio mando físico. Los directorios `backups/`, `dumps/`, `third_party/stock_blobs/` y el archivo `firmware/bluetooth/bcm43458f_hcd.h` están bloqueados en `.gitignore`.

---

## 2. Componentes Incorporados o Reutilizables Compatibles con MIT / Apache-2.0

| Proyecto / Componente | Autor / Mantenedor | Licencia SPDX | Alcance en SUF |
|---|---|---|---|
| `gomezluisj/stadia-controller-re` | Luis Gomez Arraga (2026) | `MIT` | Base de hardware HAL (`i.MX RT1061`), mapa de pines/I2C/FlexPWM4/ADC/GPIO, arranque DTCM (`stadia-ram-hello`), pila Classic BT Switch Pro (`bt_hid.h`), modo `STOP` y herramientas (`extract_hcd.py`, `ivt_csf_inspect.py`, `kvs_parse.py`). |
| `hathach/tinyusb` | Ha Thach & TinyUSB Contributors | `MIT` | Submódulo en `third_party/tinyusb/`: pila USB Device (`dcd_ci_hs.c` para `MIMXRT1061`, HID, UAC1 `TUD_AUDIO10_*`, UAC2 `TUD_AUDIO20_*`, `usbd_app_driver_get_cb()` y mitigación `ERR050101`). |
| `GaryOderNichts/StadiaController` | GaryOderNichts (2023) | `MIT` | Especificación y lógica de `stadiatool` (protocolo SDP `1FC9:0135`, flashloader `15A2:0073`, lectura FlexSPI `0x402A8000`, `fcb_parser`). |
| `OpenStickCommunity/GP2040-CE` | OpenStickCommunity | `MIT` | Referencia de descriptores USB (`XInputDescriptors.h`, `SwitchProDescriptors.h`, `SwitchDescriptors.h`, `PS4Descriptors.h`, `HIDDescriptors.h`). Se excluye explícitamente `headers/drivers/shared/xsm3/`. |
| `joypad-ai/joypad-os` | Joypad-OS Contributors | `Apache-2.0` / `MIT` | Referencia de `tud_xinput.c` y descriptores (`xinput_descriptors.h`, `switch_descriptors.h`, `ps4_descriptors.h`, `hid_descriptors.h`). **Exclusión obligatoria:** no se utiliza `lib/libxsm3/xsm3.h` (`LGPL-2.1`). |
| `jkfran/stadiacast` | jkfran & Contributors | `MIT` | Especificación del protocolo local Wi-Fi de Gotham (`.proto`, DTLS/SRTP, audio Opus, provisionamiento BLE `0xFE2C`/`0xFEA0`) para el companion opcional con endurecimiento de seguridad (ADR-005). |
| `rinkehorb/stadia-rate-firmware` | rinkehorb (2026) | `MIT` (código `rate-firmware/`, `tools/`) / `CC-BY-4.0` (`docs/`) | Lógica de cambio de tasa USB 250/500/1000 Hz y geometría de zona muerta (`stadia_dz.c` modos `none/A/B/C`). Se excluyen los `.bin` en `dist/` y `bruce_pvt_rate_stadia.rate-b.bin`. |
| `kleinerluki/stadia-xbox-v4-mod` | kleinerluki (2026) | `MIT` | Referencia de parches BLE para compatibilidad Samsung Tizen / Xbox (`ADV_IND`, `SCAN_RSP`, GAP/DIS/GATT) y lógica de LED reactivo / modo Sniper. |
| `Lodolala/Stadia-Flasher` | YUYEYU1412 / Lodolala (2026) | `MIT` (código propio UI/servidor) | Patrones de seguridad UX en flasheo (bloqueo DVT `91`–`94`, comprobación de slot inactivo, borrado de backups incompletos, recuperación `GPR6=2`). Sin reutilizar dependencias GPL empaquetadas. |
| `nobodon1956/StadiaRemote` | Stadia WiFi Kit contributors (2026) | `MIT` (scripts y `build_316382_custom.py`) | Receta de parcheo local sobre OTA `316382` en Slot B (Track 2 local-only). Sin redistribuir `VB-CABLE` ni binarios de Google ni `sdp_win/` GPL-3.0. |
| `JaimeDelgadoNaya/stadia-controller-research` | JaimeDelgadoNaya (2026) | `MIT` | Documentación verificada de arquitectura de arranque, corrección `SRC_GPR7` (`0x400F8038`), `hab_rvt` (`0x00200300`) y análisis de protocolos. |
| `Eiza-1/stadia-pad-companion` | Eiza-1 (2026) | `MIT` | Referencia de separación modular entre núcleo (`pad-core`) e interfaz de usuario. |
| `jfedor2/portable-gamepad-firmware` | jfedor2 (2026) | `MIT` | Estructuras compactas de reportes HID/XUSB y referencia `usb_vbus_mcux_ehci.c`. |
| `imcmurray/stadiaController` | imcmurray (2026) | `MIT` | Referencia de inspector web HID/BLE para diagnóstico. |

---

## 3. Herramientas Externas con Aislamiento de Proceso (`GPL-3.0-only`)

- **`tchebb/nxp-sdp-overrun`** (`https://codeberg.org/tchebb/nxp-sdp-overrun`) — Copyright 2026 Thomas Hebb — **`GPL-3.0-only`**.
  - **Política de SUF (ADR-002):** Este repositorio **NO** incluye, enlaza ni importa en proceso el código fuente ni el shellcode/payload de `nxp-sdp-overrun` (directorio `third_party/nxp-sdp-overrun/` excluido en `.gitignore`).
  - Cuando un usuario con un mando en estado `SP Blank` / `SE Blank` (HAB cerrado) requiere desbloqueo temporal `ROMC` o permanente `FIELD_RETURN`, `SUF Studio` / `suf-cli` invoca un binario o script `nxp-sdp-overrun` **instalado externamente por el usuario como subproceso independiente** a través de su interfaz CLI estándar, manteniendo una frontera estricta de licencia entre el núcleo MIT de SUF y la herramienta GPL-3.0-only.

---

## 4. Fuentes de Referencia NO Incorporadas (Licencias Restrictivas, Copyleft o Sin Licencia)

El código de los siguientes proyectos **NO** se copia ni se incorpora en SUF (solo se citan datos de protocolo o hallazgos públicos de interoperabilidad en la documentación técnica):

- **Uso No Comercial / Restringido:**
  - `wxl0055/stadia-xbox-controller-firmware` (`LICENSE-v2.3` Non-Commercial para `v2.3-final.bin`; `v1-final.bin` MIT binario sin fuente).
  - `wxl0055/stadia-xbox-flasher` (`LICENSE` uso personal no comercial).
  - `ricardoquesada/bluepad32` (`Apache-2.0` propio, pero acoplado a BlueKitchen BTstack con restricción comercial).
- **Copyleft (`GPL-2.0` / `GPL-3.0` / `LGPL-2.1`) excluidos del firmware/app MIT:**
  - Linux `drivers/hid/hid-google-stadiaff.c` (`GPL-2.0-or-later`, Copyright 2023 Google LLC) — solo referencia de formato de cable HID Report ID `5`.
  - `KetsuMonda/Stadia-CFW-Studio`, `aisk/WinStadia`, `minysito/StadiaLink`, `szninjacat/StadiaLink-Rev`, `4c304af/StadiaToolBox`, `wxl0055/stadia-fuse-tool`, `nihong2077/stadia-hab-unlock`, `Scalee/stadia-dongle`, `danzig666/stadia-dongle-esp`, `jazz-zzzz/stadia-dongle-esp`, `preciziei/stadia-dongle-esp-atoms3u` (`GPL-3.0` / `GPL-3.0-only`).
  - `libxsm3` (`LGPL-2.1`) en `joypad-ai/joypad-os`.
- **Sin archivo `LICENSE` (*All Rights Reserved* por defecto):**
  - `erikb-lab/stadiacast-esp32`, `TommyLiu06/Stadia-Xbox-Firmware`, `Lodolala/Stadia-Xbox-Firmware`, `YUYEYU1412/Stadia-Xbox-Firmware`, `luannanxian/stadia-v23-recovered`, `ccdyx-001/stadia-hub`, `ChristopherKlay/stadiacontroller`, `hazrpg/stadia-flasher`, `Scyne/stadiaRawBtFw`, `4c304af/stadia-controller-reverse-engineering`.

TinyUSB 0.17.0 (MIT): cambio local en third_party/tinyusb/src/class/audio/audio_device.c, búsqueda por descriptor de interfaz actual y validación de longitud. Véase VALIDACION_LOCAL.md.
