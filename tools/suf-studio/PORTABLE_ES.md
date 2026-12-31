# SUF Studio All-in-One (macOS Apple Silicon & Windows x64) — v0.9.0-alpha

## 🇬🇧 English — Quick Start & Mode Activation

1. **Unzip the entire folder** and launch **`SUF Studio.app`** (macOS) or **`SUF Studio.exe`** / **`Start-SUF-Studio-USB.bat`** (Windows).
2. Open tab **`00 · All-in-One Wizard`**:
   - **Step 1 (SDP):** Unplug USB → hold **`...` (Options)** while plugging USB in → hold **`...` + Assistant + A + Y** for 2 s → click **Detect**.
   - **Step 2 (RAM):** Click **Boot SUF in RAM** (100% reversible).
   - **Step 3 (Backup + `.hcd`):** Click **NOR Backup + Extract Bluetooth (`.hcd`)** to save your private flash backup and extract `bcm43458f.hcd` locally.
   - **Step 4 (Live Profile):** Test any USB profile live at `1000 Hz`.
   - **Step 5 (Persistent Install):** Type `REOPEN` (first time only if `HAB=CLOSED`, requires external `nxp-sdp-overrun`), then type `FLASH_SLOT_A` and click **Flash Slot A + Bluetooth** (flashes `suf-xip.bin` + injects your local `.hcd` with CRC-32 & SHA-256 verification and reboots autonomously; Stock Google Slot B remains untouched).
3. **Mode Activation Button Combos** (hold while powering on / plugging USB):
   - **`Stadia + A`** *(default)* → **Xbox / XInput** (`045E:02F0` · BLE `"Xbox Wireless Controller"`) — Windows, Apple (macOS/iOS/iPadOS/tvOS), Android/Google TV/Fire TV, Smart TVs, Steam, Xbox Cloud Gaming.
   - **`Stadia + B`** → **Nintendo Switch Pro** (`057E:2009` · BT Classic `"Pro Controller"`) — Nintendo Switch / Switch 2, macOS, PC, Steam, Android.
   - **`Stadia + X`** → **DualShock 4 (`DS4`)** (`054C:09CC` · BT Classic `"Wireless Controller"`) — PXPlay / PS Remote Play, PC, Steam, Android, macOS.
   - **`Stadia + Y`** → **Google Stadia Original** (`18D1:9400` · BT Classic `"Stadia Controller"`) — PC, Linux, Steam, Android, ChromeOS.
   - **`Stadia + L1`** → **Universal HID** (`1209:945F` · BLE `"SUF Universal Gamepad"`) — Apple, Linux, Windows, Android, Raspberry Pi, Emulators.
   - **Live:** `Stadia + A/B/X/Y` switches Bluetooth host slot (`0..3`) · Long-press `Capture` cycles USB profile.
   - **Recovery at boot:** `Stadia + Options + Menu` = Factory Reset · `Stadia + Capture + L1 + R1` = Boot Stock Google Slot B · `Options + Assistant + A + Y` (2 s) = SDP Recovery.
   - **Note:** Native Xbox One/Series and native PS5/PS4 consoles are NOT supported (proprietary auth).

---

## 🇪🇸 Español — Inicio Rápido y Activación de Modos

1. **Descomprime toda la carpeta** y abre **`SUF Studio.app`** (macOS Apple Silicon) o **`SUF Studio.exe`** / **`Start-SUF-Studio-USB.bat`** (Windows x64).
2. En la pestaña **`00 · Asistente Todo-en-Uno`**:
   - **Paso 1 (SDP):** Desconecta USB → mantén **`...` (Options)** mientras conectas USB → mantén **`...` + Assistant + A + Y** 2 s → pulsa **Detectar**.
   - **Paso 2 (RAM):** Pulsa **Arrancar SUF en RAM** (100 % reversible).
   - **Paso 3 (Backup + `.hcd`):** Pulsa **Crear Backup + `.hcd`** para guardar copia privada de la Flash y extraer tu `bcm43458f.hcd` localmente.
   - **Paso 4 (Perfil en vivo):** Prueba cualquier perfil USB a `1000 Hz`.
   - **Paso 5 (Instalación persistente):** Escribe `REOPEN` (solo 1.ª vez si `HAB=CLOSED`, requiere `nxp-sdp-overrun` externo), luego escribe `FLASH_SLOT_A` y pulsa **Flashear Slot A + Bluetooth** (graba `suf-xip.bin` + inyecta tu `.hcd` local con verificación CRC-32 y SHA-256 y reinicia de forma autónoma; el respaldo Google de Slot B queda intacto).
3. **Combinaciones para activar cada modo** (mantener al encender o enchufar USB):
   - **`Stadia + A`** *(defecto)* → **Xbox / XInput** (`045E:02F0` · BLE `"Xbox Wireless Controller"`) — Windows, Apple (macOS/iOS/iPadOS/tvOS), Android/Google TV/Fire TV, Smart TV, Steam, Xbox Cloud Gaming.
   - **`Stadia + B`** → **Nintendo Switch Pro** (`057E:2009` · BT Classic `"Pro Controller"`) — Nintendo Switch / Switch 2, macOS, PC, Steam, Android.
   - **`Stadia + X`** → **DualShock 4 (`DS4`)** (`054C:09CC` · BT Classic `"Wireless Controller"`) — PXPlay / PS Remote Play, PC, Steam, Android, macOS.
   - **`Stadia + Y`** → **Google Stadia Original** (`18D1:9400` · BT Classic `"Stadia Controller"`) — PC, Linux, Steam, Android, ChromeOS.
   - **`Stadia + L1`** → **Universal HID** (`1209:945F` · BLE `"SUF Universal Gamepad"`) — Apple, Linux, Windows, Android, Raspberry Pi, Emuladores.
   - **En caliente:** `Stadia + A/B/X/Y` cambia de ranura Bluetooth (`0..3`) · Mantener `Capture` rota el perfil USB.
   - **Recuperación al arrancar:** `Stadia + Options + Menu` = Factory Reset · `Stadia + Capture + L1 + R1` = volver al firmware original Google (Slot B) · `Options + Assistant + A + Y` (2 s) = modo recuperación SDP.
   - **Nota:** Consolas nativas Xbox One/Series y PS5/PS4 no están soportadas (autenticación propietaria).
