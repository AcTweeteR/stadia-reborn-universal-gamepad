# Stadia Universal Firmware (SUF) — `v0.9.0-alpha`

## 🇬🇧 English

### Highlights

- **All 5 Modes Implemented with Automatic Bluetooth Transport Selection (`suf-xip.bin`):**
  - **`Stadia + A`** *(default)* → **Xbox / XInput** (`045E:02F0` USB + **BLE HOGP** `"Xbox Wireless Controller"`) for Windows, Apple (macOS/iOS/iPadOS/tvOS), Android/Google TV/Fire TV, Smart TVs, Steam & Xbox Cloud Gaming.
  - **`Stadia + B`** → **Nintendo Switch Pro** (`057E:2009` USB + **BT Classic** `"Pro Controller"`) for Nintendo Switch / Switch 2, macOS, PC, Steam & Android.
  - **`Stadia + X`** → **DualShock 4 (`DS4`)** (`054C:09CC` USB + **BT Classic** `"Wireless Controller"`) for PXPlay / PS Remote Play, PC, Steam, Android & macOS.
  - **`Stadia + Y`** → **Google Stadia Original** (`18D1:9400` USB + **BT Classic** `"Stadia Controller"`) for PC, Linux, Steam, Android & ChromeOS.
  - **`Stadia + L1`** → **Universal HID** (`1209:945F` USB + **BLE HOGP** `"SUF Universal Gamepad"`) for Apple, Linux, Windows, Android, Raspberry Pi & Emulators.
  - *(Native Xbox One/Series and native PS5/PS4 consoles are excluded due to proprietary hardware authentication.)*
- **On-Controller Recovery Combos Wired in `suf-xip.bin`:**
  - `Stadia + Capture + L1 + R1` at boot → switches cleanly back to **Stock Google Slot B (`SRC_GPR7 = 0x02`)**.
  - `Options + Assistant + A + Y` at boot → jumps to **NXP SDP (`1FC9:0135`)**.
  - `Stadia + Options + Menu` at boot → Factory Reset.
- **Built-in Mode Activation Guide (`MODES.md` + `SUF Studio` Step 6 + `LEEME.md` inside macOS/Windows zips):**
  - Full bilingual (`EN → ES`) mode activation cheat sheet inside both the repository and the All-in-One desktop apps (`SUF-Studio-macOS-arm64.zip` + `SUF-Studio-Windows-x64.zip`).
- **Zero Proprietary Blobs:** 100% MIT open-source distribution (`hygiene_check.py` passing); local Bluetooth `.hcd` is extracted from the user's own controller and injected automatically at `0x080000` without needing any compiler.

---

## 🇪🇸 Español

### Novedades

- **Los 5 modos implementados con selección automática de transporte Bluetooth (`suf-xip.bin`):**
  - **`Stadia + A`** *(defecto)* → **Xbox / XInput** (`045E:02F0` USB + **BLE HOGP** `"Xbox Wireless Controller"`) para Windows, Apple (macOS/iOS/iPadOS/tvOS), Android/Google TV/Fire TV, Smart TVs, Steam y Xbox Cloud Gaming.
  - **`Stadia + B`** → **Nintendo Switch Pro** (`057E:2009` USB + **BT Classic** `"Pro Controller"`) para Nintendo Switch / Switch 2, macOS, PC, Steam y Android.
  - **`Stadia + X`** → **DualShock 4 (`DS4`)** (`054C:09CC` USB + **BT Classic** `"Wireless Controller"`) para PXPlay / PS Remote Play, PC, Steam, Android y macOS.
  - **`Stadia + Y`** → **Google Stadia Original** (`18D1:9400` USB + **BT Classic** `"Stadia Controller"`) para PC, Linux, Steam, Android y ChromeOS.
  - **`Stadia + L1`** → **Universal HID** (`1209:945F` USB + **BLE HOGP** `"SUF Universal Gamepad"`) para Apple, Linux, Windows, Android, Raspberry Pi y Emuladores.
  - *(Consolas nativas Xbox One/Series y PS5/PS4 excluidas por autenticación propietaria.)*
- **Recuperación por botones integrada en `suf-xip.bin`:**
  - `Stadia + Capture + L1 + R1` al arrancar → vuelve limpiamente a **Google Slot B (`SRC_GPR7 = 0x02`)**.
  - `Options + Assistant + A + Y` al arrancar → entra en **NXP SDP (`1FC9:0135`)**.
  - `Stadia + Options + Menu` al arrancar → Factory Reset.
- **Guía de activación de modos integrada (`MODES.md` + Paso 6 en `SUF Studio` + `LEEME.md` dentro de los zips de macOS y Windows):**
  - Hoja de referencia bilingüe (`EN → ES`) disponible tanto en el repositorio como dentro de las apps Todo-en-Uno (`SUF-Studio-macOS-arm64.zip` y `SUF-Studio-Windows-x64.zip`).
- **Cero binarios propietarios:** distribución 100 % open-source MIT (`hygiene_check.py` en verde); el `.hcd` Bluetooth se extrae del propio mando del usuario y se inyecta automáticamente en `0x080000` sin instalar compiladores.
