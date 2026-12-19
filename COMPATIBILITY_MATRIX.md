# COMPATIBILITY_MATRIX — Matriz de Compatibilidad por Plataforma y Aplicación

> [!IMPORTANT]
> **Criterio de estado:** El estado actual de **SUF** es `NOT_TESTED` / `BLOCKED` (`B-001`) hasta probarse en hardware real. Cuando existe referencia verificada o reportada en proyectos base auditados (`stadia-controller-re`, `Lodolala`, `rinkehorb`, `wxl0055`, `stadiacast`, `stadiacast-esp32`, `Stadia-CFW-Studio`), se indica explícitamente como `UPSTREAM_VERIFIED` o `UPSTREAM_REPORTED` en las notas, sin atribuir `PASS_HARDWARE` al firmware propio.

---

## 1. Plataformas P0 (Prioridad Crítica)

| Plataforma / Destino | Prioridad | Reconocimiento | Emparejamiento | Entradas | Vibración | Reconexión | Batería | Suspensión | Audio USB | Micrófono | Estabilidad | Estado actual | Notas técnicas verificadas |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| **Windows 10 / 11** | P0 | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `BLOCKED` (`B-001`) | `UPSTREAM_REPORTED`: XInput (`045E:02F0`/`02B2` + MS OS) + UAC 3.5 mm driverless; BLE `045E:0B13` con vibración dual; nota `1025 B` limit en `hidclass` para SDP overrun (requiere WinUSB temporal). |
| **macOS Apple Silicon** | P0 | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `BLOCKED` (`B-001`) | `UPSTREAM_VERIFIED` en `stadia-controller-re`: `nxp-sdp-overrun` vía `hidapi` + Classic BT Switch Pro (`057E:2009`, SDP paginado 256 B, rumble, batería, suspensión `STOP`). Pendiente validar `SET_REPORT` 2047 B y UAC en M1 Pro local. |
| **macOS Intel** | P0 | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | Mismo stack `IOHIDManager` / `IOBluetooth` que Apple Silicon; requiere compilación universal `x86_64` para herramientas si se distribuye. |
| **iPhone (iOS)** | P0 | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `UNSUPPORTED` | `UNSUPPORTED` | `NOT_TESTED` | `NOT_TESTED` | `UPSTREAM_REPORTED`: BLE Xbox Series (`045E:0B13`) soportado; USB XInput (`045E:02F0`) **no** soportado en iOS (requeriría modo HID/DS4 o MFi por cable). |
| **iPad (iPadOS)** | P0 | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `UPSTREAM_REPORTED`: BLE Xbox Series (`045E:0B13`) soportado; por USB-C funciona HID estándar/DS4/Switch, mientras XInput USB falla en iOS/iPadOS. |
| **Apple TV (tvOS)** | P0 | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `UNSUPPORTED` | `UNSUPPORTED` | `NOT_TESTED` | `NOT_TESTED` | Objetivo BLE Xbox Series (`045E:0B13`) o DualShock 4 (`054C:09CC`) soportado nativamente por `GCController` en tvOS. |
| **Android** | P0 | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `UPSTREAM_REPORTED`: USB `045E:02F0` + BLE `045E:0B13` funcionan; en stock BLE puede requerir re-emparejar si no se gestionan claves LTK/IRK correctamente. |
| **Android TV** | P0 | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `UPSTREAM_REPORTED`: `xpad` de Android TV exige VID/PID conocidos (`045E:028E`, evitar `1209:9401`); co-op USB requiere interfaces HID separadas (no multi-Report-ID). Soporte ATVV BLE en `Stadia-CFW-Studio`. |
| **Google TV** | P0 | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | Mismo comportamiento de kernel Android/ATVV que Android TV; objetivo voz ATVV BLE vía micrófono integrado (`WM8904`). |
| **Linux** | P0 | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `UPSTREAM_VERIFIED` (`hidraw` nativo permite 2047 B SDP overrun sin parche); `hid-google-stadiaff.c` (GPL-2.0+) da rumble USB/BLE a `18D1:9400`; XInput + UAC funciona con `xpad`. |
| **Steam (Desktop)** | P0 | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | Steam Input soporta Stadia (`18D1:9400`), XInput, Switch Pro (con giroscopio simulado/rumble HD) y DS4. |
| **Steam Deck (SteamOS)** | P0 | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | Basado en Arch Linux + Steam Input; requiere validar despertar BLE, audio USB-C en dock y modo multi-mando sin colisión de interfaces. |

---

## 2. Plataformas P1 (Prioridad Alta)

| Plataforma / Destino | Prioridad | Reconocimiento | Emparejamiento | Entradas | Vibración | Reconexión | Batería | Suspensión | Audio USB | Micrófono | Estabilidad | Estado actual | Notas técnicas verificadas |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| **Samsung Tizen (Smart TV)** | P1 | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `UNSUPPORTED` | `UNSUPPORTED` | `NOT_TESTED` | `NOT_TESTED` | `UPSTREAM_REPORTED` (`stadia-xbox-v4-mod`): exige MS Manufacturer Data (`06 FF 06 00 03 00 80`) en `ADV_IND`, nombre `"Xbox Wireless Controller"`, DIS `"Microsoft"`/`"1914"`, y `Write Without Response` en `0x2A4C`/`0x2A4E`. **Limitación conocida**: requiere re-emparejar (`Stadia + Y`) tras apagar el mando. |
| **LG webOS (Smart TV)** | P1 | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `UNSUPPORTED` | `UNSUPPORTED` | `NOT_TESTED` | `NOT_TESTED` | Objetivo perfil BLE Xbox Series (`045E:0B13`) o HID estándar; requiere validación real de política GATT de webOS. |
| **NVIDIA Shield** | P1 | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `UPSTREAM_REPORTED` (`stadiacast-esp32` #8): Shield TV Pro bloquea VID/PID desconocidos en `xpad` y fusiona jugadores con múltiples Report IDs. Solución: usar `045E:028E` o interfaces HID/DS4 separadas por jugador. |
| **Amazon Fire TV** | P1 | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | Fire OS (Android): objetivo BLE Xbox Series (`045E:0B13`) y perfil Luna/HID. |
| **ChromeOS** | P1 | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | Soporta WebHID/WebUSB (para flasher oficial/firmado), HID USB/BLE Stadia y XInput. |
| **Nintendo Switch** | P1 | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `UNSUPPORTED` | `UNSUPPORTED` | `NOT_TESTED` | `NOT_TESTED` | `UPSTREAM_REPORTED`: Perfil Switch Pro (`057E:2009`) USB y Classic BT exige handshake `0x80`/`0x81`, ACK subcmd `0x01` (evita pánico Horizon `2162-0002`), SPI virtual `0x6000–0x60AF` (`0x603D`/`0x6086`/`0x6098`) y respuesta MCU `0x21` + CRC-8. |
| **Nintendo Switch 2** | P1 | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `UNSUPPORTED` | `UNSUPPORTED` | `NOT_TESTED` | `NOT_TESTED` | `UPSTREAM_VERIFIED` (`stadia-controller-re` Classic BT): requiere `Auth=0x04`, Link Policy `0x080F = 0x0005` (Role Switch + Sniff), eco MTU L2CAP, y bloques SPI `0x603D`/`0x6086`/`0x6098`. |

---

## 3. Plataformas P2 (Secundarias y Específicas)

| Plataforma / Destino | Prioridad | Reconocimiento | Emparejamiento | Entradas | Vibración | Reconexión | Batería | Suspensión | Audio USB | Micrófono | Estabilidad | Estado actual | Notas técnicas verificadas |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| **Raspberry Pi (RPi OS / RetroPie)** | P2 | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | Linux ARM (`xpad` / `hid-google-stadiaff` / BlueZ); relevante el ajuste `ERR050101` si se conecta a través del hub USB integrado de la Pi. |
| **Emuladores (Hardware / Consola Retro)** | P2 | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | Descriptores `GP2040-CE` (Switch/PS3/HID/XInput) y modo tasa 1000 Hz USB para baja latencia. |
| **Dispositivos USB HID genéricos** | P2 | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | Modo HID estándar sin controladores propietarios para compatibilidad universal plug-and-play. |
| **Cloud Gaming (Navegadores / Web)** | P2 | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | API W3C Gamepad en Chromium/Firefox/Safari con perfil Xbox BLE/USB, DS4 o Stadia HID. |

---

## 4. Aplicaciones de Streaming y Juego (P0–P2)

| Aplicación / Servicio | Categoría | Reconocimiento | Emparejamiento | Entradas | Vibración | Reconexión | Batería | Suspensión | Audio USB | Micrófono | Estabilidad | Estado actual | Notas técnicas verificadas |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| **PXPlay (PSPlay)** | Streaming | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | Requiere perfil DualShock 4 (`054C:09CC`) o Gamepad estándar con vibración y botón `Capture`/`Menu` mapeado. |
| **Steam (Remote Play / Link)** | Streaming | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | Soporta Stadia HID, XInput, Switch Pro y DS4 a través de Steam Input. |
| **Moonlight** | Streaming | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | Usa SDL_GameControllerDB; mejor compatibilidad con XInput (`045E:02F0` / `045E:028E`), Xbox BLE (`045E:0B13`) o DS4 (`054C:09CC`). |
| **GeForce NOW** | Cloud | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | Reconoce nativamente mandos Xbox (USB/BLE) y DualShock 4 en escritorio, móvil y Smart TVs (Samsung/LG). |
| **Xbox Cloud Gaming (xCloud)** | Cloud | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | **Distinto de consola Xbox física:** funciona vía navegador/app (PC, Mac, iOS, Android, Tizen, webOS, Fire TV) con perfil Xbox BLE (`045E:0B13`) o XInput USB. |
| **Amazon Luna** | Cloud | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | Soportado vía navegador / Fire TV con perfiles Xbox BLE/USB o HID estándar. |
| **Emuladores (RetroArch, Dolphin, PCSX2, Ryujinx, etc.)** | Emulación | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | `NOT_TESTED` | Mapeo directo vía XInput, SDL HID, Switch Pro o DS4; objetivo 1000 Hz USB. |

---

## 5. Plataformas Explícitamente Fuera de Alcance / No Soportadas

| Plataforma / Destino | Clasificación | Reconocimiento | Emparejamiento | Entradas | Vibración | Reconexión | Batería | Suspensión | Audio USB | Micrófono | Estabilidad | Estado actual | Razón técnica verificada |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| **PlayStation 5 nativa (juegos PS5 en consola)** | Fuera de alcance | `UNSUPPORTED` | `UNSUPPORTED` | `UNSUPPORTED` | `UNSUPPORTED` | `UNSUPPORTED` | `UNSUPPORTED` | `UNSUPPORTED` | `UNSUPPORTED` | `UNSUPPORTED` | `UNSUPPORTED` | `UNSUPPORTED` | **Fuera de alcance:** los juegos nativos de PS5 requieren autenticación criptográfica propietaria DualSense / dongles autorizados no reproducibles limpiamente en firmware independiente. |
| **Consola física Xbox One / Xbox Series X\|S (nativa)** | No soportada | `UNSUPPORTED` | `UNSUPPORTED` | `UNSUPPORTED` | `UNSUPPORTED` | `UNSUPPORTED` | `UNSUPPORTED` | `UNSUPPORTED` | `UNSUPPORTED` | `UNSUPPORTED` | `UNSUPPORTED` | `UNSUPPORTED` | **`UNSUPPORTED` (autenticación propietaria):** las consolas Xbox One / Series X\|S físicas exigen chip de seguridad/protocolo propietario Xbox Wireless / GIP autenticado (a diferencia de **Xbox Cloud Gaming**, que sí funciona en TVs/PC/móviles mediante perfiles BLE/XInput estándar). |
