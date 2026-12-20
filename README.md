# Stadia Universal Firmware (SUF)

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![CI](https://github.com/AcTweeteR/Stadia-controller/actions/workflows/ci.yml/badge.svg)](https://github.com/AcTweeteR/Stadia-controller/actions/workflows/ci.yml)
[![Version](https://img.shields.io/badge/version-0.5.0--alpha-orange.svg)](VALIDACION_050.md)
[![MCU](https://img.shields.io/badge/MCU-NXP%20i.MX%20RT1061%20(Cortex--M7)-007ACC.svg)](RUNTIME_INTEGRATION.md)

**Stadia Universal Firmware (SUF)** es un proyecto *open source* bajo licencia **MIT** cuyo objetivo es convertir el **Google Stadia Controller (modelo H2B)** en un mando universal moderno, autónomo, configurable, auditable y respetuoso con las licencias libres — acompañado de su consola de escritorio/diagnóstico (**SUF Studio**), su motor de línea de comandos (**`suf-cli`**) y un puente de mando virtual multiplataforma (**`pad_bridge.py`**).

> **¡Las contribuciones son muy bienvenidas!** Si tienes un mando de Stadia en un cajón, experiencia en sistemas embebidos (`NXP i.MX RT1061` / ARM Cortex-M7 / TinyUSB), Bluetooth (`BCM43458F`), audio USB (`UAC2` / `WM8904`), desarrollo multiplataforma (macOS / Linux / Windows) o simplemente quieres probar las herramientas de diagnóstico de solo lectura y compartir resultados, consulta la sección [Cómo Contribuir](#-cómo-contribuir-bienvenida-toda-la-comunidad) y [CONTRIBUTING.md](CONTRIBUTING.md).

---

## ⚠️ Estado Actual (`0.5.0-alpha`) y Seguridad Física

> **Transparencia técnica estricta:** Esta versión (`0.5.0-alpha`) cierra la integración completa en software, compilación cruzada ARM Cortex-M7 y simulación determinista con sanitizadores (`ASan` + `UBSan`), pero **aún no cuenta con certificación de flasheo sobre placa física**.
>
> - **`installation_allowed: false` / `hardware_certified: false`:** Tanto `SUF Studio` como `suf-cli` bloquean por diseño cualquier operación de escritura en flash NOR, carga en RAM o desbloqueo HAB sobre hardware real hasta completar la campaña física escalonada ([HARDWARE_VALIDATION_ES.md](HARDWARE_VALIDATION_ES.md)).
> - **Uso inmediato y 100 % seguro hoy mismo (sin modificar tu mando):**
>   1. **Diagnóstico USB de solo lectura** en **SUF Studio** y `suf-cli` con cualquier mando Stadia original (`18D1:9400`).
>   2. **Puente de mando virtual (`pad_bridge.py`)** para jugar por USB (o con eventos locales de Stadiacast) traduciendo el mando original a un gamepad virtual en macOS (`OpenJoystickDriver`), Linux (`uinput`) o Windows (`ViGEmBus`) — ver [PUENTE_ES.md](PUENTE_ES.md).
>   3. **Simulador completo (`--mock`)** para desarrollar, auditar y probar toda la pila sin conectar ningún mando.
> - **Cero binarios propietarios:** Este repositorio **no contiene ni redistribuye** firmware propietario de Google (`bruce`, `gotham`), loaders firmados de NXP, patchrams `.hcd` de Broadcom ni claves privadas (verificado en CI mediante `hygiene_check.py`).

---

## ✨ Características Principales

### 1. Firmware Bare-Metal Modular (`firmware/` — C11, `MIMXRT1061`, MIT)

- **6 imágenes ARM Cortex-M7 compilables y auditadas estáticamente:**
  - `suf-xip.bin` / `suf-ram.bin` (**`default`**): firmware completo con salidas físicas no certificadas deshabilitadas (*fail-closed*).
  - `suf-xip-integ.bin` / `suf-ram-integ.bin` (**`integration`**): variante de laboratorio con la ruta UAC2/SAI/eDMA/PWM enlazada y verificada en el grafo de llamadas.
  - `suf-xip-minimal.bin` / `suf-ram-minimal.bin` (**`minimal_usb`**): imagen mínima de referencia y recuperación USB (`~30 KiB`).
- **5 perfiles USB nativos sobre TinyUSB 0.17.0 (`250 / 500 / 1000 Hz`):**
  - **Xbox / XInput (`045E:02F0`)**: descriptores MS OS 1.0 y MS OS 2.0 (`XUSB10`) sin requerir controladores manuales ni enlazar librerías restrictivas (`libxsm3` excluida).
  - **Universal HID (`1209:945F`)**: gamepad HID estándar de 17 botones, cruceta, 4 ejes y 2 gatillos analógicos.
  - **Google Stadia Original (`18D1:9400`)**: compatibilidad completa con el formato HID original (Report ID `3` entrada, `4` telemetría de batería, `5` vibración dual compatible con `hid-google-stadiaff`).
  - **Nintendo Switch Pro (`057E:2009`)**: handshake USB `0x80`/`0x81`, subcomandos `0x01`/`0x02`/`0x10`/`0x21`/`0x3F`/`0x48`, lectura SPI emulada `0x6000`/`0x6080` y CRC-8.
  - **DualShock 4 (`054C:09CC`)**: descriptores HID y feature reports estándar (`0x02`, `0x12`, `0xA3`, `0xF2`).
  - **Interfaz Vendor HID `0xFF53` (`0xF0–0xF8`)**: configuración y telemetría en vivo mediante paquetes de 64 bytes sin interrumpir el gamepad.
- **Pila Bluetooth Dual (Classic BR/EDR + BLE HOGP) para `BCM43458F` (`LPUART3`):**
  - Transporte `HCI H4` bidireccional no bloqueante, carga de patchram `.hcd` extraído localmente por el usuario (con degradación limpia `NO_HCD` que mantiene USB 100 % operativo si no hay `.hcd`), despachador de eventos HCI y gestor de créditos ACL TX.
  - **Bluetooth Classic:** `L2CAP` + servidor `SDP` con `ContinuationState` + `HIDP` (Control `0x0011` / Interrupt `0x0013`) para **Switch Pro (`057E:2009`)** con traducción HD Rumble a motores ERM y **Universal HID**.
  - **Bluetooth Low Energy (BLE):** publicidad `ADV_IND` + `SCAN_RSP`, `ATT`/`GATT`, **HID over GATT (HOGP)**, Battery Service, Device Information Service y emparejamiento **SMP** (`AES-128`, `c1`, `s1`, verificación determinista `EDIV`/`Rand`) con perfil **Xbox Series BLE (`045E:0B13`)** (incluyendo payload `Manufacturer Specific Data` para compatibilidad con Smart TVs Samsung Tizen) y **Universal BLE**.
  - **Memoria multi-anfitrión:** gestión de hasta **4 slots de emparejamiento** (`suf_bt_slot_save` / `switch` / `clear`) con redacción automática de claves en diagnósticos.
- **Subsistema de Audio USB (UAC2) y Códecs (`SAI1` / `eDMA` / `WM8904` / `TS3A227E`):**
  - Diseño de buffers DMA en sección no cacheada `.ocram_dma` (`0x20200000`, obligatoria en `i.MX RT1061` donde el DMA USB no accede a `DTCM`) y asignación del micrófono ISO IN en **`EP 0x87`** para mitigar la errata de silicio **`ERR050101`**.
  - Flujo bidireccional `48 kHz` (`USB Audio OUT → TinyUSB → UAC Bridge → anillo PCM → SAI1/eDMA ping-pong → WM8904` y ruta inversa de captura), detección de jack TRRS (`TS3A227E`) y **micrófono silenciado por defecto** con cuádruple guarda de autorización y limpieza inmediata de buffers ante revocación.
- **Pipeline Avanzado de Entrada, Háptica, Energía y Almacenamiento Seguro:**
  - Calibración individual de sticks y gatillos Hall, zonas muertas configurables (radial, axial, cuadrada estilo `RATE-B`), curvas de respuesta, sensibilidad por eje, **modo Precisión (*Sniper*)**, remapeo de los 17 botones y acciones de pulsación corta/larga en `Assistant` y `Capture`.
  - Controladores para motores hápticos (`FlexPWM4` + watchdog de seguridad), combustible/carga de batería (`BQ2742X` / `BQ25601`), modos de LED `LP5562` fieles al hardware físico (blanco, ámbar y rojo) y diario transaccional (`journal` + `nor_store`) con bloqueo estricto de regiones críticas (`FCB`, `Boot IVT`, `BEE Region 1` y `Factory KVS`).

### 2. SUF Studio (`tools/suf-studio/`)

- **Consola gráfica local bilingüe (Español / Inglés) y 100 % offline:** interfaz web servida exclusivamente en `127.0.0.1` (`FastAPI` + cabeceras `CSP default-src 'self'` y validación anti-CSRF `X-SUF-Studio`), sin llamadas a Internet ni telemetría.
- **Aplicación nativa para macOS Apple Silicon (`SUF Studio.app`):** lanzador nativo en **Swift + `WKWebView`** (`Studio.swift`) con selección al inicio entre **Simular sin mando** y **Diagnóstico USB**, asignación dinámica de puerto loopback y cierre limpio del motor local.
- **Herramientas integradas:** monitor visual de entradas en tiempo real, prueba USB de solo lectura durante 8 segundos para mandos Stadia originales (`18D1:9400`), consulta saneada de endpoints de audio USB en macOS, editor/exportador JSON de perfiles, diagnóstico Bluetooth/Audio/Wi-Fi, inspección de imágenes `IVT`/`BuildInfo` y auditoría de seguridad Wi-Fi.

### 3. `suf-cli`, Puente de Mando Virtual y Utilidades Locales (`tools/`)

- **`suf-cli` (`tools/flasher/cli.py`):** detección de dispositivos, diagnóstico de estado, inspección criptográfica de imágenes y manifiestos (`inspect`, `verify-manifest`), sonda de frecuencia y jitter HID (`rate-probe`), extracción local de `.hcd` (`extract-hcd`) y parcheo local verificado por SHA-256 (`patch-stock`) sobre firmware original aportado por el propio usuario.
- **`pad_bridge.py` (`tools/wifi-companion/pad_bridge.py`):** puente ligero que lee informes USB del mando Stadia original (`18D1:9400`) o un stream JSONL local de Stadiacast y los traduce a XInput hacia **OpenJoystickDriver** (macOS), **`/dev/uinput`** (Linux) o **`ViGEmBus`/`vgamepad`** (Windows), liberando automáticamente las entradas a neutro si el flujo se detiene.
- **`suf_wifi_guard.py` (`tools/wifi-companion/suf_wifi_guard.py`):** política endurecida para sesiones Wi-Fi locales con Slot B / Stadiacast (prohibición de escucha en `0.0.0.0`, subredes privadas RFC1918, verificación DTLS *fail-closed*, token CSPRNG en plano de control loopback y `--no-capture` por defecto).

---

## 🗂️ Estructura del Proyecto

```text
Stadia-controller/
├── firmware/                  # Firmware bare-metal C11 para NXP i.MX RT1061 (MIT)
│   ├── core/                  # startup.c (IVT/BuildInfo/VTOR), main.c, runtime.c cooperativo
│   ├── hardware/              # Registros RT1061, HAL, relojes, FlexPWM4, UART H4, SAI1/eDMA, TRNG
│   ├── linker/                # suf_xip.ld (0x60040000), suf_ram.ld (0x20000000), verify_layout.py
│   ├── usb/                   # TinyUSB config, 5 perfiles USB, XInput MS OS 1.0/2.0, UAC2 (EP 0x87)
│   ├── bluetooth/             # HCI H4/Boot/Dispatch, ACL RX/TX, L2CAP, SDP, HIDP Classic, BLE HOGP+SMP
│   ├── audio/                 # audio_runtime, uac_bridge, pcm_stream, drivers WM8904 y TS3A227E
│   ├── profiles/              # XInput, Universal HID, Stadia, Switch Pro, DS4 y Vendor HID (0xF0..0xF8)
│   ├── input/                 # Calibración, zonas muertas, curvas, modo precisión, remapeo, tándem
│   ├── haptics/               # Motor háptico dual + conversión HD Rumble -> ERM + watchdog
│   ├── power/                 # Batería (BQ2742X/BQ25601), LEDs (LP5562) y suspensión STOP
│   ├── settings/              # Esquema CRC-32, journal transaccional v2 y nor_store con guardas NOR
│   ├── recovery/              # Combinaciones de botones de arranque seguro y recuperación
│   └── wifi/                  # Conmutación controlada hacia Slot B (SRC_GPR7)
├── third_party/tinyusb/       # Pila TinyUSB 0.17.0 (MIT, con ajuste documentado en audio_device.c)
├── tools/
│   ├── flasher/               # Motor suf-cli, validaciones de seguridad NOR/serie, SDP y backup
│   ├── configurator/          # Códec binario Python simétrico al protocolo Vendor HID 0xF0..0xF8
│   ├── diagnostics/           # arm_linkage_audit.py, stadia_input.py, mac_audio.py, rate_probe.py
│   ├── firmware-builder/      # package_release.py, manifest.py, hygiene_check.py, extract_hcd.py, stock_patcher.py
│   ├── suf-studio/            # Servidor FastAPI loopback, interfaz web ES/EN y lanzador nativo Swift/WebKit macOS
│   └── wifi-companion/        # pad_bridge.py (USB/Cast -> OJD/uinput/ViGEm), stadiacast_proto.py, suf_wifi_guard.py
├── tests/
│   ├── firmware/              # 16 suites C en host (210+ checks unitarios + ASan/UBSan + sesiones BT/Audio/Runtime)
│   ├── tools/                 # Pruebas unitarias de suf-cli, Studio, monitor JS, puente virtual y parcheadores
│   └── integration/           # Certificación automatizada cruzada (ELF/BIN -> Flasher -> Manifiestos -> Higiene)
└── releases/                  # Manifiestos reproducibles, notas de versión, reportes de enlace ARM y SHA256SUMS
```

---

## 🚀 Inicio Rápido

### 1. Requisitos previos

- **Python 3.11+** (entorno de referencia validado con **Python 3.13** y [`tools/requirements-audit.txt`](tools/requirements-audit.txt)).
- **Toolchain ARM bare-metal** (`arm-none-eabi-gcc` y `binutils`) + compilador C de host (`clang` o `gcc`) para compilar el firmware y sus tests.
- **Librerías USB/HID del sistema** (`hidapi` y `libusb`) y **Node.js** (opcional, para validación de sintaxis/monitor JS).

En **macOS (Apple Silicon / Intel)** con Homebrew:

```bash
brew install arm-none-eabi-gcc hidapi libusb python@3.13 node
```

En **Ubuntu / Debian Linux**:

```bash
sudo apt-get update
sudo apt-get install -y build-essential gcc-arm-none-eabi binutils-arm-none-eabi \
  libhidapi-dev libusb-1.0-0-dev python3 python3-venv nodejs
```

### 2. Clonar y preparar el entorno Python

```bash
git clone https://github.com/AcTweeteR/Stadia-controller.git
cd Stadia-controller

python3 -m venv tools/.venv
tools/.venv/bin/pip install -r tools/requirements-audit.txt
```

### 3. Compilar el firmware ARM y ejecutar toda la batería de pruebas

```bash
# 1) Compilar las 6 imágenes ARM Cortex-M7, verificar mapa de memoria y ejecutar las 16 suites C (con ASan/UBSan)
make -C firmware -j4 verify-layout host-test audit-test size

# 2) Auditar estáticamente el grafo de llamadas y alcanzabilidad de los 6 ELF ARM
tools/.venv/bin/python tools/diagnostics/arm_linkage_audit.py --check

# 3) Ejecutar la suite completa de pruebas Python e integración (100 % determinista)
tools/.venv/bin/python -m pytest -q tests/tools tests/integration

# 4) Verificar ausencia total de blobs propietarios y regenerar las imágenes de release verificadas por SHA-256
tools/.venv/bin/python tools/firmware-builder/hygiene_check.py
tools/.venv/bin/python tools/firmware-builder/package_release.py
```

### 4. Ejecutar SUF Studio y `suf-cli`

```bash
# Abrir SUF Studio en modo simulación completa (sin mando conectado)
tools/.venv/bin/python tools/suf-studio/app.py --mock

# Abrir SUF Studio en modo Diagnóstico USB de solo lectura (con mando Stadia original conectado por cable USB)
tools/.venv/bin/python tools/suf-studio/app.py

# Inspeccionar desde CLI una imagen compilada contra su manifiesto criptográfico
tools/.venv/bin/python -m tools.flasher.cli inspect releases/v0.5.0-alpha/suf-xip.bin \
  --manifest releases/v0.5.0-alpha/manifest.json
```

En **macOS Apple Silicon (`arm64`)**, también puedes empaquetar la aplicación nativa autocontenida **`SUF Studio.app`** (con lanzador `WKWebView` en Swift y verificación automática `--smoke`):

```bash
tools/.venv/bin/pip install -r tools/suf-studio/requirements-package.txt
tools/.venv/bin/python tools/suf-studio/build_macos.py dist/SUF-Studio-macOS
```

### 5. Usar hoy mismo un mando Stadia original con el puente virtual (`pad_bridge.py`)

Sin modificar el firmware del mando, puedes verificar sus entradas USB durante 8 segundos o redirigirlo a un mando virtual del sistema (`ojd` en macOS, `uinput` en Linux, `vigem` en Windows):

```bash
# Demostración offline sin hardware
tools/.venv/bin/python tools/wifi-companion/pad_bridge.py

# Lectura real de solo lectura durante 8 s desde un mando Stadia USB (18D1:9400)
tools/.venv/bin/python tools/wifi-companion/pad_bridge.py --source usb
```

Consulta la guía paso a paso en **[PUENTE_ES.md](PUENTE_ES.md)** y el protocolo de primera observación segura en **[HARDWARE_VALIDATION_ES.md](HARDWARE_VALIDATION_ES.md)**.

---

## 🤝 Cómo Contribuir (¡Bienvenida toda la Comunidad!)

Este repositorio nace para unir avances dispersos en una base **abierta, modular, documentada y legalmente limpia (MIT)**. Cualquier persona que quiera aportar es bienvenida, tanto si tiene un mando de Stadia como si quiere contribuir en software:

- **Con un mando Stadia original (sin abrirlo ni modificar su firmware):**
  - Probar el modo **Diagnóstico USB** de `SUF Studio` y el puente [`pad_bridge.py`](PUENTE_ES.md) en distintas versiones de macOS, Linux y Windows.
  - Compartir informes de observación saneados (sin números de serie completos ni grabaciones de audio) usando nuestra plantilla de Issues.
- **Desarrollo de Firmware Embebido y Hardware (`NXP i.MX RT1061`):**
  - Revisión y bring-up físico en banco de laboratorio de `SAI1`/eDMA (`WM8904` + `TS3A227E`), periférico `TRNG` para entropía BLE, persistencia en sectores libres de flash NOR (`FlexSPI`) y LE Secure Connections (`ECDH P-256`) — ver tareas detalladas en **[REMAINING_WORK.md](REMAINING_WORK.md)**.
- **Protocolos, Interoperabilidad, UI y Documentación:**
  - Mejoras en perfiles HID/XInput/Switch/DS4/BLE, accesibilidad e interfaz de `SUF Studio`, soporte de empaquetado para Linux/Windows y traducciones.

Antes de enviar un *Pull Request*, revisa por favor **[CONTRIBUTING.md](CONTRIBUTING.md)** (en especial la regla de oro: **nunca** subir binarios propietarios de Google/Broadcom ni código copiado de repositorios sin licencia permisiva compatible con MIT).

---

## 🙏 Créditos, Agradecimientos y Proyectos de la Comunidad

**Stadia Universal Firmware (SUF)** no existiría sin el extraordinario trabajo previo de ingeniería inversa, documentación y herramientas creado por la comunidad del Stadia Controller y del ecosistema *open source* de mandos. Queremos reconocer y agradecer expresamente a todos los proyectos de los que incorporamos código permisivo, adaptamos componentes o tomamos hallazgos técnicos documentados (detalle legal completo en **[NOTICE.md](NOTICE.md)** y **[LICENSE_AUDIT.md](LICENSE_AUDIT.md)**):

### Código y Especificaciones Permisivas Incorporadas o Adaptadas (`MIT` / `Apache-2.0`)

- **[`gomezluisj/stadia-controller-re`](https://github.com/gomezluisj/stadia-controller-re)** (*Luis Gomez Arraga* — `MIT`): base fundamental del bring-up bare-metal sobre el `NXP i.MX RT1061`, mapeo verificado de pines, buses `LPI2C1`/`LPI2C2`, `ADC1` + sensores Hall, `FlexPWM4` + `XBARA1`, arranque en `DTCM` (`stadia-ram-hello`), pila Bluetooth Classic Switch Pro (`bt_hid.h`), gestión de energía `STOP` / `BQ2742X` / `BQ25601` y herramientas de extracción local `.hcd` e inspección `IVT`/`KVS`.
- **[`hathach/tinyusb`](https://github.com/hathach/tinyusb)** (*Ha Thach & TinyUSB Contributors* — `MIT`): pila USB Device integrada en `third_party/tinyusb/` (`dcd_ci_hs.c` para `MIMXRT1061`, clases HID y Audio UAC2 `audio_device.c` con parche local de búsqueda de interfaz documentado en [VALIDACION_LOCAL.md](VALIDACION_LOCAL.md), y mitigación de la errata `ERR050101`).
- **[`jkfran/stadiacast`](https://github.com/jkfran/stadiacast)** (*Francisco Jimenez Cabrera & Stadiacast Contributors* — `MIT`): módulos adaptados bajo licencia MIT ([`STADIACAST-LICENSE.txt`](tools/wifi-companion/STADIACAST-LICENSE.txt)) en `tools/wifi-companion/` (`cast_wire.py`, `cast_gamepad.py`, `cast_ojd_gamepad.py`, `cast_uinput_gamepad.py`, `cast_virtual_gamepad.py`, `cast_errors.py`) para el puente de mandos virtuales y especificación del protocolo local Wi-Fi/DTLS/SRTP/BLE de Gotham.
- **[`GaryOderNichts/StadiaController`](https://github.com/GaryOderNichts/StadiaController)** (*GaryOderNichts* — `MIT`): investigación pionera y referencia de `stadiatool` sobre el protocolo `NXP ROM SDP` (`1FC9:0135`), comunicación con flashloader (`15A2:0073`), lectura `FlexSPI` y estructura del `FCB`.
- **[`OpenStickCommunity/GP2040-CE`](https://github.com/OpenStickCommunity/GP2040-CE)** (`MIT`) y **[`joypad-ai/joypad-os`](https://github.com/joypad-ai/joypad-os)** (`Apache-2.0` / `MIT`): referencia de descriptores USB multiplataforma (`XInput`, `Switch Pro`, `DualShock 4`, `Universal HID`) y arquitectura de driver de clase `tud_xinput` sobre TinyUSB (excluyendo `libxsm3` `LGPL-2.1`).
- **[`rinkehorb/stadia-rate-firmware`](https://github.com/rinkehorb/stadia-rate-firmware)** (*rinkehorb* — `MIT` en código / `CC-BY-4.0` en documentación): algoritmos matemáticos de zonas muertas (`none/A/B/C`), geometrías radial/cuadrada y estudio de tasas de sondeo USB reales a 250, 500 y 1000 Hz.
- **[`kleinerluki/stadia-xbox-v4-mod`](https://github.com/kleinerluki/stadia-xbox-v4-mod)** (*kleinerluki* — `MIT`): parámetros verificados de publicidad BLE Xbox (`045E:0B13`) y compatibilidad con Smart TVs Samsung Tizen (`ADV_IND`, `SCAN_RSP`, atributos GAP/DIS/GATT), modos reactivos para el controlador LED `LP5562` y lógica de modo Precisión (*Sniper*).
- **[`Lodolala/Stadia-Flasher`](https://github.com/Lodolala/Stadia-Flasher)** (*YUYEYU1412 / Lodolala* — `MIT` en servidor/UI propios): patrones defensivos de validación previa al flasheo (bloqueo de revisiones tempranas DVT `91`–`94`, verificación de slot inactivo no vacío, descarte de volcados incompletos y conmutación de recuperación a Slot B).
- **[`nobodon1956/StadiaRemote`](https://github.com/nobodon1956/StadiaRemote)** (*Stadia WiFi Kit Contributors* — `MIT` en scripts propios): offsets documentados para el parcheador local opcional sobre `Gotham 316382` (`patch-stock` para uso local del propietario).
- **[`JaimeDelgadoNaya/stadia-controller-research`](https://github.com/JaimeDelgadoNaya/stadia-controller-research)** (*JaimeDelgadoNaya* — `MIT`): documentación verificada del flujo de arranque dual-slot, registro `SRC_GPR7` (`0x400F8038`) y vector `hab_rvt` (`0x00200300`).
- **[`jfedor2/portable-gamepad-firmware`](https://github.com/jfedor2/portable-gamepad-firmware)** y **[`jfedor2/blue-wire-bridge`](https://github.com/jfedor2/blue-wire-bridge)** (*jfedor2* — `MIT`): estructuras compactas de informes HID Stadia/XUSB y referencia de detección VBUS en controladores ChipIdea EHCI de NXP.
- **[`Eiza-1/stadia-pad-companion`](https://github.com/Eiza-1/stadia-pad-companion)** (`MIT`), **[`BjornBrorsson/Stadia_Pico_PS5`](https://github.com/BjornBrorsson/Stadia_Pico_PS5)** (`MIT`), **[`imcmurray/stadiaController`](https://github.com/imcmurray/stadiaController)** (`MIT`), **[`larsenglund/stadia-s3-bridge`](https://github.com/larsenglund/stadia-s3-bridge)** (`MIT`) y **[`cappsyco/stadia-controller-reconnect`](https://github.com/cappsyco/stadia-controller-reconnect)** (`MIT`): referencias de arquitectura desacoplada configurador/núcleo, traducción de entradas e inspección web de reportes HID.

### Herramientas Externas Aisladas y Referencias de Estudio / Interoperabilidad (Sin Copia de Código)

- **[`tchebb/nxp-sdp-overrun`](https://codeberg.org/tchebb/nxp-sdp-overrun)** (*Thomas Hebb* — `GPL-3.0-only`): investigación del exploit `ROMC` / `FIELD_RETURN` en el BootROM SDP del `i.MX RT1061`. No se incluye ni enlaza en SUF; se mantiene estrictamente aislado como subproceso CLI externo opcional instalado por el usuario cuando proceda (ADR-002).
- **Especificaciones de hardware, descriptores e investigación comunitaria consultada en sala limpia:**
  - Captura pública de descriptores USB del mando Stadia publicada por **[Sainan](https://gist.github.com/Sainan/afe4a560b1b3b2fedf7d920a7e39dd19)** y formato de cable del Report ID `5` de vibración documentado en `drivers/hid/hid-google-stadiaff.c` del kernel Linux.
  - Manual de referencia y cabeceras de registros del **NXP MCUXpresso SDK (`MIMXRT1061`)**, junto con las hojas de datos oficiales de **Cirrus Logic `WM8904`** y **Texas Instruments `TS3A227E`**.
  - Estudios comparativos, análisis de issues y notas públicas de interoperabilidad de la comunidad: `Lodolala/Stadia-Xbox-Firmware`, `TommyLiu06/Stadia-Xbox-Firmware`, `YUYEYU1412/Stadia-Xbox-Firmware`, `wxl0055/stadia-xbox-controller-firmware`, `erikb-lab/stadiacast-esp32`, `KetsuMonda/Stadia-CFW-Studio`, `4c304af/StadiaToolBox`, `4c304af/stadia-controller-reverse-engineering`, `aisk/WinStadia`, `minysito/StadiaLink`, `szninjacat/StadiaLink-Rev`, `ricardoquesada/bluepad32`, `Scalee/stadia-dongle` y `danzig666/stadia-dongle-esp`.

---

## 📚 Documentación Técnica del Repositorio

| Documento | Contenido |
|---|---|
| **[VALIDACION_050.md](VALIDACION_050.md)** | Estado vigente `0.5.0-alpha`, métricas de pruebas verificadas, límites físicos y hashes reproducibles. |
| **[PUENTE_ES.md](PUENTE_ES.md)** | Guía de uso del mando original por USB o Stadiacast local con `pad_bridge.py` (`OJD` / `uinput` / `ViGEm`). |
| **[HARDWARE_VALIDATION_ES.md](HARDWARE_VALIDATION_ES.md)** | Protocolo seguro de primera conexión y observación de solo lectura en hardware real. |
| **[RUNTIME_INTEGRATION.md](RUNTIME_INTEGRATION.md)** | Arquitectura cooperativa de `suf_runtime`, inyección `suf_board_ops_t` y aislamiento de fallos. |
| **[BLUETOOTH_RUNTIME.md](BLUETOOTH_RUNTIME.md)** | Pila Bluetooth Classic (`SDP`/`HIDP`) + BLE (`HOGP`/`SMP`), máquina de estados y pruebas de sesión. |
| **[AUDIO_RUNTIME.md](AUDIO_RUNTIME.md)** | Flujo UAC2 + `SAI1`/eDMA + `WM8904`/`TS3A227E` y modelo de privacidad del micrófono (*fail-closed*). |
| **[ARM_LINKAGE_REPORT.md](ARM_LINKAGE_REPORT.md)** | Auditoría estática de alcanzabilidad de símbolos y consumo de memoria de los 6 ELF ARM. |
| **[HARDWARE_SAFETY.md](HARDWARE_SAFETY.md)** & **[RECOVERY.md](RECOVERY.md)** | Mapa de protección de flash NOR (`16 MiB`), bloqueo de series DVT tempranas y recuperación Slot B / SDP. |
| **[LICENSE_AUDIT.md](LICENSE_AUDIT.md)** & **[NOTICE.md](NOTICE.md)** | Inventario SPDX completo, arquitectura legal en 4 zonas y política de cero blobs propietarios. |
| **[REMAINING_WORK.md](REMAINING_WORK.md)** | Hoja de ruta priorizada (`P0`–`P2`) para el bring-up físico en placa y futuras ampliaciones. |
| **[CONTRIBUTING.md](CONTRIBUTING.md)** & **[SECURITY.md](SECURITY.md)** | Guía para colaboradores, lista de verificación de PRs y divulgación responsable de seguridad. |

---

## 📄 Licencia

Distribuido bajo la licencia **[MIT](LICENSE)**. Consulta **[NOTICE.md](NOTICE.md)** para los avisos de copyright de terceros incluidos o adaptados bajo licencia MIT (`TinyUSB`, `stadia-controller-re`, `stadiacast`) y la política estricta de no redistribución de material propietario.

*Google Stadia, Xbox, Nintendo Switch, DualShock y las demás marcas citadas pertenecen a sus respectivos propietarios; este proyecto comunitario independiente no está afiliado ni respaldado por ninguno de ellos.*
