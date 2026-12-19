> **Archivo histórico de v0.1.0-alpha.** Las propuestas, licencias atribuidas y conclusiones de las fases anteriores requieren contraste. No ejecutar procedimientos de instalación. Para audit1 prevalecen PRE_HARDWARE_CERTIFICATION.md, UPSTREAM_COMPARISON.md y BLOQUEOS.md de la raíz.

# Auditoría Exhaustiva de Licencias y Propiedad Intelectual (`LICENSE_AUDIT.md`)

Este documento clasifica bajo identificadores **SPDX** verificados en repositorio todos los proyectos, firmwares binarios, herramientas, blobs y dependencias auditados en la Fase 0, y define la **arquitectura de separación en 4 zonas** de **Stadia Universal Firmware (SUF)** para garantizar que el núcleo de SUF permanezca limpio bajo licencia **MIT**.

---

## 1. Principios de Clasificación

La auditoría separa estrictamente cinco planos legales distintos que en varios repositorios comunitarios aparecen mezclados:

1. **Código fuente original** (C, C++, Python, Rust, C#, TypeScript).
2. **Firmwares binarios** (`.bin` compilados o parcheados sobre imágenes de Google).
3. **Herramientas de host / flasheo / explotación** (`stadiatool`, `nxp-sdp-overrun`, drivers WinUSB/UMDF2).
4. **Blobs propietarios de fabricante y certificados** (`bruce_*.bin`, `ota.*.bin`, `restricted_ivt_flashloader.bin`, `.hcd` de `BCM43458F`, `identity.bin` / `privkey.pem`).
5. **Dependencias de terceros** (`TinyUSB`, `BTstack`, `libxsm3`, `capstone`, `keystone-engine`, `ViGEm`, `VB-CABLE`, `Zadig`).

> **Regla legal por defecto:** En GitHub/Codeberg, un repositorio **sin archivo `LICENSE`** (y sin cabeceras SPDX explícitas en sus fuentes) se encuentra bajo *All Rights Reserved* por defecto: se puede leer públicamente, pero **no existe permiso legal para copiar, modificar ni redistribuir su código**.

---

## 2. Inventario Exhaustivo SPDX

### 2.1 Código Fuente Permisivo (Apto para Reutilización / Adaptación en Núcleo MIT)

| Repositorio / Dependencia | Licencia Verificada (`LICENSE` / SPDX) | Alcance Cubierto | Restricciones / Exclusiones |
|---|---|---|---|
| `gomezluisj/stadia-controller-re` | `MIT` (`LICENSE`, Copyright 2026 Luis Gomez Arraga) | HAL `stadia-ram-hello/`, `bt_hid.h`, `usb_cdc.h`, `tools/*.py`, `ghidra/*.java`, `docs/` | Excluye `.hcd` propietario (extraído localmente por usuario vía `extract_hcd.py`). `boot_dtcm.py` invoca externamente `nxp-sdp-overrun`. |
| `hathach/tinyusb` | `MIT` | Pila USB completa (`dcd_ci_hs.c`, `audio_device.c`, `hid_device.c`, `usbd_app_driver_get_cb`) | Limpio. |
| `GaryOderNichts/StadiaController` | `MIT` (`LICENSE.txt`, Copyright 2023 GaryOderNichts) | `stadiatool/*.py`, `fcb_parser/*.py` | Los archivos en `stadiatool/data/*.bin` son blobs propietarios de Google/NXP (no reutilizables). |
| `OpenStickCommunity/GP2040-CE` | `MIT` (`LICENSE`) | Descriptores y drivers en `headers/drivers/` y `src/drivers/` (`XInput`, `SwitchPro`, `Switch`, `PS4`, `HID`, `PS3`) | Evitar `headers/drivers/shared/xsm3/` (autenticación consola Xbox 360). |
| `joypad-ai/joypad-os` | `Apache-2.0` (`LICENSE`) + `MIT` en descriptores portados | `src/usb/usbd/descriptors/*.h`, `tud_xinput.c` (parte propia), `usbd.c` | **BANDERA `LGPL-2.1`:** `tud_xinput.c` enlaza `lib/libxsm3/xsm3.h` (`LGPL-2.1`). Debe eliminarse `libxsm3` antes de adaptar al núcleo MIT/Apache-2.0. |
| `jkfran/stadiacast` | `MIT` (`LICENSE`) | Servidor local Wi-Fi, `.proto`, DTLS/SRTP, BLE provisioning | Envía `src/stadiacast/data/identity.bin` (clave GTS revocada de dominio del proyecto); no redistribuir en SUF. |
| `rinkehorb/stadia-rate-firmware` | `MIT` (`LICENSE`) para código + `CC-BY-4.0` para `docs/` | `rate-firmware/src*`, `tools/`, `archive/` | **Exclusión explícita:** `bruce_pvt_rate_stadia.rate-b.bin` y `dist/*.bin` contienen fragmentos de Google y están excluidos de MIT ("solo investigación personal"). |
| `kleinerluki/stadia-xbox-v4-mod` | `MIT` (`LICENSE`, Copyright 2026 kleinerluki) | `patch_v23.py`, `src/stadia_v4_mod.c`, `src/stadia_v4_stubs.s`, `gui/*.py` | Limpio de binarios en repo y release; en tiempo de ejecución exige `wxl0055 v2.3-final.bin` (No Comercial). |
| `nobodon1956/StadiaRemote` | `MIT` (`LICENSE`, Copyright 2026 Stadia WiFi Kit contributors) | Scripts propios, `configurator.html`, `firmware_lab/build_316382_custom.py` | Empaqueta en `drivers/` terceros incompatibles/mixtos (`VB-CABLE` Donationware, `zadig-2.9.exe` `GPL-3.0`) y `sdp_win/` (`GPL-3.0-only`); `tools/flasher/` es copia sin licencia OSS del WebHID de Google. |
| `Lodolala/Stadia-Flasher` | `MIT` (`LICENSE`, Copyright 2026 YUYEYU1412) | UI React 19 + servidor FastAPI propio (`web/`, `server/`) | Empaqueta `Zadig 2.9` (`GPL-3.0`) y depende en build del repo hermano `Stadia-Xbox-Firmware` (sin licencia + `nxp-sdp-overrun` `GPL-3.0`). |
| `JaimeDelgadoNaya/stadia-controller-research` | `MIT` (`LICENSE`, Copyright 2026 JaimeDelgadoNaya) | Notas RE, workflows offline, `firmware/ram_probe.c` | Referencias a `danzig666/stadia-dongle-esp` siguen siendo `GPL-3.0` (no vendoreadas). |
| `Eiza-1/stadia-pad-companion` | `MIT` (`LICENSE`) | Rust `pad-core` + Tauri 2 UI | Solo Windows (`windows` crate, `vigem-client`). |
| `BjornBrorsson/Stadia_Pico_PS5` | `MIT` (`LICENSE`) | Mapeador BLE->USB (`input_mapper.c`, `usb_descriptors.c`) | Usa `btstack_config.h` para Pico W BTstack. |
| `jfedor2/portable-gamepad-firmware` | `MIT` (`LICENSE`) | Zephyr structs HID/XUSB/Switch/Xbox y `usb_vbus_mcux_ehci.c` | Basado en Zephyr RTOS. |
| `jfedor2/blue-wire-bridge` | `MIT` (`LICENSE`) | Puente BLE HOGP -> USB HID | Unidireccional (sin rumble). |
| `larsenglund/stadia-s3-bridge` | `MIT` (API GitHub) | Puente BLE ESP32-S3 -> 4× XInput USB | Hardware ESP32-S3. |
| `imcmurray/stadiaController` | `MIT` (API GitHub) | Inspector web Linux de mando Stadia BT | Solo web/Linux. |
| `cappsyco/stadia-controller-reconnect` | `MIT` (API GitHub) | Servicio reconexión BlueZ/systemd | Solo Linux. |
| `dinoyoshi/stadiacast-dongle` / `Zacolgame/stadia-pico-wifi-dongle` | `MIT` (API GitHub) | Receptores Wi-Fi embebidos (ESP32-P4 / Pico 2 W) | Descubrimiento secundario (fuera de RT1061). |
| `linlinvae/pico2w-receiver` | `Apache-2.0` (API GitHub) | Receptor BT Pico 2 W | Descubrimiento secundario. |

### 2.2 Copyleft (`GPL-2.0`, `GPL-3.0-only`, `GPL-3.0-or-later`, `LGPL-2.1`) — Prohibido Mezclar en Código MIT

| Repositorio / Componente | Licencia Verificada | Razón de Restricción / Política SUF |
|---|---|---|
| `tchebb/nxp-sdp-overrun` | **`GPL-3.0-only`** (`LICENSE` + `SPDX-License-Identifier: GPL-3.0-only` en `main.py`, `targetmemory.py`) | Exploit `sdp_hid_callback` y shellcodes `ROMC` / `FIELD_RETURN`. Cualquier obra combinada/enlazada hereda `GPL-3.0-only`. **Aislado en Zona 4 como subproceso externo.** |
| `nihong2077/stadia-hab-unlock` | **`GPL-3.0-or-later`** (`LICENSE`, `NOTICE`) + `Tiny Core 16.2` (`GPL-2.0`) | Deriva `payload/payload.bin` de `nxp-sdp-overrun --permanent`; archiva blobs Google en `flash/official/`. Solo referencia. |
| `wxl0055/stadia-fuse-tool` | **`GPL-3.0`** (`LICENSE`, `NOTICE.md`) | Basado en `nxp-sdp-overrun`; solo Windows WinUSB. No incorporar. |
| `KetsuMonda/Stadia-CFW-Studio` | **`GPL-3.0-only`** (`LICENSE`, `THIRD_PARTY_NOTICES.md`) | Incluye `nxp-sdp-overrun` (`tools/sdp_win/`) y `keystone-engine` (`GPL-2.0`). Solo estudio de arquitectura diagnóstica. |
| `4c304af/StadiaToolBox` | **`GPL-3.0`** (`LICENSE`) | Incluye driver UMDF2 (`WinStadia`) y payload base64 `nxp-sdp-overrun` en `HabUnlock.cs`. Solo referencia (`RateProbe` debe reimplementarse limpiamente). |
| `aisk/WinStadia` | **`GPL-3.0`** (`LICENSE`) | Driver UMDF 2.31 Windows; solo referencia. |
| `minysito/StadiaLink` & `szninjacat/StadiaLink-Rev` | **`GPL-3.0`** (`LICENSE`) | Aplicaciones Windows basadas en `WinStadia`; solo referencia. |
| `Scalee/stadia-dongle`, `danzig666/stadia-dongle-esp`, `jazz-zzzz/stadia-dongle-esp`, `preciziei/stadia-dongle-esp-atoms3u` | **`GPL-3.0`** (`LICENSE`) | Dongles ESP32-S3 BLE->XInput; solo referencia. |
| Linux `drivers/hid/hid-google-stadiaff.c` | **`GPL-2.0-or-later`** (Copyright 2023 Google LLC) | Driver kernel Linux. Solo referencia de especificación de protocolo de cable (`Report ID 5`, 5 bytes `[0x05, strong_lo, strong_hi, weak_lo, weak_hi]`). |
| `libxsm3` (en `joypad-ai/joypad-os`) | **`LGPL-2.1`** | `src/usb/usbd/drivers/tud_xinput.c` incluye `lib/libxsm3/xsm3.h`. Se debe omitir/eliminar `libxsm3` en SUF. |

### 2.3 Licencias Restrictivas, Comerciales o No Comerciales

| Repositorio / Dependencia | Licencia Real Verificada | Impacto Crítico |
|---|---|---|
| **`wxl0055/stadia-xbox-controller-firmware`** | **Dual:** `LICENSE` = **`MIT` solo para `firmware/v1-final.bin`**; `LICENSE-v2.3` = **Personal / Non-Commercial Only** para `firmware/v2.3-final.bin` | **BANDERA ROJA:** `v2.3-final.bin` prohíbe explícitamente uso comercial, reventa o redistribución comercial sin permiso escrito (tras retiro previo de `v2.0`). Incompatible con redistribución bajo MIT o GPL. No puede incluirse ni dependerse de él en Track 1. |
| **`wxl0055/stadia-xbox-flasher`** | **Custom Personal-Use Only** (`LICENSE`: *"All rights reserved... personal, non-commercial research and study only"*) | Solo binario exe; incompatible con distribución abierta. |
| **`ricardoquesada/bluepad32`** | `Apache-2.0` (código propio) + **BlueKitchen BTstack (restricción comercial)** | GitHub marca `NOASSERTION` por el aviso en `LICENSE`: BTstack es gratuito para proyectos open-source, pero **exige licencia comercial** para distribución propietaria/comercial. Además, es un host BT, no emulador USB. No usar en SUF. |
| **`VB-CABLE`** (en `StadiaRemote`) | **Donationware / Propietario** | No redistribuible en SUF. |
| `offvault/Stadia-X`, `iamlotp/stadia-controller-bridge` | `NOASSERTION` / Custom (`LICENSE.txt` / `THIRD_PARTY_LICENSES`) | Bridges C++ WSL2/ViGEmBus para Windows; sin utilidad para RT1061 ni macOS. |

### 2.4 Repositorios Sin Licencia (`NO LICENSE` — *All Rights Reserved* por Defecto)

**PROHIBIDO copiar, adaptar o redistribuir código o binarios de cualquiera de los siguientes repositorios:**

| Repositorio | Estado en GitHub / Raíz | Binarios / Contenido Problemático |
|---|---|---|
| **`TommyLiu06/Stadia-Xbox-Firmware`** | Sin `LICENSE` en raíz | Contiene `StadiaController-main/LICENSE.txt` (MIT), `nxp-sdp-overrun/LICENSE` (`GPL-3.0`) y binarios `.bin` de Google/modificados en `data/`. |
| **`Lodolala/Stadia-Xbox-Firmware`** | Sin `LICENSE` en raíz (`README` prohíbe distribución comercial) | Fork de `TommyLiu06`; incluye `7` archivos `.bin` (~1 MB c/u) en `StadiaController-main/stadiatool/data/` y `data/`. |
| **`YUYEYU1412/Stadia-Xbox-Firmware`** | Sin `LICENSE` en raíz (`NOTICE.md` admite ausencia de licencia upstream) | Incluye `5` archivos `.bin` y mezcla archivos reclamados MIT (`src-stadia-dz/`), sin licencia (`TommyLiu06`) y `GPL-3.0` (`nxp-sdp-overrun/hid.py`). |
| **`erikb-lab/stadiacast-esp32`** | **Sin `LICENSE`, sin `COPYING`, cero cabeceras SPDX** en `main/*` y `components/stadia_proto/*` | Código ESP32-S3 no reutilizable legalmente sin permiso explícito de `erikb-lab`. Solo lectura arquitectónica y análisis de issues (`#4`, `#5`, `#8`). |
| **`luannanxian/stadia-v23-recovered`** | **Sin `LICENSE` en raíz** | Mezcla reconstrucción de `v2.3` + `nxp-sdp-overrun` (`GPL-3.0`) + artefactos `build/v23-rebuilt.bin` y `build/v24-c.bin` commiteados. |
| **`ccdyx-001/stadia-hub`** | **Sin `LICENSE` en raíz** | Aplicación Windows C#/.NET 7 + WebView2 + scripts; no copiable. |
| **`ChristopherKlay/stadiacontroller`** | **Sin `LICENSE`** | Mirror estático del actualizador web oficial de Google + binarios Google. |
| **`hazrpg/stadia-flasher`** | **Sin `LICENSE`** | Mirror localizado del actualizador web de Google + `backup/ota.282115...bin`. |
| **`Scyne/stadiaRawBtFw`** | **Sin `LICENSE`** | Archivo crudo de `bruce_pvt_a_prod_signed.bin`, `restricted_ivt_flashloader.bin` y `flashloader_fcb_get_vendor_id.bin`. |
| `4c304af/stadia-controller-reverse-engineering` | Sin `LICENSE` en raíz (`NOTICE.md` indica archivo privado offline) | Archivo de `11` OTAs `gotham`, `3` `bruce`, `17` PDFs FCC (dominio público), `22` snapshots `.zip` (conservando sus licencias individuales) y notas de investigación. |

*(Nota: En `repo_audit.json` existen además repositorios de descubrimiento secundarios sin licencia como `danzig666/stadia-controller-guide`, `vouiren/StadiaFW`, `merlinschumacher/Stadia-Controller-Bluetooth-Firmware-Bin`, `ricky8k/Stadia-Controller-Firmware`, `StadiaMemories/firmware`, `VipexMA/Stadia_Controller_Firmware`, `gabrielbauman/stadia-firmware`, `r3pwn/stadia-controller-flasher`, `nileshchakraborty/stadia-bluetooth-vibration`, `Espeer5/Esp32StadiaCon`, todos tratados igualmente como no copiables / archivos propietarios de Google).*

---

## 3. Arquitectura de Separación Estricta en 4 Zonas de SUF

Para proteger la licencia **MIT** de SUF frente a contaminación por `GPL-3.0`, `LGPL-2.1`, cláusulas no comerciales o repositorios sin licencia, todo el repositorio y su flujo operativo se dividen en **4 zonas estancas**:

```text
+-------------------------------------------------------------------------+
| ZONA 1: Núcleo Independiente SUF (MIT)                                  |
| - firmware/ (HAL RT1061 de stadia-controller-re + TinyUSB + código SUF) |
| - third_party/tinyusb/ (MIT)                                            |
| - tools/suf-cli, tools/suf-studio, tools/wifi-companion (MIT)           |
| -> CERO código GPL, CERO LGPL, CERO repos sin licencia, CERO blobs.     |
+-------------------------------------------------------------------------+
| ZONA 2: Parcheadores Stock Local-Only (MIT)                             |
| - tools/firmware-builder/ (extract_hcd.py, patcher RATE-B, Gotham 316382|
|   en Slot B)                                                            |
| -> Scripts MIT que validan SHA-256 sobre binarios LOCALES del usuario.  |
| -> Los .bin, .hcd y dumps están bloqueados en .gitignore.               |
+-------------------------------------------------------------------------+
| ZONA 3: Referencia de Estudio / Sala Limpia (NO COPIABLE en repo)       |
| - erikb-lab/stadiacast-esp32, TommyLiu06, Lodolala/Stadia-Xbox-Firmware,|
|   luannanxian, ccdyx-001, wxl0055 v2.3, hid-google-stadiaff.c,          |
|   StadiaToolBox, WinStadia, KetsuMonda                                  |
| -> Solo se consultan hechos de protocolo / direcciones HW documentadas.   |
| -> Toda implementación en SUF se escribe en sala limpia bajo MIT.       |
+-------------------------------------------------------------------------+
| ZONA 4: Helper Aislado GPL-3.0-only (Proceso Externo Opcional)          |
| - tchebb/nxp-sdp-overrun (third_party/nxp-sdp-overrun/ en .gitignore)   |
| -> NO se distribuye en el repo ni en el paquete MIT de SUF.             |
| -> Se invoca únicamente como subproceso CLI externo si el usuario       |
|    desbloquea un mando SP/SE Blank.                                     |
+-------------------------------------------------------------------------+
```

### Reglas de Verificación en CI y Desarrollo
1. **Control de `.gitignore`:** Ningún archivo `*.bin`, `*.hcd`, `*.dump`, `bcm43458f_hcd.h`, `backups/`, `dumps/`, `third_party/stock_blobs/` o `third_party/nxp-sdp-overrun/` puede entrar en el historial de Git.
2. **Prohibición de `import` in-process de código GPL:** `tools/flasher/` no debe importar módulos de `nxp-sdp-overrun`; únicamente puede localizar un ejecutable/script externo instalado por el usuario y llamarlo mediante `subprocess.run(...)`.
3. **Auditoría de dependencias Python/C:** Ninguna dependencia de `firmware/` puede requerir `libxsm3` (`LGPL-2.1`) ni BlueKitchen BTstack; las librerías Python de `tools/` deben ser compatibles con MIT/BSD/Apache-2.0/PSF (por ejemplo, `fastapi`, `uvicorn`, `hidapi`, `pyusb`, `cryptography` — evitando `capstone`/`keystone-engine` si se distribuye binario único sujeto a GPL-2.0 salvo aislamiento equivalente).
