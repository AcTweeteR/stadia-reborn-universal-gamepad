# SUF Mode & Platform Activation Guide / Guía de Activación de Modos

🌐 **[🇬🇧 English](#english)** · **[🇪🇸 Español](#español)**

---

<a id="english"></a>

## 🇬🇧 English

All 5 controller profiles are compiled into `suf-xip.bin` (`v0.9.0-alpha`). You can activate any mode directly on the controller with a **boot button combo** (hold the buttons while plugging in USB or powering on) or switch live inside **SUF Studio** (`00 · All-in-One Wizard` → Step 4).

### 1. Platform & Mode Cheat Sheet

| Target Platform | Recommended Mode | Boot Combo (hold at power-on / plug-in) | USB Identity | Bluetooth Mode & Name | Validation Status |
|---|---|---|---|---|---|
| **Windows 10 / 11, Steam, Steam Deck, Xbox Cloud Gaming** | **Xbox / XInput** *(default)* | **`Stadia + A`** | `045E:02F0` (`Xbox Controller`, 1000 Hz) | BLE HOGP — `"Xbox Wireless Controller"` | USB `PASS_HARDWARE` (macOS); Windows/BT `PASS_AUTOMATED` (pending physical test) |
| **Apple (macOS, iPhone, iPad, Apple TV / tvOS)** | **Xbox / XInput** or **Universal HID** | **`Stadia + A`** *(or **`Stadia + L1`**)* | `045E:02F0` / `1209:945F` (1000 Hz) | BLE HOGP — `"Xbox Wireless Controller"` / `"SUF Universal Gamepad"` | macOS USB `PASS_HARDWARE`; iOS/iPadOS/tvOS & BT `PASS_AUTOMATED` |
| **Android, Android TV, Google TV, Fire TV, Smart TVs (Tizen / webOS)** | **Xbox / XInput** or **Universal HID** | **`Stadia + A`** *(or **`Stadia + L1`**)* | `045E:02F0` / `1209:945F` | BLE HOGP — `"Xbox Wireless Controller"` / `"SUF Universal Gamepad"` | `PASS_AUTOMATED` (pending physical test) |
| **Nintendo Switch / Switch 2** | **Switch Pro** | **`Stadia + B`** | `057E:2009` (`Pro Controller` + `0x80/0x81` handshake) | BT Classic HID — `"Pro Controller"` | `PASS_AUTOMATED` (pending physical test on console) |
| **PXPlay / PS Remote Play / PC / Android / macOS (DS4 apps)** | **DualShock 4 (`DS4`)** | **`Stadia + X`** | `054C:09CC` (`Wireless Controller`) | BT Classic HID — `"Wireless Controller"` | `PASS_AUTOMATED` (pending physical test) |
| **Linux, ChromeOS, Raspberry Pi, Emulators, Stock Stadia apps** | **Google Stadia** or **Universal HID** | **`Stadia + Y`** *(or **`Stadia + L1`**)* | `18D1:9400` / `1209:945F` | BT Classic / BLE | `PASS_AUTOMATED` (macOS USB `PASS_HARDWARE`) |
| **Native Xbox One / Series X\|S Consoles** | ❌ Not supported natively | — | — | — | `UNSUPPORTED` (Microsoft proprietary auth) |
| **Native PS5 / PS4 Consoles** | ❌ Not supported natively | — | — | — | `UNSUPPORTED` (Sony proprietary auth; use DS4 mode with PXPlay/Remote Play instead) |

> **Bluetooth requirement:** Real Bluetooth requires your controller's locally extracted `bcm43458f.hcd` injected into Flash slot `0x080000` (done automatically by **SUF Studio Step 3 + Step 5** without needing any compiler).

### 2. In-Session & Recovery Shortcuts

| Action | Button Combination | When to Press |
|---|---|---|
| **Switch Bluetooth host slot (`0 / 1 / 2 / 3`)** | **`Stadia + A / B / X / Y`** | While controller is running |
| **Cycle USB profile live** | **Hold `Capture`** (long press, configurable in Studio) | While connected over USB |
| **Factory Reset SUF settings** | **`Stadia + Options (...) + Menu (≡)`** | Hold while powering on / plugging USB |
| **Boot back into Stock Google Slot B (`18D1:9400`)** | **`Stadia + Capture + L1 + R1`** | Hold while powering on / plugging USB |
| **Enter NXP SDP Recovery (`1FC9:0135`)** | **`Options (...) + Assistant + A + Y`** (2 s) | Hold while plugging USB (or after holding `...` on plug-in) |

---

<a id="español"></a>

## 🇪🇸 Español

Los 5 perfiles de mando vienen compilados en `suf-xip.bin` (`v0.9.0-alpha`). Puedes activar cualquier modo directamente desde el mando con una **combinación de botones al encender/enchufar** o cambiarlo en vivo desde **SUF Studio** (`00 · Asistente Todo-en-Uno` → Paso 4).

### 1. Tabla de Activación por Plataforma y Modo

| Plataforma objetivo | Modo recomendado | Combinación al arrancar / enchufar | Identidad USB | Modo y nombre Bluetooth | Estado de verificación |
|---|---|---|---|---|---|
| **Windows 10 / 11, Steam, Steam Deck, Xbox Cloud Gaming** | **Xbox / XInput** *(por defecto)* | **`Stadia + A`** | `045E:02F0` (`Xbox Controller`, 1000 Hz) | BLE HOGP — `"Xbox Wireless Controller"` | USB `PASS_HARDWARE` (macOS); Windows/BT `PASS_AUTOMATED` (pendiente prueba física) |
| **Apple (macOS, iPhone, iPad, Apple TV / tvOS)** | **Xbox / XInput** o **Universal HID** | **`Stadia + A`** *(o **`Stadia + L1`**)* | `045E:02F0` / `1209:945F` (1000 Hz) | BLE HOGP — `"Xbox Wireless Controller"` / `"SUF Universal Gamepad"` | macOS USB `PASS_HARDWARE`; iOS/iPadOS/tvOS y BT `PASS_AUTOMATED` |
| **Android, Android TV, Google TV, Fire TV, Smart TV (Tizen / webOS)** | **Xbox / XInput** o **Universal HID** | **`Stadia + A`** *(o **`Stadia + L1`**)* | `045E:02F0` / `1209:945F` | BLE HOGP — `"Xbox Wireless Controller"` / `"SUF Universal Gamepad"` | `PASS_AUTOMATED` (pendiente prueba física) |
| **Nintendo Switch / Switch 2** | **Switch Pro** | **`Stadia + B`** | `057E:2009` (`Pro Controller` + handshake `0x80/0x81`) | BT Classic HID — `"Pro Controller"` | `PASS_AUTOMATED` (pendiente prueba física en consola) |
| **PXPlay / PS Remote Play / PC / Android / macOS (apps DS4)** | **DualShock 4 (`DS4`)** | **`Stadia + X`** | `054C:09CC` (`Wireless Controller`) | BT Classic HID — `"Wireless Controller"` | `PASS_AUTOMATED` (pendiente prueba física) |
| **Linux, ChromeOS, Raspberry Pi, Emuladores, apps Stadia** | **Google Stadia** o **Universal HID** | **`Stadia + Y`** *(o **`Stadia + L1`**)* | `18D1:9400` / `1209:945F` | BT Classic / BLE | `PASS_AUTOMATED` (macOS USB `PASS_HARDWARE`) |
| **Consolas Xbox One / Series X\|S nativas** | ❌ No soportado de forma nativa | — | — | — | `UNSUPPORTED` (autenticación propietaria de Microsoft) |
| **Consolas PS5 / PS4 nativas** | ❌ No soportado de forma nativa | — | — | — | `UNSUPPORTED` (autenticación propietaria de Sony; usa modo DS4 con PXPlay/Remote Play) |

> **Requisito para Bluetooth:** El Bluetooth real requiere inyectar el `bcm43458f.hcd` extraído localmente de tu propio mando en el hueco Flash `0x080000` (lo hace automáticamente **SUF Studio en los Pasos 3 y 5**, sin instalar compiladores).

### 2. Atajos en Caliente y Recuperación

| Acción | Combinación de botones | Cuándo pulsarla |
|---|---|---|
| **Cambiar ranura Bluetooth (`0 / 1 / 2 / 3`)** | **`Stadia + A / B / X / Y`** | Con el mando encendido |
| **Rotar perfil USB en vivo** | **Mantener `Capture`** (pulsación larga, configurable en Studio) | Conectado por USB |
| **Restaurar ajustes de fábrica SUF** | **`Stadia + Options (...) + Menu (≡)`** | Mantener al encender / enchufar USB |
| **Volver al firmware original de Google (Slot B `18D1:9400`)** | **`Stadia + Capture + L1 + R1`** | Mantener al encender / enchufar USB |
| **Entrar en modo recuperación NXP SDP (`1FC9:0135`)** | **`Options (...) + Assistant + A + Y`** (2 s) | Mantener al enchufar USB (o tras mantener `...` al conectar) |
