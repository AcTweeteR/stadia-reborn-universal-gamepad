> **Archivo histórico de v0.1.0-alpha.** Las propuestas, licencias atribuidas y conclusiones de las fases anteriores requieren contraste. No ejecutar procedimientos de instalación. Para audit1 prevalecen PRE_HARDWARE_CERTIFICATION.md, UPSTREAM_COMPARISON.md y BLOQUEOS.md de la raíz.

# Registro de Decisiones de Arquitectura (`DECISIONS.md`)

Este documento registra las decisiones arquitectónicas fundamentales (**ADR-001** a **ADR-005**) que gobiernan el diseño de **Stadia Universal Firmware (SUF)**, derivadas directamente de la auditoría técnica ([AUDIT.md](./AUDIT.md)), la auditoría de licencias ([LICENSE_AUDIT.md](./LICENSE_AUDIT.md)) y la matriz de reutilización ([REUSE_MATRIX.md](./REUSE_MATRIX.md)).

---

## ADR-001: Base Modular Híbrida Dual-Track (Bare-Metal MIT en Slot A / DTCM + Parcheadores Stock Locales en Track 2)

- **Estado:** Aceptado (Fase 0)
- **Contexto:**
  - Las soluciones actuales de firmware personalizado basadas en parcheo binario sobre `bruce_pvt_a_prod_signed.bin` (`TommyLiu06`, `Lodolala`, `YUYEYU1412`, `rinkehorb`) están confinadas a un hueco libre de `2,112` bytes (`0x840`) en flash (`0x6013D5A8`), con excepciones frágiles que sobrescriben el descriptor de auriculares o reubican parches a `.extra` (`0x6013EFB8`), y dependen de direcciones de RAM/ROM exactas de una imagen propietaria de Google.
  - Por su parte, `kleinerluki/stadia-xbox-v4-mod` ofrece parches limpios bajo MIT, pero exige como entrada `wxl0055 v2.3-final.bin` (sujeto a `LICENSE-v2.3` no comercial) y depende de 16 offsets fijos y 4 direcciones RAM exactas.
  - En sentido contrario, `gomezluisj/stadia-controller-re` (`firmware/stadia-ram-hello/`) demuestra un HAL bare-metal **MIT** funcional en hardware real para el NXP `i.MX RT1061` (USB1 CDC-ACM con buffers en OCRAM `0x20200000`, `BCM43458F` por `LPUART3`, Switch Pro Classic BT `057E:2009`, `FlexPWM4` + `XBARA1`, `BQ2742X`, `BQ25601`, `LP5562`, `ADC1` + `GPIO2_10`, modo `STOP` `-15 mA`), aunque actualmente solo ejecuta en RAM DTCM (`0x20000000`) y carece de objetivo XIP, USB HID/XInput, BLE HOGP, audio `WM8904`/`SAI1` y Wi-Fi `USDHC1`.
  - Adicionalmente, el modo Wi-Fi oficial de Gotham (`ota.316382`, `4,163,944` bytes) con `jkfran/stadiacast` ya funciona en **Slot B (`0x60840000`)** mediante parches quirúrgicos locales (`nobodon1956/StadiaRemote`), y la arquitectura dual-slot del bootloader permite conmutar entre Slot A (`0x60040000`) y Slot B (`0x60840000`) vía `SRC_GPR7` (`0x400F8038`, etiquetado `GPR6` en herramientas antiguas).
- **Decisión:**
  Adoptar una **arquitectura Dual-Track**:
  1. **Track 1 — Núcleo Bare-Metal SUF (MIT, código fuente completo):**
     - Construido desde cero en C sobre la HAL verificada de `gomezluisj/stadia-controller-re`, integrando `hathach/tinyusb` (`MIT`, driver `dcd_ci_hs.c` para `MIMXRT1061`) y descriptores USB escritos/adaptados desde `GP2040-CE` (`MIT`) y `joypad-os` (`Apache-2.0`/`MIT`, excluyendo `libxsm3`).
     - **Dos objetivos de compilación:**
       - **RAM DTCM (`0x20000000`, 128 KiB):** Pruebas rápidas y ejecución sin modificar fusibles mediante desbloqueo temporal `ROMC` (`boot_dtcm.py`).
       - **XIP NOR Flash Slot A (`0x60040000`, hasta `7.75 MiB`):** Para mandos con `FIELD_RETURN` activado (o arranque desde Slot A respetando `FCB` `0x60000000`, `Factory KVS` `0x60038000` y `Bootloader A` `0x60800000`), habilitando la expansión FlexRAM de `IOMUXC_GPR_GPR17` (`0x400AC044 = 0xFFAAAAAA`: `384 KiB DTCM + 128 KiB ITCM`).
     - Permite implementar progresivamente perfiles nativos (XInput `045E:028E`/`02F0`, Switch Pro USB/BT `057E:2009`, DS4 `054C:09CC`, Stadia HID `18D1:9400`, Universal HID), UAC1 (`WM8904` + `TS3A227E`), zonas muertas configurables, polling 250/500/1000 Hz y almacenamiento persistente seguro sin destruir la partición `Factory KVS` (`id=5`).
  2. **Track 2 — Parcheadores Stock Locales-Only (MIT):**
     - Scripts locales que operan únicamente sobre binarios proporcionados por el usuario (nunca redistribuidos):
       - Extracción local de `bcm43458f_hcd.h` (`53,450` bytes) con `extract_hcd.py`.
       - Parcheo opcional `RATE-B` (250/500/1000 Hz + zona muerta) sobre `bruce_pvt_a_prod_signed.bin` del usuario para quienes deseen conservar temporalmente el firmware firmado base de Google.
       - Coexistencia Wi-Fi en **Slot B (`0x60840000`)** usando `Gotham 316382` descargado por el usuario y parcheado localmente (patrón `StadiaRemote`), preservando la recuperación y el modo Wi-Fi `stadiacast` mientras Track 1 madura en Slot A.
- **Consecuencias:**
  - *Positivas:* Independencia legal total, espacio de código ilimitado (`7.75 MiB` en Slot A frente a `2,112` bytes en parcheo binario), compilación reproducible y modular, conservación del modo Wi-Fi en Slot B y seguridad de no perder nunca la partición de fábrica ni dejar el mando sin segundo slot operativo.
  - *Negativas / Riesgos:* Track 1 exige traer progresivamente `TinyUSB` en RT1061, el driver de códec `WM8904`/`SAI1` y BLE HOGP sobre `BCM43458F`, lo que requiere validación hardware paso a paso en fases posteriores.

---

## ADR-002: Licencia MIT para el Núcleo SUF y Aislamiento Limpio de Proceso para `nxp-sdp-overrun` (`GPL-3.0-only`)

- **Estado:** Aceptado (Fase 0)
- **Contexto:**
  - El exploit necesario para abrir HAB en mandos bloqueados (`SP Blank` / `SE Blank`) mediante desbordamiento de 3 bytes en `sdp_hid_callback` (`2047` bytes, Report ID `0xFF`) pertenece a `tchebb/nxp-sdp-overrun`, licenciado estrictamente bajo **`GPL-3.0-only`**.
  - Varios proyectos auditados (`Lodolala/Stadia-Flasher`, `KetsuMonda/Stadia-CFW-Studio`, `wxl0055/stadia-fuse-tool`, `4c304af/StadiaToolBox`) mezclan código MIT con payloads base64 o imports directos en proceso de `nxp-sdp-overrun`, lo cual arrastra copyleft `GPL-3.0-only` a la obra combinada o genera conflictos de licencia.
  - Asimismo, `joypad-ai/joypad-os` incluye `lib/libxsm3/xsm3.h` (`LGPL-2.1`) en `tud_xinput.c`, `ricardoquesada/bluepad32` depende de BlueKitchen BTstack (con restricción comercial), `wxl0055 v2.3` es No Comercial, y nueve repositorios auditados carecen de archivo `LICENSE`.
- **Decisión:**
  1. **Núcleo SUF bajo licencia `MIT`** ([LICENSE](./LICENSE)) para el firmware Track 1, los parcheadores locales Track 2, `SUF Studio`, `suf-cli` y el companion Wi-Fi.
  2. **Aislamiento de proceso estricto para `nxp-sdp-overrun`:**
     - `third_party/nxp-sdp-overrun/` está excluido en `.gitignore` y **nunca se vendorea ni se importa en Python in-process** dentro de SUF.
     - Si el usuario necesita desbloquear un mando `SP/SE Blank`, `suf-cli` / `SUF Studio` invoca el script o ejecutable externo `nxp-sdp-overrun` mediante un **subproceso separado del sistema operativo** (`subprocess`), mostrando el aviso explícito de que dicho componente externo es `GPL-3.0-only` y obtenido de forma independiente por el usuario.
  3. **Prohibición de contaminación de licencias:**
     - Prohibido copiar código de repositorios sin `LICENSE` (`erikb-lab/stadiacast-esp32`, `TommyLiu06`, `Lodolala/Stadia-Xbox-Firmware`, `YUYEYU1412/Stadia-Xbox-Firmware`, `luannanxian/stadia-v23-recovered`, `ccdyx-001/stadia-hub`, mirrors web sin licencia).
     - Prohibido incluir `libxsm3` (`LGPL-2.1`) o BlueKitchen BTstack en SUF.
     - Prohibido redistribuir `wxl0055 v2.3-final.bin` o binarios propietarios de Google/Broadcom.
- **Consecuencias:**
  - *Positivas:* Toda la pila SUF permanece limpia, auditable y redistribuible bajo `MIT`.
  - *Negativas:* La experiencia "1 clic" para desbloquear `SP Blank` por primera vez requiere un paso guiado explícito para obtener/ejecutar el helper externo `nxp-sdp-overrun` (los mandos ya `FR Blank` o las cargas firmadas en SDP operan directamente con `stadiatool` MIT nativo sin invocar código GPL).

---

## ADR-003: Suite Unificada Multiplataforma `SUF Studio` + `suf-cli` (Python 3.11+ + FastAPI/WebSocket + UI Web Moderna, Prioridad macOS Apple Silicon)

- **Estado:** Aceptado (Fase 0)
- **Contexto:**
  - La auditoría de herramientas (`audit_tools.md`) demostró que **ninguna herramienta de escritorio existente funciona de forma nativa en macOS Apple Silicon** (`Lodolala/Stadia-Flasher` usa `powershell.exe`/`pnputil.exe`/`xinput1_4.dll`/WebView2; `KetsuMonda/Stadia-CFW-Studio` usa WinUI 3 + `hid.dll` + SetupAPI; `StadiaToolBox` y `StadiaLink` usan WPF + UMDF2; `stadia-pad-companion` usa Tauri + crate `windows`; `stadia-hub` usa ASP.NET/WPF + SetupAPI/WinRT).
  - Incluso los flashers web (`luigimannoni`, `ChristopherKlay`, `hazrpg`) funcionan en Chrome/macOS **solo** para firmware firmado o mandos ya `FR Blank`, porque Chromium WebHID bloquea el reporte overrun de `2047` bytes con Report ID `0xFF`.
  - En macOS Apple Silicon, `gomezluisj/stadia-controller-re/tools/boot_dtcm.py` confirma la ejecución mediante `hidapi` (`IOHIDDeviceSetReport`), aunque `audit_tools.md` señala que `IOUSBHIDDriver` reclama `1FC9:0135` y debe validarse en hardware el comportamiento de `hidapi` vs `sudo` + `libusb` para el reporte `0xFF` de `2047` bytes.
- **Decisión:**
  1. **Arquitectura unificada de herramientas en Python 3.11+ (`tools/`):**
     - **`suf-cli`:** CLI modular multiplataforma (macOS Apple Silicon `arm64`, Linux `x86_64`/`arm64`, Windows `x64`) usando `hidapi` y `pyusb` detrás de una capa de transporte desacoplada por plataforma.
     - **`SUF Studio`:** Servidor local `FastAPI` + `WebSocket` (enlazado exclusivamente a `127.0.0.1`) con interfaz web moderna bilingüe **ES/EN** servida en el navegador estándar del sistema (o contenedor ligero sin dependencias Win32/WebView2), integrando en una única herramienta:
       - Flasheo y recuperación dual-slot (`A`/`B`, comprobación previa obligatoria de slot inactivo no vacío, bloqueo de prefijos DVT tempranos `91`–`94`, verificación SHA-256, `GPR6=2` rollback).
       - Backup seguro FlexSPI (`flashReadFast32()` / `4B` con progreso real, cancelación limpia y borrado de parciales).
       - Diagnóstico SDP/HAB (`ERROR_STATUS` `0x0505`), `BuildInfo` (`0x747315A2`/`0x4786CD88`), inspector de reportes HID y `RateProbe` en vivo (Hz, mediana, jitter, paquetes perdidos).
       - Configurador de perfiles, zonas muertas, tasas de sondeo, LEDs y mapeo de botones.
  2. **Cero hacks de Gatekeeper o drivers permanentes en macOS:**
     - Ejecución limpia sin kexts de terceros ni desactivación de SIP/Gatekeeper; para el uso estándar de `18D1:9400`, `FR Blank` `1FC9:0135` y `15A2:0073` se emplea `hidapi` (`IOHIDManager`) sin privilegios elevados. En Windows se evita Zadig permanente usando `hidapi` en `FR Blank`/stock y solo elevación temporal con limpieza automática (`RunOnce`) si se requiere desbloqueo `SP/SE Blank`.
- **Consecuencias:**
  - *Positivas:* Paridad real desde el día 1 en macOS Apple Silicon (entorno principal de desarrollo), Linux y Windows sin mantener múltiples frontends nativos ni duplicar lógica de protocolo entre CLI y GUI.
  - *Negativas:* Requiere validar en hardware M-series la vía exacta (`hidapi` vs `libusb` elevado puntual) para el envío del paquete de `2047` bytes durante el desbloqueo inicial de mandos `SP Blank`.

---

## ADR-004: Prioridad de Audio USB UAC1 + Mitigación de Errata NXP RT1061 `ERR050101`

- **Estado:** Aceptado (Fase 0)
- **Contexto:**
  - `hathach/tinyusb` documenta en `src/common/tusb_mcu.h` (`lines 976-992`) la errata de silicio **`ERR050101`** activa por defecto en `MIMXRT1061_SERIES` / `1062_SERIES`: cuando un endpoint **Isochronous IN** está activo, un token IN en el mismo número de endpoint dirigido a otro dispositivo en el mismo hub USB puede desactivar (*unprime*) un endpoint OUT del dispositivo RT1061. La mitigación oficial en TinyUSB (`examples/device/uac2_headset/src/usb_descriptors.c`) consiste en asignar el endpoint Isochronous IN (micrófono) a un número de endpoint alto poco usado por otros dispositivos HID/hub, específicamente **`EP 0x87`**.
  - Además, el hardware del mando Stadia incluye el códec **`WM8904`** (`LPI2C1 0x1A` + `SAI1`), el detector de jack de 3.5 mm **`TS3A227E`** (`LPI2C1 0x3B`), y un límite físico de **`8` endpoints bidireccionales** (`EP0..EP7`) en el controlador ChipIdea HS (`TUP_DCD_ENDPOINT_MAX = 8`).
  - La auditoría de `Lodolala/Stadia-Xbox-Firmware` confirma la importancia práctica de no exponer interfaces de audio innecesarias cuando no hay auricular conectado (para evitar que el sistema operativo secuestre la salida de audio predeterminada), y la necesidad de privacidad en el micrófono.
- **Decisión:**
  1. **Audio USB Class 1.0 (`UAC1`) prioritario en modos USB compuestos:**
     - Implementar soporte **UAC1** (`TUD_AUDIO10_*` en `TinyUSB`, 48 kHz 16-bit estéreo salida + 48 kHz 16-bit mono entrada) para máxima compatibilidad sin drivers en Windows, macOS, Linux, consolas y dispositivos móviles.
     - Detección dinámica por hardware vía `TS3A227E` (`0x3B`): sin jack conectado -> descriptor USB solo Gamepad (sin interfaces de audio); jack de 3 polos -> Gamepad + Altavoz UAC1; jack de 4 polos -> Gamepad + Altavoz + Micrófono UAC1 (y configuración opcional para exponer micrófono integrado/UAC según perfil).
  2. **Asignación obligatoria de endpoints compatible con `ERR050101` (4 EPs de 8 disponibles):**
     - `EP 0x00` / `0x80`: Control.
     - `EP 0x81` / `0x01`: Gamepad (HID o XInput custom class driver).
     - `EP 0x02`: Audio Speaker **Isochronous OUT**.
     - `EP 0x87`: Audio Mic **Isochronous IN** (aislado en `EP7` para mitigar `ERR050101`).
  3. **Micrófono silenciado por defecto (*Mute by default*):**
     - Tanto el Feature Unit de UAC1 como la ganancia/ruta del códec `WM8904` arrancan con el micrófono en **MUTE** hasta activación explícita del usuario (botón dedicado o comando en `SUF Studio`), evitando captura de audio involuntaria.
- **Consecuencias:**
  - *Positivas:* Elimina fallos intermitentes de audio/desconexiones en hubs USB-C/Thunderbolt en macOS y PC causados por `ERR050101`, encaja holgadamente en los 8 endpoints del RT1061 y protege la privacidad del usuario.
  - *Negativas:* La re-enumeración USB al conectar/desconectar el jack de 3.5 mm produce una reconexión breve (~1–2 s), comportamiento ya esperado y validado en el hardware original.

---

## ADR-005: Endurecimiento de Seguridad para el Companion Wi-Fi Local Opcional

- **Estado:** Aceptado (Fase 0)
- **Contexto:**
  - Para usuarios que deseen mantener el modo Wi-Fi oficial de Gotham (`ota.316382` en Slot B bajo Track 2) conectado a un receptor local compatible con el protocolo de `jkfran/stadiacast` (`MIT`), la auditoría de seguridad (`audit_wifi_general.md` §1) identificó **7 debilidades críticas** en la implementación de referencia de `stadiacast`:
    1. Bind por defecto a `0.0.0.0` en todos los servicios (`:443`, `:80`, `:8008`, `:53`, `:123`, UDP `40000+`).
    2. Cero autenticación de mandos (cualquier host en la LAN/hotspot puede suplantar o secuestrar una sesión).
    3. Plano de control HTTP/HTTPS sin autenticar (`/_status` filtra seriales, UUIDs, IPs y credenciales ICE/DTLS; `/_input`, `/_rumble`, `/_audio`, `/_start_game` aceptan peticiones de cualquier cliente alcanzable, con solo `127.0.0.1` en `/_mic` y `/_shutdown`).
    4. `rtc/endpoint.py` calcula `fingerprint_verified` en `_on_dtls_complete()`, pero **no corta la sesión DTLS/SRTP cuando hay mismatch de fingerprint**.
    5. DNS Sink (`:53`) expuesto globalmente si se enlaza en todas las interfaces.
    6. Uso de certificado GTS revocado estático (`identity.bin`) heredado del repo.
    7. Logs y capturas de tráfico/micrófono guardados en texto plano en disco (`captures/`).
- **Decisión:**
  Cualquier módulo **Wi-Fi Companion** opcional integrado o lanzado desde `SUF` (`tools/wifi-companion/`) deberá cumplir obligatoriamente las siguientes salvaguardas antes de considerarse estable:
  1. **Aislamiento de Red (Loopback + Allowlist):**
     - La API de control y UI web (`/_status`, `/_events`, `/_rumble`, `/_audio`, `/_mic`, `/_shutdown`) se enlaza **exclusivamente a `127.0.0.1`** (loopback).
     - Los puertos estrictamente requeridos por el mando (HTTPS `:443`, HTTP `:80/:8008`, DNS `:53`, SNTP `:123`, UDP `40000+`) se enlazan a la interfaz específica del hotspot/subred local configurada, **nunca a `0.0.0.0` de forma indiscriminada**, con lista de IPs permitidas (*allowlist* de la subred del mando) y sin exposición a Internet.
  2. **Verificación Estricta de Fingerprint DTLS (`Fail-Closed`):**
     - Si el fingerprint del certificado DTLS recibido en el handshake no coincide con el fingerprint SDP anunciado por el mando, el receptor **aborta inmediatamente la sesión DTLS/SRTP** y registra el evento de seguridad; nunca continúa en modo permisivo.
  3. **Plano de Control Local Autenticado:**
     - Toda acción sobre el plano de control local requiere token efímero por sesión (generado al iniciar el companion) y validación estricta de origen `127.0.0.1`.
  4. **Privacidad y Almacenamiento Mínimo:**
     - Deshabilitada por defecto la grabación en disco de trazas protobuf (`captures/`) y de audio del micrófono (`--mic-record`), así como la persistencia de tokens en claro.
     - Se recuerda que la red Wi-Fi dedicada del mando Stadia requiere WPA2-Personal AES sin PMF (`wpa_auth=7`, `wpa_cipher=4`), por lo que debe aislarse en una red/hotspot local de confianza o VLAN dedicada.
- **Consecuencias:**
  - *Positivas:* Elimina la superficie de ataque en redes locales compartidas, impide el secuestro silencioso de sesiones WebRTC/DTLS y evita fugas de audio o telemetría del mando.
  - *Negativas:* Impide el control remoto del receptor desde otro equipo en la LAN salvo que el usuario configure explícitamente un túnel autenticado hacia `127.0.0.1`.
