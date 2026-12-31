# Stadia Reborn — Universal Gamepad (SUF)

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![CI](https://github.com/AcTweeteR/stadia-reborn-universal-gamepad/actions/workflows/ci.yml/badge.svg)](https://github.com/AcTweeteR/stadia-reborn-universal-gamepad/actions/workflows/ci.yml)
[![Version](https://img.shields.io/badge/version-0.9.0--alpha-orange.svg)](releases/v0.9.0-alpha/RELEASE_NOTES.md)
[![MCU](https://img.shields.io/badge/MCU-NXP%20i.MX%20RT1061%20(Cortex--M7)-007ACC.svg)](RUNTIME_INTEGRATION.md)

🌐 **Languages / Idiomas:** **[🇬🇧 English](#english)** · **[🇪🇸 Español](#español)**

---

<a id="english"></a>

## 🇬🇧 English

**Stadia Universal Firmware (SUF)** is an **MIT-licensed** open-source project aimed at turning the **Google Stadia Controller (Model H2B)** into a modern, standalone, configurable, auditable, and license-clean universal gamepad — accompanied by its desktop/diagnostic console (**SUF Studio**), its command-line engine (**`suf-cli`**), and a cross-platform virtual gamepad bridge (**`pad_bridge.py`**).

> **Contributions are warmly welcome!** Whether you have a Stadia Controller sitting in a drawer, expertise in embedded systems (`NXP i.MX RT1061` / ARM Cortex-M7 / TinyUSB), Bluetooth (`BCM43458F`), USB Audio (`UAC2` / `WM8904`), cross-platform tooling (macOS / Linux / Windows), or simply want to run safe read-only USB diagnostics and share anonymized observations, check out [How to Contribute](#-how-to-contribute-everyone-is-welcome) and [CONTRIBUTING.md](CONTRIBUTING.md).

### ⬇️ One-Click Download (All-in-One App for macOS & Windows)

**You do NOT need to install Python, Homebrew, or ARM compilers.** Download the portable All-in-One bundle from **[GitHub Releases](https://github.com/AcTweeteR/stadia-reborn-universal-gamepad/releases)** (`SUF Studio` with **100% Guided All-in-One Wizard** + zero-compiler Bluetooth `.hcd` injector + mode activation cheat sheet + virtual gamepad bridge + `suf-cli` + compiled `0.9.0-alpha` firmware images + licenses):

| Platform | Download | How to Run |
|---|---|---|
| **macOS (Apple Silicon `arm64`)** | `SUF-Studio-macOS-arm64.zip` | Unzip and open **`SUF Studio.app`** (native WebKit window — choose *Simulate* or *USB Diagnostics*). |
| **Windows (`x64`)** | `SUF-Studio-Windows-x64.zip` | Unzip and double-click **`SUF Studio.exe`** (or **`Start-SUF-Studio-Simulator.bat`** / **`Start-SUF-Studio-USB.bat`**). |

> **Advanced CLI / Virtual Bridge inside the All-in-One executable:** From Terminal / PowerShell inside the unzipped folder you can also run `"SUF Studio" --bridge --source usb` (or `--cli ...`) without installing Python.

### ✅ Current Status (`0.9.0-alpha`) & Zero-Compiler Persistent Hardware Bring-Up (`PASS_HARDWARE`)

> **Verified on real physical hardware (`PVT` unit `9B13**********` on macOS Apple Silicon):**
>
> - **Autonomous cold-boot from internal NOR Flash Slot A (`0x60040000`):** Verified through Google Bootloader A (`val_rc = 0`, `FIELD_RETURN` permanent `HAB = OPEN`, `SRC_GPR7` slot handoff, Cortex-M7 MPU + I/D-Cache cleanup, minimal 4-byte empty HAB 4.2 CSF header).
> - **Real Bluetooth Classic (`BCM43458F` on `LPUART3`) + `TRNG` with Zero-Compiler `.hcd` Injection:** Stock open-source MIT `suf-xip.bin` (`57,108 B`) reads the user's locally extracted `bcm43458f.hcd` (`53,450 B`) from dedicated Flash slot `0x60080000` (`HCD1` + IEEE CRC-32) injected automatically by SUF Studio, booting cleanly to **`bt_state = 4 (READY)` with `0` faults** directly from persistent NOR Flash — **no ARM compiler required**.
> - **Real 1000 Hz USB + Live Profiles + Telemetry:** Verified `992.31 Hz` (`1.000 ms` median, `0.019 ms` jitter), live USB profile switching (`045E:02F0` ↔ `1209:945F`), real `BQ2742X` battery telemetry (`3975 mV`, `32%`), centered 12-bit ADC sticks & Hall triggers, and software SDP reboot (`0xF7 -> 0x03`).
> - **Slot-A-only NOR Flasher (`0xFA`/`0xFB`) + Full SHA-256 Readback (`0xF9`):** Firmware C code hard-locks writes strictly to Slot A (`0x040000..0x7FFFFF`); `FCB` (`0x000000`), `Factory KVS`, `Bootloader A` (`0x800000`), and `Slot B` (`0x840000`, stock fallback) remain 100% untouched.
> - **Zero proprietary binaries:** This repository **never contains or redistributes** proprietary Google firmware (`bruce`, `gotham`), signed NXP flashloaders, Broadcom `.hcd` patchrams, or private keys (enforced in CI via `hygiene_check.py`). Each user extracts their own `.hcd` locally via SUF Studio's guided backup.

### 🎮 How to Activate Each Mode (Apple, PC, Android, Switch, DS4/PXPlay)

Hold the button combo while powering on / plugging USB (or switch live in **SUF Studio → Step 4**). See **[MODES.md](MODES.md)** for full details:

| Boot Combo | Mode | USB / Bluetooth | Target Platforms |
|---|---|---|---|
| **`Stadia + A`** *(default)* | **Xbox / XInput** | `045E:02F0` · BLE `"Xbox Wireless Controller"` | Windows, Apple (macOS/iOS/iPadOS/tvOS), Android/Google TV/Fire TV, Smart TVs, Steam, Xbox Cloud Gaming |
| **`Stadia + B`** | **Switch Pro** | `057E:2009` · BT Classic `"Pro Controller"` | Nintendo Switch / Switch 2, macOS, PC, Steam, Android |
| **`Stadia + X`** | **DualShock 4** | `054C:09CC` · BT Classic `"Wireless Controller"` | PXPlay / PS Remote Play, PC, Steam, Android, macOS |
| **`Stadia + Y`** | **Google Stadia** | `18D1:9400` · BT Classic `"Stadia Controller"` | PC, Linux, Steam, Android, ChromeOS |
| **`Stadia + L1`** | **Universal HID** | `1209:945F` · BLE `"SUF Universal Gamepad"` | Apple, Linux, Windows, Android, Raspberry Pi, Emulators |

- **Live shortcuts:** `Stadia + A/B/X/Y` switches Bluetooth host slot (`0..3`); long-press `Capture` cycles USB profile.
- **Boot recovery:** `Stadia + Options + Menu` = Factory Reset · `Stadia + Capture + L1 + R1` = boot back to Stock Google Slot B · `Options + Assistant + A + Y` (2s) = NXP SDP (`1FC9:0135`).
- **Not supported natively:** Physical Xbox One/Series and PS5/PS4 consoles (proprietary auth chips).

### ⚡ Real Measured USB Performance (`1000 Hz` / `1 ms`)

Measured directly on real `PVT` hardware over USB (`rate_probe.py`): **`992.31 Hz`** (`1.000 ms` median interval, **`0.019 ms` MAD jitter**):

| Controller (Stock USB) | USB Polling Rate | Interval | vs. Stadia Reborn (SUF) |
|---|---|---|---|
| **Stadia Reborn / SUF (measured)** | **`~1000 Hz`** (`992.3 Hz`, `0.019 ms` jitter) | **`1.0 ms`** | Reference |
| **Xbox Series X\|S / Xbox One (official)** | `125 Hz` | `8.0 ms` | **8× faster USB polling** |
| **Nintendo Switch Pro Controller** | `125–250 Hz` | `4.0–8.0 ms` | **4–8× faster USB polling** |
| **Stock Google Stadia Firmware** | `125–250 Hz` | `4.0–8.0 ms` | **4–8× faster USB polling** |
| **PlayStation DualSense / DS4 (stock PC)** | `250 Hz` *(PC-overclockable to `1000 Hz`)* | `4.0 ms` | **4× faster out of the box** |
| **Pro / eSports USB Controllers** | `1000 Hz` | `1.0 ms` | **Same 1000 Hz class** |

> **Technical note:** USB polling rate (`1000 Hz` / `1 ms`) measures transport cadence and jitter, not full end-to-end button-to-photon latency. Over **Bluetooth**, SUF runs at `~125 Hz` (`8 ms`) for wireless stability and battery life.

### ✨ Key Features

#### 1. Modular Bare-Metal Firmware (`firmware/` — C11, `MIMXRT1061`, MIT)

- **6 statically audited ARM Cortex-M7 firmware targets:**
  - `suf-xip.bin` / `suf-ram.bin` (**`default`**): full firmware with uncertified physical outputs disabled (*fail-closed*).
  - `suf-xip-integ.bin` / `suf-ram-integ.bin` (**`integration`**): lab integration build with the UAC2/SAI/eDMA/PWM call graph linked and verified.
  - `suf-xip-minimal.bin` / `suf-ram-minimal.bin` (**`minimal_usb`**): minimal USB reference and recovery build (`~30 KiB`).
- **5 native USB profiles on TinyUSB 0.17.0 (`250 / 500 / 1000 Hz`):**
  - **Xbox / XInput (`045E:02F0`)**: MS OS 1.0 and MS OS 2.0 (`XUSB10`) descriptors for driver-free enumeration without restrictive libraries (`libxsm3` excluded).
  - **Universal HID (`1209:945F`)**: standard 17-button HID gamepad with D-pad, 4 analog axes, and 2 analog triggers.
  - **Original Google Stadia (`18D1:9400`)**: full native Stadia HID format (Report ID `3` input, `4` battery telemetry, `5` dual rumble compatible with `hid-google-stadiaff`).
  - **Nintendo Switch Pro (`057E:2009`)**: USB `0x80`/`0x81` handshake, subcommands `0x01`/`0x02`/`0x10`/`0x21`/`0x3F`/`0x48`, emulated SPI reads `0x6000`/`0x6080`, and CRC-8.
  - **DualShock 4 (`054C:09CC`)**: standard HID descriptors and feature reports (`0x02`, `0x12`, `0xA3`, `0xF2`).
  - **Vendor HID Interface `0xFF53` (`0xF0–0xF8`)**: live 64-byte configuration and telemetry channel running alongside the active gamepad profile.
- **Dual-Mode Bluetooth Stack (Classic BR/EDR + BLE HOGP) for `BCM43458F` (`LPUART3`):**
  - Non-blocking bidirectional `HCI H4` transport, user-supplied local `.hcd` patchram loader (graceful `NO_HCD` fallback keeps USB 100% operational when absent), HCI event dispatcher, and ACL TX credit manager.
  - **Bluetooth Classic:** `L2CAP` + paginated `SDP` server (`ContinuationState`) + `HIDP` (Control `0x0011` / Interrupt `0x0013`) supporting **Switch Pro (`057E:2009`)** with HD Rumble-to-ERM translation and **Universal HID**.
  - **Bluetooth Low Energy (BLE):** `ADV_IND` + `SCAN_RSP` advertising, `ATT`/`GATT`, **HID over GATT (HOGP)**, Battery Service, Device Information Service, and **SMP** pairing (`AES-128`, `c1`, `s1`, deterministic `EDIV`/`Rand` verification) supporting **Xbox Series BLE (`045E:0B13`)** (with Samsung Tizen Smart TV `Manufacturer Specific Data`) and **Universal BLE**.
  - **Multi-host memory:** up to **4 saved pairing slots** (`suf_bt_slot_save` / `switch` / `clear`) with automatic key redaction in diagnostics.
- **USB Audio Class 2.0 (UAC2) & Codec Pipeline (`SAI1` / `eDMA` / `WM8904` / `TS3A227E`):**
  - DMA buffers placed in uncached `.ocram_dma` (`0x20200000`, required on `i.MX RT1061` where `USB_OTG1` DMA cannot access `DTCM`) and microphone ISO IN pinned to **`EP 0x87`** to mitigate silicon erratum **`ERR050101`**.
  - Bidirectional `48 kHz` pipeline (`USB Audio OUT → TinyUSB → UAC Bridge → PCM ring → SAI1/eDMA ping-pong → WM8904` and reverse capture path), TRRS jack detection (`TS3A227E`), and **microphone muted by default** behind a four-gate *fail-closed* authorization check with immediate buffer zeroing on revocation.
- **Advanced Input, Haptics, Power & Safe Storage Pipeline:**
  - Per-stick and Hall-trigger calibration, configurable deadzones (radial, axial, `RATE-B` square), response curves, per-axis sensitivity, **Precision (*Sniper*) mode**, 17-button remapping, short/long press macros on `Assistant` and `Capture`, and Tandem mode support.
  - Drivers for dual haptic motors (`FlexPWM4` + safety watchdog), battery fuel gauge/charger (`BQ2742X` / `BQ25601`), hardware-accurate `LP5562` LED modes (white, amber, red), `STOP` sleep, and a transactional journal (`journal` + `nor_store`) enforcing hard write guards over `FCB`, `Boot IVT`, `BEE Region 1`, and `Factory KVS`.

#### 2. SUF Studio (`tools/suf-studio/`)

- **Bilingual (English / Spanish), 100% offline local desktop/web console:** bound strictly to `127.0.0.1` (`FastAPI` + `CSP default-src 'self'` + `X-SUF-Studio` CSRF/Origin enforcement), zero external network requests or telemetry.
- **Native macOS Apple Silicon app (`SUF Studio.app`):** native **Swift + `WKWebView`** launcher (`Studio.swift`) with startup mode selection (**Simulate without controller** vs **USB Diagnostics**), ephemeral loopback port negotiation, and automatic engine lifecycle management.
- **Built-in tools:** live input monitor, 8-second read-only USB test for stock Stadia controllers (`18D1:9400`), sanitized macOS USB audio endpoint inspector, JSON profile editor/exporter, Bluetooth/Audio/Wi-Fi diagnostics, `IVT`/`BuildInfo` image inspector, and Wi-Fi security policy auditor.

#### 3. `suf-cli`, Virtual Gamepad Bridge & Local Utilities (`tools/`)

- **`suf-cli` (`tools/flasher/cli.py`):** device detection, status diagnostics, cryptographic image and manifest verification (`inspect`, `verify-manifest`), HID polling rate and jitter measurement (`rate-probe`), local `.hcd` extraction (`extract-hcd`), and SHA-256-verified local patching (`patch-stock`) on user-owned stock images.
- **`pad_bridge.py` (`tools/wifi-companion/pad_bridge.py`):** lightweight bridge translating stock Stadia USB HID reports (`18D1:9400`) or a local Stadiacast JSONL stream into XInput for **OpenJoystickDriver** (macOS), **`/dev/uinput`** (Linux), or **`ViGEmBus`/`vgamepad`** (Windows), automatically resetting to neutral if input stalls.
- **`suf_wifi_guard.py` (`tools/wifi-companion/suf_wifi_guard.py`):** hardened policy guard for local Slot B / Stadiacast Wi-Fi sessions (blocks `0.0.0.0` wildcard binds, enforces RFC1918 private subnets, *fail-closed* DTLS fingerprint checks, CSPRNG bearer token on loopback control plane, and `--no-capture` by default).

### 🗂️ Repository Layout

```text
Stadia-controller/
├── firmware/                  # Bare-metal C11 firmware for NXP i.MX RT1061 (MIT)
│   ├── core/                  # startup.c (IVT/BuildInfo/VTOR), main.c, cooperative runtime.c
│   ├── hardware/              # RT1061 registers, HAL, clocks, FlexPWM4, UART H4, SAI1/eDMA, TRNG
│   ├── linker/                # suf_xip.ld (0x60040000), suf_ram.ld (0x20000000), verify_layout.py
│   ├── usb/                   # TinyUSB config, 5 USB profiles, XInput MS OS 1.0/2.0, UAC2 (EP 0x87)
│   ├── bluetooth/             # HCI H4/Boot/Dispatch, ACL RX/TX, L2CAP, SDP, Classic HIDP, BLE HOGP+SMP
│   ├── audio/                 # audio_runtime, uac_bridge, pcm_stream, WM8904 and TS3A227E drivers
│   ├── profiles/              # XInput, Universal HID, Stadia, Switch Pro, DS4 & Vendor HID (0xF0..0xF8)
│   ├── input/                 # Calibration, deadzones, curves, precision mode, remapping, tandem
│   ├── haptics/               # Dual haptic engine + HD Rumble -> ERM conversion + watchdog
│   ├── power/                 # Battery (BQ2742X/BQ25601), LEDs (LP5562) & STOP sleep
│   ├── settings/              # CRC-32 schema, transactional journal v2 & protected nor_store
│   ├── recovery/              # Safe boot button combos & recovery mode decoder
│   └── wifi/                  # Controlled handoff to Slot B (SRC_GPR7)
├── third_party/tinyusb/       # TinyUSB 0.17.0 stack (MIT, with documented audio_device.c fix)
├── tools/
│   ├── flasher/               # suf-cli engine, NOR/serial safety guards, SDP & backup logic
│   ├── configurator/          # Python binary codec symmetrical to Vendor HID 0xF0..0xF8
│   ├── diagnostics/           # arm_linkage_audit.py, stadia_input.py, mac_audio.py, rate_probe.py
│   ├── firmware-builder/      # package_release.py, manifest.py, hygiene_check.py, extract_hcd.py, stock_patcher.py
│   ├── suf-studio/            # Loopback FastAPI server, EN/ES web UI & native macOS Swift/WebKit launcher
│   └── wifi-companion/        # pad_bridge.py (USB/Cast -> OJD/uinput/ViGEm), stadiacast_proto.py, suf_wifi_guard.py
├── tests/
│   ├── firmware/              # 16 host C test suites (210+ unit checks + ASan/UBSan + BT/Audio/Runtime sessions)
│   ├── tools/                 # Unit tests for suf-cli, Studio, JS monitor, virtual bridge & patchers
│   └── integration/           # End-to-end automated certification (ELF/BIN -> Flasher -> Manifests -> Hygiene)
└── releases/                  # Reproducible manifests, release notes, ARM linkage reports & SHA256SUMS
```

### 🛠️ For Developers (Build from Source)

#### 1. Prerequisites

- **Python 3.11+** (reference environment validated with **Python 3.13** and [`tools/requirements-audit.txt`](tools/requirements-audit.txt)).
- **Bare-metal ARM toolchain** (`arm-none-eabi-gcc` and `binutils`) + host C compiler (`clang` or `gcc`).
- **System USB/HID libraries** (`hidapi` and `libusb`) and **Node.js** (optional, for JS syntax/monitor checks).

On **macOS (Apple Silicon / Intel)** via Homebrew:

```bash
brew install arm-none-eabi-gcc hidapi libusb python@3.13 node
```

On **Ubuntu / Debian Linux**:

```bash
sudo apt-get update
sudo apt-get install -y build-essential gcc-arm-none-eabi binutils-arm-none-eabi \
  libhidapi-dev libusb-1.0-0-dev python3 python3-venv nodejs
```

#### 2. Clone & set up the Python environment

```bash
git clone https://github.com/AcTweeteR/stadia-reborn-universal-gamepad.git
cd stadia-reborn-universal-gamepad

python3 -m venv tools/.venv
tools/.venv/bin/pip install -r tools/requirements-audit.txt
```

#### 3. Build all 6 ARM firmware targets & run the full test suite

```bash
# 1) Compile all 6 ARM Cortex-M7 images, verify memory layout & run all 16 host C suites (with ASan/UBSan)
make -C firmware -j4 verify-layout host-test audit-test size

# 2) Statically audit the call graph and symbol reachability of all 6 ARM ELFs
tools/.venv/bin/python tools/diagnostics/arm_linkage_audit.py --check

# 3) Run the full Python & cross-layer integration test suite (100% deterministic)
tools/.venv/bin/python -m pytest -q tests/tools tests/integration

# 4) Check zero proprietary blobs & regenerate SHA-256-verified release images
tools/.venv/bin/python tools/firmware-builder/hygiene_check.py
tools/.venv/bin/python tools/firmware-builder/package_release.py
```

#### 4. Launch SUF Studio & `suf-cli`

```bash
# Open SUF Studio in full simulation mode (no controller required)
tools/.venv/bin/python tools/suf-studio/app.py --mock

# Open SUF Studio in read-only USB Diagnostic mode (with a stock Stadia controller plugged in via USB)
tools/.venv/bin/python tools/suf-studio/app.py

# Inspect a compiled firmware image against its cryptographic manifest via CLI
tools/.venv/bin/python -m tools.flasher.cli inspect releases/v0.5.0-alpha/suf-xip.bin \
  --manifest releases/v0.5.0-alpha/manifest.json
```

On **macOS Apple Silicon (`arm64`)**, you can also package the standalone native **`SUF Studio.app`** bundle (Swift `WKWebView` launcher + automated `--smoke` verification):

```bash
tools/.venv/bin/pip install -r tools/suf-studio/requirements-package.txt
tools/.venv/bin/python tools/suf-studio/build_macos.py dist/SUF-Studio-macOS
```

#### 5. Use a stock Stadia Controller today with the virtual gamepad bridge (`pad_bridge.py`)

Without modifying your controller's firmware, you can run an 8-second read-only USB check or forward its inputs to a virtual OS controller (`ojd` on macOS, `uinput` on Linux, `vigem` on Windows):

```bash
# Offline demo without hardware
tools/.venv/bin/python tools/wifi-companion/pad_bridge.py

# 8-second live read-only check from a stock USB Stadia Controller (18D1:9400)
tools/.venv/bin/python tools/wifi-companion/pad_bridge.py --source usb
```

See **[PUENTE_ES.md](PUENTE_ES.md)** and **[HARDWARE_VALIDATION_ES.md](HARDWARE_VALIDATION_ES.md)** for full instructions.

### 🤝 How to Contribute (Everyone Is Welcome!)

This repository brings scattered community breakthroughs together into an **open, modular, documented, and legally clean (MIT)** foundation. Anyone who wants to contribute is welcome — with or without a physical controller:

- **With a stock Stadia Controller (zero firmware changes, zero risk):**
  - Test `SUF Studio` **USB Diagnostics** and [`pad_bridge.py`](PUENTE_ES.md) across macOS, Linux, and Windows versions.
  - Share sanitized observation reports (no full serial numbers or voice recordings) using our Issue template.
- **Embedded Firmware & Hardware Bring-Up (`NXP i.MX RT1061`):**
  - Bench bring-up and verification of `SAI1`/eDMA (`WM8904` + `TS3A227E`), `TRNG` entropy for BLE pairing, `FlexSPI` NOR persistence in verified free sectors, and LE Secure Connections (`ECDH P-256`) — see **[REMAINING_WORK.md](REMAINING_WORK.md)**.
- **Protocols, Interoperability, UI & Documentation:**
  - Improvements to HID/XInput/Switch/DS4/BLE profiles, `SUF Studio` UX/accessibility, native packaging for Linux/Windows, and documentation translations.

Before opening a Pull Request, please read **[CONTRIBUTING.md](CONTRIBUTING.md)** (especially our golden rule: **never** upload proprietary Google/Broadcom binaries or code copied from unlicensed/copyleft/non-commercial repositories).

### 🙏 Credits, Acknowledgments & Community Projects

**Stadia Universal Firmware (SUF)** stands on the shoulders of awesome reverse engineering, documentation, and tooling created by the Stadia Controller and open-source gamepad communities. We gratefully credit every project from which we adapted permissive code, integrated components, or studied documented technical specifications (full legal details in **[NOTICE.md](NOTICE.md)** and **[LICENSE_AUDIT.md](LICENSE_AUDIT.md)**):

#### Permissive Code & Specifications Integrated or Adapted (`MIT` / `Apache-2.0`)

- **[`gomezluisj/stadia-controller-re`](https://github.com/gomezluisj/stadia-controller-re)** (*Luis Gomez Arraga* — `MIT`): cornerstone of bare-metal bring-up on `NXP i.MX RT1061`, verified pinout, `LPI2C1`/`LPI2C2`, `ADC1` + Hall sensors, `FlexPWM4` + `XBARA1`, `DTCM` boot (`stadia-ram-hello`), Bluetooth Classic Switch Pro stack (`bt_hid.h`), `STOP` power management / `BQ2742X` / `BQ25601`, and local `.hcd` / `IVT` / `KVS` tools.
- **[`hathach/tinyusb`](https://github.com/hathach/tinyusb)** (*Ha Thach & TinyUSB Contributors* — `MIT`): USB Device stack in `third_party/tinyusb/` (`dcd_ci_hs.c` for `MIMXRT1061`, HID and UAC2 `audio_device.c` with documented local interface descriptor lookup fix, and `ERR050101` mitigation).
- **[`jkfran/stadiacast`](https://github.com/jkfran/stadiacast)** (*Francisco Jimenez Cabrera & Stadiacast Contributors* — `MIT`): modules adapted under MIT ([`STADIACAST-LICENSE.txt`](tools/wifi-companion/STADIACAST-LICENSE.txt)) in `tools/wifi-companion/` (`cast_wire.py`, `cast_gamepad.py`, `cast_ojd_gamepad.py`, `cast_uinput_gamepad.py`, `cast_virtual_gamepad.py`, `cast_errors.py`) for the virtual gamepad bridge, plus Gotham local Wi-Fi/DTLS/SRTP/BLE protocol specifications.
- **[`GaryOderNichts/StadiaController`](https://github.com/GaryOderNichts/StadiaController)** (*GaryOderNichts* — `MIT`): pioneering research and `stadiatool` reference for `NXP ROM SDP` (`1FC9:0135`), flashloader protocol (`15A2:0073`), `FlexSPI` reads, and `FCB` structure.
- **[`OpenStickCommunity/GP2040-CE`](https://github.com/OpenStickCommunity/GP2040-CE)** (`MIT`) & **[`joypad-ai/joypad-os`](https://github.com/joypad-ai/joypad-os)** (`Apache-2.0` / `MIT`): multi-platform USB descriptor references (`XInput`, `Switch Pro`, `DualShock 4`, `Universal HID`) and `tud_xinput` class driver design on TinyUSB (strictly excluding `libxsm3` `LGPL-2.1`).
- **[`rinkehorb/stadia-rate-firmware`](https://github.com/rinkehorb/stadia-rate-firmware)** (*rinkehorb* — `MIT` code / `CC-BY-4.0` docs): deadzone math (`none/A/B/C`), radial/square geometries, and real-world 250/500/1000 Hz USB polling research.
- **[`kleinerluki/stadia-xbox-v4-mod`](https://github.com/kleinerluki/stadia-xbox-v4-mod)** (*kleinerluki* — `MIT`): verified Xbox BLE (`045E:0B13`) & Samsung Tizen Smart TV advertising parameters (`ADV_IND`, `SCAN_RSP`, GAP/DIS/GATT attributes), reactive `LP5562` LED modes, and Precision (*Sniper*) mode logic.
- **[`Lodolala/Stadia-Flasher`](https://github.com/Lodolala/Stadia-Flasher)** (*YUYEYU1412 / Lodolala* — `MIT` own server/UI): defensive pre-flash safety patterns (blocking early DVT `91`–`94` serials, verifying non-empty inactive slot, discarding partial backups, and Slot B recovery switching).
- **[`nobodon1956/StadiaRemote`](https://github.com/nobodon1956/StadiaRemote)** (*Stadia WiFi Kit Contributors* — `MIT` own scripts): documented offsets for the optional user-local `Gotham 316382` patcher (`patch-stock`).
- **[`JaimeDelgadoNaya/stadia-controller-research`](https://github.com/JaimeDelgadoNaya/stadia-controller-research)** (*JaimeDelgadoNaya* — `MIT`): verified dual-slot boot flow notes, `SRC_GPR7` (`0x400F8038`), and `hab_rvt` (`0x00200300`).
- **[`jfedor2/portable-gamepad-firmware`](https://github.com/jfedor2/portable-gamepad-firmware)** & **[`jfedor2/blue-wire-bridge`](https://github.com/jfedor2/blue-wire-bridge)** (*jfedor2* — `MIT`): compact Stadia/XUSB HID report structures and NXP ChipIdea EHCI VBUS detection reference.
- **[`Eiza-1/stadia-pad-companion`](https://github.com/Eiza-1/stadia-pad-companion)** (`MIT`), **[`BjornBrorsson/Stadia_Pico_PS5`](https://github.com/BjornBrorsson/Stadia_Pico_PS5)** (`MIT`), **[`imcmurray/stadiaController`](https://github.com/imcmurray/stadiaController)** (`MIT`), **[`larsenglund/stadia-s3-bridge`](https://github.com/larsenglund/stadia-s3-bridge)** (`MIT`), and **[`cappsyco/stadia-controller-reconnect`](https://github.com/cappsyco/stadia-controller-reconnect)** (`MIT`): decoupled core/UI architecture, input mapping, and web HID report inspection references.

#### Process-Isolated External Tools & Clean-Room Interoperability References (Zero Code Copied)

- **[`tchebb/nxp-sdp-overrun`](https://codeberg.org/tchebb/nxp-sdp-overrun)** (*Thomas Hebb* — `GPL-3.0-only`): `i.MX RT1061` BootROM SDP `ROMC` / `FIELD_RETURN` research. Never bundled or linked in SUF; strictly isolated as an optional user-installed external CLI subprocess when applicable (ADR-002).
- **Hardware datasheets, descriptors & clean-room community research:**
  - Public Stadia Controller USB descriptor capture published by **[Sainan](https://gist.github.com/Sainan/afe4a560b1b3b2fedf7d920a7e39dd19)** and Linux kernel `drivers/hid/hid-google-stadiaff.c` Report ID `5` rumble wire format.
  - **NXP MCUXpresso SDK (`MIMXRT1061`)** register definitions and official datasheets for **Cirrus Logic `WM8904`** and **Texas Instruments `TS3A227E`**.
  - Comparative protocol analysis, issue reports, and public interoperability findings from: `Lodolala/Stadia-Xbox-Firmware`, `TommyLiu06/Stadia-Xbox-Firmware`, `YUYEYU1412/Stadia-Xbox-Firmware`, `wxl0055/stadia-xbox-controller-firmware`, `erikb-lab/stadiacast-esp32`, `KetsuMonda/Stadia-CFW-Studio`, `4c304af/StadiaToolBox`, `4c304af/stadia-controller-reverse-engineering`, `aisk/WinStadia`, `minysito/StadiaLink`, `szninjacat/StadiaLink-Rev`, `ricardoquesada/bluepad32`, `Scalee/stadia-dongle`, and `danzig666/stadia-dongle-esp`.

### 📚 Technical Documentation Index

| Document | Contents |
|---|---|
| **[MODES.md](MODES.md)** | Complete bilingual guide to activating every mode (Apple, PC, Android, Switch, DS4/PXPlay) & recovery shortcuts. |
| **[VALIDACION_050.md](VALIDACION_050.md)** | Current `0.5.0-alpha` baseline, verified test metrics, physical limits & reproducible hashes. |
| **[PUENTE_ES.md](PUENTE_ES.md)** | Guide for using a stock controller via USB or local Stadiacast with `pad_bridge.py` (`OJD` / `uinput` / `ViGEm`). |
| **[HARDWARE_VALIDATION_ES.md](HARDWARE_VALIDATION_ES.md)** | Safe first-connection and read-only observation protocol on real hardware. |
| **[RUNTIME_INTEGRATION.md](RUNTIME_INTEGRATION.md)** | Cooperative `suf_runtime` architecture, `suf_board_ops_t` injection & fault isolation. |
| **[BLUETOOTH_RUNTIME.md](BLUETOOTH_RUNTIME.md)** | Classic (`SDP`/`HIDP`) + BLE (`HOGP`/`SMP`) Bluetooth stack, state machine & session tests. |
| **[AUDIO_RUNTIME.md](AUDIO_RUNTIME.md)** | UAC2 + `SAI1`/eDMA + `WM8904`/`TS3A227E` pipeline and *fail-closed* microphone privacy model. |
| **[ARM_LINKAGE_REPORT.md](ARM_LINKAGE_REPORT.md)** | Static symbol reachability audit and memory footprint of all 6 ARM ELFs. |
| **[HARDWARE_SAFETY.md](HARDWARE_SAFETY.md)** & **[RECOVERY.md](RECOVERY.md)** | `16 MiB` NOR flash protection map, early DVT serial guard & Slot B / SDP recovery. |
| **[LICENSE_AUDIT.md](LICENSE_AUDIT.md)** & **[NOTICE.md](NOTICE.md)** | Complete SPDX inventory, 4-zone legal architecture & zero-proprietary-blob policy. |
| **[REMAINING_WORK.md](REMAINING_WORK.md)** | Prioritized (`P0`–`P2`) roadmap for physical board bring-up and future enhancements. |
| **[CONTRIBUTING.md](CONTRIBUTING.md)** & **[SECURITY.md](SECURITY.md)** | Contributor guidelines, PR verification checklist & responsible security disclosure. |

---

<a id="español"></a>

## 🇪🇸 Español

**Stadia Universal Firmware (SUF)** es un proyecto *open source* bajo licencia **MIT** cuyo objetivo es convertir el **Google Stadia Controller (modelo H2B)** en un mando universal moderno, autónomo, configurable, auditable y respetuoso con las licencias libres — acompañado de su consola de escritorio/diagnóstico (**SUF Studio**), su motor de línea de comandos (**`suf-cli`**) y un puente de mando virtual multiplataforma (**`pad_bridge.py`**).

> **¡Las contribuciones son muy bienvenidas!** Si tienes un mando de Stadia en un cajón, experiencia en sistemas embebidos (`NXP i.MX RT1061` / ARM Cortex-M7 / TinyUSB), Bluetooth (`BCM43458F`), audio USB (`UAC2` / `WM8904`), desarrollo multiplataforma (macOS / Linux / Windows) o simplemente quieres probar las herramientas de diagnóstico de solo lectura y compartir resultados, consulta la sección [Cómo Contribuir](#-cómo-contribuir-bienvenida-toda-la-comunidad) y [CONTRIBUTING.md](CONTRIBUTING.md).

### ⬇️ Descarga Directa (Aplicación Todo-en-Uno para Mac y Windows)

**NO necesitas instalar Python, Homebrew ni compiladores ARM.** Descarga el paquete portátil Todo-en-Uno desde **[GitHub Releases](https://github.com/AcTweeteR/stadia-reborn-universal-gamepad/releases)** (incluye `SUF Studio` con **Asistente Todo-en-Uno 100 % Guiado** + inyector automático de `.hcd` Bluetooth sin compilador + guía de activación de modos + puente virtual + `suf-cli` + imágenes compiladas `0.9.0-alpha` + licencias):

| Plataforma | Descarga | Cómo Ejecutar |
|---|---|---|
| **macOS (Apple Silicon `arm64`)** | `SUF-Studio-macOS-arm64.zip` | Descomprime y abre **`SUF Studio.app`** (ventana nativa WebKit — elige *Simular sin mando* o *Diagnóstico USB*). |
| **Windows (`x64`)** | `SUF-Studio-Windows-x64.zip` | Descomprime y haz doble clic en **`SUF Studio.exe`** (o en **`Start-SUF-Studio-Simulator.bat`** / **`Start-SUF-Studio-USB.bat`**). |

> **Uso avanzado desde Terminal / PowerShell:** dentro de la carpeta descomprimida puedes lanzar también `"SUF Studio" --bridge --source usb` (o `--cli ...`) sin instalar Python.

### ✅ Estado Actual (`0.9.0-alpha`) e Instalación Persistente Sin Compilador (`PASS_HARDWARE`)

> **Verificado en hardware físico real (unidad `PVT` `9B13**********` en macOS Apple Silicon):**
>
> - **Arranque autónomo desde Flash NOR interna Slot A (`0x60040000`):** Validado a través de Google Bootloader A (`val_rc = 0`, `FIELD_RETURN` `HAB = OPEN` permanente, `SRC_GPR7`, limpieza de MPU y cachés I/D Cortex-M7, cabecera CSF vacía HAB 4.2 de 4 bytes).
> - **Bluetooth Classic real (`BCM43458F` en `LPUART3`) + `TRNG` con inyección `.hcd` sin compilador:** El binario open-source MIT `suf-xip.bin` (`57,108 B`) lee el `bcm43458f.hcd` (`53,450 B`) extraído localmente por el usuario desde el hueco Flash dedicado `0x60080000` (`HCD1` + CRC-32 IEEE) inyectado automáticamente por SUF Studio, arrancando hasta **`bt_state = 4 (READY)` con `0` fallos** directamente desde Flash NOR — **sin necesidad de instalar compilador ARM**.
> - **USB real a 1000 Hz + Perfiles en vivo + Telemetría:** Medido `992.31 Hz` (`1.000 ms` mediana, `0.019 ms` jitter), cambio de perfil en vivo (`045E:02F0` ↔ `1209:945F`), telemetría real de batería (`BQ2742X`, `3975 mV`, `32%`), sticks ADC 12-bit centrados y gatillos Hall, más reinicio software a SDP (`0xF7 -> 0x03`).
> - **Flasheador NOR exclusivo de Slot A (`0xFA`/`0xFB`) + Verificación SHA-256 (`0xF9`):** El código C bloquea estrictamente las escrituras a Slot A (`0x040000..0x7FFFFF`); `FCB` (`0x000000`), `Factory KVS`, `Bootloader A` (`0x800000`) y `Slot B` (`0x840000`, respaldo original) quedan 100 % intactos.
> - **Cero binarios propietarios:** Este repositorio **nunca contiene ni redistribuye** firmware propietario de Google (`bruce`, `gotham`), loaders firmados de NXP, patchrams `.hcd` de Broadcom ni claves privadas (verificado en CI mediante `hygiene_check.py`). Cada usuario extrae su propio `.hcd` localmente con el asistente de backup de SUF Studio.

### 🎮 Cómo Activar Cada Modo (Apple, PC, Android, Switch, DS4/PXPlay)

Mantén pulsada la combinación al encender o enchufar por USB (o cámbialo en vivo en **SUF Studio → Paso 4**). Guía completa en **[MODES.md](MODES.md)**:

| Combinación al arrancar | Modo | USB / Bluetooth | Plataformas objetivo |
|---|---|---|---|
| **`Stadia + A`** *(defecto)* | **Xbox / XInput** | `045E:02F0` · BLE `"Xbox Wireless Controller"` | Windows, Apple (macOS/iOS/iPadOS/tvOS), Android/Google TV/Fire TV, Smart TVs, Steam, Xbox Cloud Gaming |
| **`Stadia + B`** | **Switch Pro** | `057E:2009` · BT Classic `"Pro Controller"` | Nintendo Switch / Switch 2, macOS, PC, Steam, Android |
| **`Stadia + X`** | **DualShock 4** | `054C:09CC` · BT Classic `"Wireless Controller"` | PXPlay / PS Remote Play, PC, Steam, Android, macOS |
| **`Stadia + Y`** | **Google Stadia** | `18D1:9400` · BT Classic `"Stadia Controller"` | PC, Linux, Steam, Android, ChromeOS |
| **`Stadia + L1`** | **Universal HID** | `1209:945F` · BLE `"SUF Universal Gamepad"` | Apple, Linux, Windows, Android, Raspberry Pi, Emuladores |

- **Atajos en caliente:** `Stadia + A/B/X/Y` cambia de ranura Bluetooth (`0..3`); mantener `Capture` rota el perfil USB.
- **Recuperación al arrancar:** `Stadia + Options + Menu` = Factory Reset · `Stadia + Capture + L1 + R1` = volver al firmware original Google Slot B · `Options + Assistant + A + Y` (2s) = NXP SDP (`1FC9:0135`).
- **No soportado de forma nativa:** Consolas físicas Xbox One/Series y PS5/PS4 (autenticación propietaria).

### ⚡ Rendimiento USB Medido en Hardware Real (`1000 Hz` / `1 ms`)

Medido directamente en una unidad física `PVT` por USB (`rate_probe.py`): **`992.31 Hz`** (`1.000 ms` mediana, **`0.019 ms` jitter MAD**):

| Mando (por USB de serie) | Tasa de sondeo USB | Intervalo | vs. Stadia Reborn (SUF) |
|---|---|---|---|
| **Stadia Reborn / SUF (medido real)** | **`~1000 Hz`** (`992.3 Hz`, `0.019 ms` jitter) | **`1.0 ms`** | Referencia |
| **Xbox Series X\|S / Xbox One (oficial)** | `125 Hz` | `8.0 ms` | **8× más rápido en USB** |
| **Nintendo Switch Pro Controller** | `125–250 Hz` | `4.0–8.0 ms` | **4–8× más rápido en USB** |
| **Google Stadia original (stock)** | `125–250 Hz` | `4.0–8.0 ms` | **4–8× más rápido en USB** |
| **PlayStation DualSense / DS4 (stock PC)** | `250 Hz` *(overclockeable a `1000 Hz` en PC)* | `4.0 ms` | **4× más rápido de serie** |
| **Mandos Pro / eSports por cable** | `1000 Hz` | `1.0 ms` | **Misma liga `1000 Hz`** |

> **Nota técnica:** La frecuencia de sondeo USB (`1000 Hz` / `1 ms`) mide la cadencia y estabilidad del transporte, no la latencia total botón-a-fotón. Por **Bluetooth**, SUF opera a `~125 Hz` (`8 ms`) para equilibrar estabilidad inalámbrica y autonomía.

### ✨ Características Principales

#### 1. Firmware Bare-Metal Modular (`firmware/` — C11, `MIMXRT1061`, MIT)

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
  - Calibración individual de sticks y gatillos Hall, zonas muertas configurables (radial, axial, cuadrada estilo `RATE-B`), curvas de respuesta, sensibilidad por eje, **modo Precisión (*Sniper*)**, remapeo de los 17 botones, acciones de pulsación corta/larga en `Assistant` y `Capture` y soporte de modo Tándem.
  - Controladores para motores hápticos (`FlexPWM4` + watchdog de seguridad), combustible/carga de batería (`BQ2742X` / `BQ25601`), modos de LED `LP5562` fieles al hardware físico (blanco, ámbar y rojo), suspensión `STOP` y diario transaccional (`journal` + `nor_store`) con bloqueo estricto de regiones críticas (`FCB`, `Boot IVT`, `BEE Region 1` y `Factory KVS`).

#### 2. SUF Studio (`tools/suf-studio/`)

- **Consola gráfica local bilingüe (Inglés / Español) y 100 % offline:** interfaz web servida exclusivamente en `127.0.0.1` (`FastAPI` + cabeceras `CSP default-src 'self'` y validación anti-CSRF `X-SUF-Studio`), sin llamadas a Internet ni telemetría.
- **Aplicación nativa para macOS Apple Silicon (`SUF Studio.app`):** lanzador nativo en **Swift + `WKWebView`** (`Studio.swift`) con selección al inicio entre **Simular sin mando** y **Diagnóstico USB**, asignación dinámica de puerto loopback y cierre limpio del motor local.
- **Herramientas integradas:** monitor visual de entradas en tiempo real, prueba USB de solo lectura durante 8 segundos para mandos Stadia originales (`18D1:9400`), consulta saneada de endpoints de audio USB en macOS, editor/exportador JSON de perfiles, diagnóstico Bluetooth/Audio/Wi-Fi, inspección de imágenes `IVT`/`BuildInfo` y auditoría de seguridad Wi-Fi.

#### 3. `suf-cli`, Puente de Mando Virtual y Utilidades Locales (`tools/`)

- **`suf-cli` (`tools/flasher/cli.py`):** detección de dispositivos, diagnóstico de estado, inspección criptográfica de imágenes y manifiestos (`inspect`, `verify-manifest`), sonda de frecuencia y jitter HID (`rate-probe`), extracción local de `.hcd` (`extract-hcd`) y parcheo local verificado por SHA-256 (`patch-stock`) sobre firmware original aportado por el propio usuario.
- **`pad_bridge.py` (`tools/wifi-companion/pad_bridge.py`):** puente ligero que lee informes USB del mando Stadia original (`18D1:9400`) o un stream JSONL local de Stadiacast y los traduce a XInput hacia **OpenJoystickDriver** (macOS), **`/dev/uinput`** (Linux) o **`ViGEmBus`/`vgamepad`** (Windows), liberando automáticamente las entradas a neutro si el flujo se detiene.
- **`suf_wifi_guard.py` (`tools/wifi-companion/suf_wifi_guard.py`):** política endurecida para sesiones Wi-Fi locales con Slot B / Stadiacast (prohibición de escucha en `0.0.0.0`, subredes privadas RFC1918, verificación DTLS *fail-closed*, token CSPRNG en plano de control loopback y `--no-capture` por defecto).

### 🛠️ Para Desarrolladores (Compilar desde el Código Fuente)

#### 1. Requisitos previos

- **Python 3.11+** (entorno de referencia validado con **Python 3.13** y [`tools/requirements-audit.txt`](tools/requirements-audit.txt)).
- **Toolchain ARM bare-metal** (`arm-none-eabi-gcc` y `binutils`) + compilador C de host (`clang` o `gcc`).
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

#### 2. Clonar y preparar el entorno Python

```bash
git clone https://github.com/AcTweeteR/stadia-reborn-universal-gamepad.git
cd stadia-reborn-universal-gamepad

python3 -m venv tools/.venv
tools/.venv/bin/pip install -r tools/requirements-audit.txt
```

#### 3. Compilar las 6 imágenes ARM y ejecutar toda la batería de pruebas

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

#### 4. Ejecutar SUF Studio y `suf-cli`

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

#### 5. Usar hoy mismo un mando Stadia original con el puente virtual (`pad_bridge.py`)

Sin modificar el firmware del mando, puedes verificar sus entradas USB durante 8 segundos o redirigirlo a un mando virtual del sistema (`ojd` en macOS, `uinput` en Linux, `vigem` en Windows):

```bash
# Demostración offline sin hardware
tools/.venv/bin/python tools/wifi-companion/pad_bridge.py

# Lectura real de solo lectura durante 8 s desde un mando Stadia USB (18D1:9400)
tools/.venv/bin/python tools/wifi-companion/pad_bridge.py --source usb
```

Consulta la guía paso a paso en **[PUENTE_ES.md](PUENTE_ES.md)** y el protocolo de primera observación segura en **[HARDWARE_VALIDATION_ES.md](HARDWARE_VALIDATION_ES.md)**.

### 🤝 Cómo Contribuir (¡Bienvenida toda la Comunidad!)

Este repositorio nace para unir avances dispersos en una base **abierta, modular, documentada y legalmente limpia (MIT)**. Cualquier persona que quiera aportar es bienvenida, tanto si tiene un mando de Stadia como si quiere contribuir en software:

- **Con un mando Stadia original (sin abrirlo ni modificar su firmware):**
  - Probar el modo **Diagnóstico USB** de `SUF Studio` y el puente [`pad_bridge.py`](PUENTE_ES.md) en distintas versiones de macOS, Linux y Windows.
  - Compartir informes de observación saneados (sin números de serie completos ni grabaciones de audio) usando nuestra plantilla de Issues.
- **Desarrollo de Firmware Embebido y Hardware (`NXP i.MX RT1061`):**
  - Revisión y bring-up físico en banco de laboratorio de `SAI1`/eDMA (`WM8904` + `TS3A227E`), periférico `TRNG` para entropía BLE, persistencia en sectores libres de flash NOR (`FlexSPI`) y LE Secure Connections (`ECDH P-256`) — ver tareas detalladas en **[REMAINING_WORK.md](REMAINING_WORK.md)**.
- **Protocolos, Interoperabilidad, UI y Documentación:**
  - Mejoras en perfiles HID/XInput/Switch/DS4/BLE, accesibilidad e interfaz de `SUF Studio`, soporte de empaquetado para Linux/Windows y traducciones.

Antes de enviar un *Pull Request*, revisa por favor **[CONTRIBUTING.md](CONTRIBUTING.md)** (en especial la regla de oro: **nunca** subir binarios propietarios de Google/Broadcom ni código copiado de repositorios sin licencia permisiva compatible con MIT).

### 🙏 Créditos, Agradecimientos y Proyectos de la Comunidad

**Stadia Universal Firmware (SUF)** no existiría sin el extraordinario trabajo previo de ingeniería inversa, documentación y herramientas creado por la comunidad del Stadia Controller y del ecosistema *open source* de mandos. Queremos reconocer y agradecer expresamente a todos los proyectos de los que incorporamos código permisivo, adaptamos componentes o tomamos hallazgos técnicos documentados (detalle legal completo en **[NOTICE.md](NOTICE.md)** y **[LICENSE_AUDIT.md](LICENSE_AUDIT.md)**):

#### Código y Especificaciones Permisivas Incorporadas o Adaptadas (`MIT` / `Apache-2.0`)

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

#### Herramientas Externas Aisladas y Referencias de Estudio / Interoperabilidad (Sin Copia de Código)

- **[`tchebb/nxp-sdp-overrun`](https://codeberg.org/tchebb/nxp-sdp-overrun)** (*Thomas Hebb* — `GPL-3.0-only`): investigación del exploit `ROMC` / `FIELD_RETURN` en el BootROM SDP del `i.MX RT1061`. No se incluye ni enlaza en SUF; se mantiene estrictamente aislado como subproceso CLI externo opcional instalado por el usuario cuando proceda (ADR-002).
- **Especificaciones de hardware, descriptores e investigación comunitaria consultada en sala limpia:**
  - Captura pública de descriptores USB del mando Stadia publicada por **[Sainan](https://gist.github.com/Sainan/afe4a560b1b3b2fedf7d920a7e39dd19)** y formato de cable del Report ID `5` de vibración documentado en `drivers/hid/hid-google-stadiaff.c` del kernel Linux.
  - Manual de referencia y cabeceras de registros del **NXP MCUXpresso SDK (`MIMXRT1061`)**, junto con las hojas de datos oficiales de **Cirrus Logic `WM8904`** y **Texas Instruments `TS3A227E`**.
  - Estudios comparativos, análisis de issues y notas públicas de interoperabilidad de la comunidad: `Lodolala/Stadia-Xbox-Firmware`, `TommyLiu06/Stadia-Xbox-Firmware`, `YUYEYU1412/Stadia-Xbox-Firmware`, `wxl0055/stadia-xbox-controller-firmware`, `erikb-lab/stadiacast-esp32`, `KetsuMonda/Stadia-CFW-Studio`, `4c304af/StadiaToolBox`, `4c304af/stadia-controller-reverse-engineering`, `aisk/WinStadia`, `minysito/StadiaLink`, `szninjacat/StadiaLink-Rev`, `ricardoquesada/bluepad32`, `Scalee/stadia-dongle` y `danzig666/stadia-dongle-esp`.

### 📚 Índice de Documentación Técnica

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

## 📄 License / Licencia

Distributed under the **[MIT License](LICENSE)** / Distribuido bajo la licencia **[MIT](LICENSE)**. See **[NOTICE.md](NOTICE.md)** for third-party MIT copyright notices (`TinyUSB`, `stadia-controller-re`, `stadiacast`) and the strict non-redistribution policy for proprietary firmware blobs.

*Google Stadia, Xbox, Nintendo Switch, DualShock, and all other trademarks referenced belong to their respective owners; this independent community project is neither affiliated with nor endorsed by any of them.*
