> **0.4.0-alpha.** [Resultado vigente, pruebas y pendientes](VALIDACION_040.md). La instalación física sigue bloqueada. El contenido siguiente corresponde a revisiones anteriores.

# Informe de Enlazado y Alcanzabilidad ARM Cortex-M7 (`v0.3.0-alpha`)

> **Fuente verificada:** Salida directa de [`tools/diagnostics/arm_linkage_audit.py`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/tools/diagnostics/arm_linkage_audit.py) capturada en `/tmp/arm_linkage_v030.md` y `/tmp/arm_linkage_v030.json`, junto con [`releases/v0.3.0-alpha/manifest.json`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/releases/v0.3.0-alpha/manifest.json) y [`releases/v0.3.0-alpha/SHA256SUMS.txt`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/releases/v0.3.0-alpha/SHA256SUMS.txt).  
> **Estado:** `check_ok = true` · `check_failures = []` · `installation_allowed = false` · `hardware_certified = false`.

---

## 1. Resumen de los 6 ELF compilados y artefactos `.bin`

Todos los ELF presentan los **5 símbolos raíz** esperados (`Reset_Handler`, `SysTick_Handler`, `GPIO2_Combined_0_15_IRQHandler`, `USB_OTG1_IRQHandler`, `main`) y cero símbolos requeridos ausentes o inalcanzables (`suf-xip`: `suf_runtime_tick`, `suf_bt_runtime_tick`, `suf_audio_runtime_init`, `suf_hci_dispatch_event`; `suf-xip-integ`: `suf_usb_audio_sof_cb`, `audiod_open`).

| ELF | `text` | `data` | `bss` (`*`) | `dec` | `.bin` (bytes) | Delta vs `v0.2.0-alpha` | Alcanzables / Total fn | SHA-256 (`.bin`) |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| `suf-ram` | 52712 | 76 | 13552 | 66340 | 53148 | +29920 | 412 / 413 | `df9d157e4a33cd7a50e863b46ae3b11fb998359911dc5a307ab0775e7b186525` |
| `suf-xip` | 52968 | 76 | 13552 | 66596 | 54804 | +29920 | 412 / 413 | `65435e0752228d24f2c9745db2d2cbf8d6a38c914e7d60a237c20c57e9b2dfb8` |
| `suf-ram-integ` | 60048 | 76 | 14212 | 74336 | 60484 | +37256 | 485 / 493 | `729fbfa82de53583837cb1031aa37a666acd414f8a54d86d5a1fb89097e96848` |
| `suf-xip-integ` | 60304 | 76 | 14212 | 74592 | 62140 | +37256 | 485 / 493 | `b02ca4f594f970c18225f086414044b4841e4a18ea567494826a1c1e609d5e60` |
| `suf-ram-minimal` | 28244 | 76 | 5212 | 33532 | 28680 | +5452 | 235 / 239 | `283e9f4aae67ad98513203db4e70f2f8103a48a47fdd6a1a1b0deb71a8847969` |
| `suf-xip-minimal` | 28500 | 76 | 5212 | 33788 | 30336 | +5452 | 235 / 239 | `47ead85fc6372a33ad7121fa1c153d87f7cc054d8f57c2086bd86d78dce4af01` |

`(*)` `arm-none-eabi-size` suma `.bss` + `.ocram_dma` (`3584 B`) en la columna `bss`.  
Línea base `v0.2.0-alpha` (`0433e0a`): `suf-ram.bin = 23228 B` (`11409678bc4ad903d8c6ff77ef5d8a91632f2f4e4ce0a9405bb40ad9e4c1fd25`), `suf-xip.bin = 24884 B` (`9dfeb76af639ee170835e76ccf264c138f986da354d901f4a4be36350ccdcc0a`).  
`manifest.json` SHA-256: `d55e2526337a1bdd3f917e5d76944a08983704ed62bf2d749216df49ccad1472`.

---

## 2. Alcanzabilidad por módulo en las 3 familias de compilación

- **Familia `default` (`suf-ram` / `suf-xip`):** 40 de los 41 módulos rastreados están `reachable` al 100 % (`linked == reachable`). El único módulo `not_linked` (`0/0`) es `audio_device` porque `CFG_TUD_AUDIO = 0`.
- **Familia `integ` (`suf-ram-integ` / `suf-xip-integ`):** los **41 módulos rastreados** están `reachable` (`audio_device`: `27/27`, `usb_audio`: `14/14`, `audio_runtime`: `15/15`, `uac_bridge`: `11/11`, `pcm_stream`: `6/6`, `hal_rt1061`: `50/50`).
- **Familia `minimal` (`suf-ram-minimal` / `suf-xip-minimal`):** excluye Bluetooth y la pila completa de audio (`ts3a227e`, `uac_bridge`, `pcm_stream`, `audio_runtime`, `sai_edma`, `bt_protocol`..`bt_runtime` y `audio_device` en `not_linked` `0/0`). En `minimal`, `profiles/profile_xinput` tiene `2` funciones enlazadas / `1` alcanzable y `profiles/profile_universal_hid` figura `linked_not_reached` (`2/0`).

---

## 3. Matriz obligatoria de estado por módulo (41 módulos rastreados)

En las columnas *Enlazado* y *Alcanzable desde runtime* se indican las cifras exactas de `suf-xip` (default) / `suf-xip-integ` (integ), y la nota de `suf-xip-minimal` cuando difiere.

| Módulo | Compilado | Enlazado | Alcanzable desde runtime | Ejecutado en simulación | Habilitado físicamente | Dependencia pendiente |
|---|---|---|---|---|---|---|
| `settings` | Sí (todas) | Sí (`9` / `9` fn) | Sí (`9` / `9`) | Sí (`host-test`, `audit-test`) | No (`installation_allowed=false`) | Bring-up en placa y backend Flash NOR |
| `journal` | Sí (todas) | Sí (`5` / `5` fn) | Sí (`5` / `5`) | Sí (`test_journal`, `test_runtime_integration`) | No (`nor_ops=NULL`) | Driver FlexSPI NOR validado en RT1061 |
| `nor_store` | Sí (todas) | Sí (`5` / `5` fn) | Sí (`5` / `5`) | Sí (`test_nor_store`, `test_runtime_integration`) | No (`nor_ops=NULL`, `nor_policy=NULL`) | Validación JEDEC (`0x17C8`/`0x17EF`) y partición NOR |
| `input_pipeline` | Sí (todas) | Sí (`6` / `6` fn) | Sí (`6` / `6`) | Sí (`host-test`, `test_runtime_integration`) | No (`installation_allowed=false`) | Calibración y validación física ADC/GPIO |
| `haptics` | Sí (todas) | Sí (`7` / `7` fn) | Sí (`7` / `7`) | Sí (`host-test`, `test_bt_session`, `test_runtime_integration`) | No (`haptics_hw_verified=false`, `set_haptics_pwm=NULL`) | Driver PWM + verificación eléctrica de motores y fallos |
| `profiles/profile_xinput` | Sí (todas) | Sí (`2` / `2`; `2` min) | Sí (`2` / `2`; `1` min) | Sí (`host-test`, `test_ble_hogp`, `test_runtime_integration`) | No (`installation_allowed=false`) | Pruebas USB/BLE en host real |
| `profiles/profile_universal_hid` | Sí (todas) | Sí (`2` / `2`; `2` min) | Sí (`2` / `2`; `0` min) | Sí (`host-test`, `test_runtime_integration`) | No (`installation_allowed=false`) | Pruebas USB/BT en host real |
| `profiles/profile_stadia` | Sí (todas) | Sí (`3` / `3` fn) | Sí (`3` / `3`) | Sí (`host-test`, `test_runtime_integration`) | No (`installation_allowed=false`) | Pruebas USB HID con `hid-google-stadiaff` |
| `profiles/profile_switch_pro` | Sí (todas) | Sí (`5` / `5` fn) | Sí (`5` / `5`) | Sí (`host-test`, `test_bt_session`, `test_runtime_integration`) | No (`installation_allowed=false`) | Pruebas USB/BT reales con host/consola |
| `profiles/profile_ds4` | Sí (todas) | Sí (`3` / `3` fn) | Sí (`3` / `3`) | Sí (`host-test`, `test_runtime_integration`) | No (`installation_allowed=false`) | Pruebas USB HID reales |
| `profiles/profile_manager` | Sí (todas) | Sí (`3` / `3` fn) | Sí (`3` / `3`) | Sí (`host-test`, `test_runtime_integration`) | No (`installation_allowed=false`) | Validación integral de perfiles en placa |
| `profiles/profile_suf_vendor` | Sí (todas) | Sí (`2` / `2` fn) | Sí (`2` / `2`) | Sí (`host-test`, `test_runtime_integration`) | No (`0xF5` bloqueado en MCU, `0xF6` sin NOR) | Backend NOR y validación física de self-test |
| `wm8904` | Sí (todas) | Sí (`7` / `7`; `2` min) | Sí (`7` / `7`; `2` min) | Sí (`host-test`, `test_audio_integration`) | No (`audio_hw_verified=false`) | Bring-up LPI2C1 (`0x1A`) y enrutado analógico real |
| `ts3a227e` | Sí (default/integ) | Sí (`3` / `3`; `0` min) | Sí (`3` / `3`; `0` min) | Sí (`host-test`, `test_audio_integration`) | No (`audio_hw_verified=false`) | Bring-up LPI2C1 (`0x3B`) con jack 3/4 polos real |
| `audio_manager` | Sí (todas) | Sí (`6` / `6`; `2` min) | Sí (`6` / `6`; `2` min) | Sí (`host-test`, `test_audio_integration`) | No (`audio_hw_verified=false`) | Validación física WM8904 + TS3A227E |
| `uac_bridge` | Sí (default/integ) | Sí (`4` / `11`; `0` min) | Sí (`4` / `11`; `0` min) | Sí (`test_pcm_stream`, `test_audio_integration`) | No (`audio_hw_verified=false`, `CFG_TUD_AUDIO=0` default) | Bring-up SAI1/eDMA y prueba UAC2 en USB real |
| `pcm_stream` | Sí (default/integ) | Sí (`3` / `6`; `0` min) | Sí (`3` / `6`; `0` min) | Sí (`test_pcm_stream`, `test_audio_integration`) | No (`audio_hw_verified=false`) | Medición de deriva reloj real SAI1 vs SOF |
| `audio_runtime` | Sí (default/integ) | Sí (`7` / `15`; `0` min) | Sí (`7` / `15`; `0` min) | Sí (`test_audio_integration`, `test_runtime_integration`) | No (`audio_hw_verified=false`, `usb_audio_enable=0`) | Bring-up físico I2C1 + SAI1/eDMA + consentimiento en placa |
| `sai_edma` | Sí (default/integ) | Sí (`5` / `5`; `0` min) | Sí (`5` / `5`; `0` min) | Sí (`test_audio_integration` 15/15, `test_runtime_integration`) | No (`audio_hw_verified=false`, ops TX/RX/cache `NULL`) | Implementar eDMA TCD + caché D-cache en `hal_rt1061.c` (`g_sai_dma_buffers` ya en `.ocram_dma`) |
| `bt_protocol` | Sí (default/integ) | Sí (`12` / `12`; `0` min) | Sí (`12` / `12`; `0` min) | Sí (`host-test`, `test_hci`, `test_bt_session`) | No (`get_hcd=false -> NO_HCD`) | Provisión de blob HCD BCM43458F autorizado |
| `hci_h4` | Sí (default/integ) | Sí (`2` / `2`; `0` min) | Sí (`2` / `2`; `0` min) | Sí (`test_hci`, `test_bt_session`) | No (`NO_HCD`) | Tráfico LPUART3 real con BCM43458F |
| `hci_boot` | Sí (default/integ) | Sí (`7` / `7`; `0` min) | Sí (`7` / `7`; `0` min) | Sí (`test_hci`, `test_bt_session`) | No (`NO_HCD`) | Blob HCD local y validación de arranque BCM43458F |
| `hci_dispatch` | Sí (default/integ) | Sí (`19` / `19`; `0` min) | Sí (`19` / `19`; `0` min) | Sí (`test_hci_dispatch`, `test_bt_session`) | No (`NO_HCD`) | Sesión HCI real con controlador BCM43458F |
| `hci_acl` | Sí (default/integ) | Sí (`2` / `2`; `0` min) | Sí (`2` / `2`; `0` min) | Sí (`test_hci`, `test_bt_session`) | No (`NO_HCD`) | Flujo ACL RX real sobre LPUART3 |
| `hci_acl_tx` | Sí (default/integ) | Sí (`5` / `5`; `0` min) | Sí (`5` / `5`; `0` min) | Sí (`test_hci_acl_tx`, `test_bt_session`) | No (`NO_HCD`) | Flujo ACL TX real con NOCP `0x13` del BCM43458F |
| `l2cap_classic` | Sí (default/integ) | Sí (`8` / `8`; `0` min) | Sí (`8` / `8`; `0` min) | Sí (`test_l2cap_classic`, `test_bt_session`) | No (`NO_HCD`) | Enlace L2CAP Classic real con host |
| `sdp_classic` | Sí (default/integ) | Sí (`16` / `16`; `0` min) | Sí (`16` / `16`; `0` min) | Sí (`test_bt_classic_services`, `test_bt_session`) | No (`NO_HCD`) | Descubrimiento SDP real desde macOS/Linux/Switch |
| `hid_classic` | Sí (default/integ) | Sí (`10` / `10`; `0` min) | Sí (`10` / `10`; `0` min) | Sí (`test_bt_classic_services`, `test_bt_session`) | No (`NO_HCD`) | Sesión HIDP Classic real |
| `ble_crypto` | Sí (default/integ) | Sí (`9` / `9`; `0` min) | Sí (`9` / `9`; `0` min) | Sí (`test_ble_hogp`, `test_bt_session`) | No (`get_entropy=NULL`) | Driver TRNG hardware validado en RT1061 |
| `ble_hogp` | Sí (default/integ) | Sí (`24` / `24`; `0` min) | Sí (`24` / `24`; `0` min) | Sí (`test_ble_hogp`, `test_bt_session`) | No (`NO_HCD`, `get_entropy=NULL`) | HCD BCM43458F + TRNG + prueba BLE con host/Tizen (incl. `EDIV`/`Rand` determinista) |
| `bt_runtime` | Sí (default/integ) | Sí (`28` / `28`; `0` min) | Sí (`28` / `28`; `0` min) | Sí (`test_bt_session`, `test_runtime_integration`) | No (`NO_HCD`, `get_entropy=NULL`, `nor_ops=NULL`) | HCD + TRNG + NOR persistente |
| `power` | Sí (todas) | Sí (`9` / `9` fn) | Sí (`9` / `9`) | Sí (`host-test`, `test_runtime_integration`) | No (`installation_allowed=false`) | Pruebas reales LPI2C1/2 (`BQ2742X`/`BQ25601`/`LP5562`) y `STOP` |
| `recovery` | Sí (todas) | Sí (`1` / `1` fn) | Sí (`1` / `1`) | Sí (`host-test`) | No (`installation_allowed=false`) | Validación de combos físicos y entrada ROM/SDP |
| `wifi_manager` | Sí (todas) | Sí (`1` / `1` fn) | Sí (`1` / `1`) | Sí (`host-test`) | No (`SLOT_B_WIFI` es no-op) | Verificación de identidad Slot B Wi-Fi |
| `usb_descriptors` | Sí (todas) | Sí (`10` / `10` fn) | Sí (`10` / `10`) | Sí (`test_usb_descriptors.c`, 60 casos) | No (`installation_allowed=false`) | Enumeración USB OTG1 real en host |
| `usb_device` | Sí (todas) | Sí (`12` / `12` fn) | Sí (`12` / `12`) | No (callbacks simulados por `sb_usb_*`) | No (`installation_allowed=false`) | Pruebas USB reales con TinyUSB sobre RT1061 |
| `usb_audio` | Sí (todas) | Sí (`1` / `14`; `1` min) | Sí (`1` / `14`; `1` min) | No (integrado solo en `usb_audio.c` / ELF) | No (`CFG_TUD_AUDIO=0` default, `audio_hw_verified=false`) | Bring-up USB UAC2 real en `integ` y revisión TinyUSB `audio_device.c:2673` |
| `tud_xinput` | Sí (todas) | Sí (`9` / `9` fn) | Sí (`9` / `9`) | No (driver de clase TinyUSB MCU) | No (`installation_allowed=false`) | Enumeración XInput + MS OS 1.0 real en USB |
| `audio_device` | Solo en `integ` (`CFG_TUD_AUDIO=1`) | No (`0` default/min) / Sí (`27` integ) | No (`0`) / Sí (`27` integ) | No (código TinyUSB 0.17.0 MCU) | No (`CFG_TUD_AUDIO=0` default, `audio_hw_verified=false`) | Pruebas isócronas reales EP `0x02`/`0x82`/`0x87` (`ERR050101`) |
| `runtime` | Sí (todas) | Sí (`6` / `6` fn) | Sí (`6` / `6`) | Sí (`test_runtime_integration`, A–J + 10k soak) | No (`installation_allowed=false`) | Pruebas integrales sobre silicio RT1061 |
| `hal_rt1061` | Sí (todas) | Sí (`48` / `50` fn) | Sí (`48` / `50`) | Parcial (`uart_h4_io.c` probado en `test_uart_h4_io`; registros MMIO no simulados) | No (barreras `false`/`NULL` activas) | Bring-up de hardware RT1061 y habilitación controlada de drivers |
