# Manual de Usuario y Desarrollador — Stadia Universal Firmware (SUF)

> [!WARNING]
> **Estado actual (`v0.1.0-alpha`):** Firmware y herramientas verificados mediante compilación y pruebas automatizadas (`PASS_AUTOMATED`). La certificación en mando físico sigue bloqueada por [`B-001`](../BLOQUEOS.md). Lee [HARDWARE_SAFETY.md](../HARDWARE_SAFETY.md) antes de operar sobre un mando real.

---

## 1. Requisitos del Sistema

| Plataforma | Soporte | Requisitos principales |
|---|---|---|
| **macOS Apple Silicon (M1 Pro / arm64)** | Nativo (prioritario) | `Xcode CLT`, `arm-none-eabi-gcc`, `hidapi`, `libusb`, Python 3.11+ (`tools/.venv`), navegador moderno (o `pywebview` opcional). |
| **Linux (`x86_64` / `arm64`)** | Nativo | `gcc-arm-none-eabi`, `binutils-arm-none-eabi`, `clang`, `libhidapi-dev`, `libusb-1.0-0-dev`, reglas `udev` para `18D1:*`, `1FC9:0135`, `15A2:0073`, `1209:945F`. |
| **Windows (`x86_64`)** | Soportado | Python 3.11+, `hidapi`/`pyusb`; para desbloqueo `nxp-sdp-overrun` sobre `1FC9:0135` puede requerir WinUSB temporal (Zadig) por límite de `1025 B` en `hidclass`. |

> **Nota sobre `nxp-sdp-overrun` (GPL-3.0-only):** Si tu mando tiene el arranque seguro de fábrica cerrado (`HAB CLOSED = 0x12343412`), necesitarás obtener externamente `tchebb/nxp-sdp-overrun` y colocarlo en `third_party/nxp-sdp-overrun/main.py` o indicar su ruta con `--overrun-path`. SUF nunca lo distribuye ni lo enlaza en su código MIT.

---

## 2. Paso 1 — Identificación de Revisión (`PVT` / `DVT`) en Modo `18D1:9400`

El número de serie **no puede leerse** una vez que el mando entra en NXP BootROM SDP (`1FC9:0135`) ni en Flashloader (`15A2:0073`). Debes capturarlo **siempre antes** en modo OEM (`18D1:9400`):

1. Conecta el mando por USB-C en su firmware OEM normal (`18D1:9400`).
2. Ejecuta:
   ```bash
   tools/.venv/bin/python tools/flasher/cli.py detect
   tools/.venv/bin/python tools/flasher/cli.py diagnose --json
   ```
3. Verifica la clasificación del prefijo de serie:
   - **`91`, `92`, `93`, `94` (Early DVT):** **BLOQUEADO ESTRICTAMENTE.** `suf-cli` abortará cualquier escritura o quemado de eFuses para evitar daños hardware.
   - **`95`–`97` y `9800`–`9809` (DVT):** permitido con advertencia y respaldo obligatorio completo.
   - **Resto de prefijos (PVT):** soportados.

---

## 3. Paso 2 — Entrada a Modo SDP (`1FC9:0135`) y Respaldo Local Seguro

### Cómo entrar en NXP BootROM SDP (`1FC9:0135`)
- **Método A (desde Bootloader Google `18D1:946B`):**
  1. Desconecta el cable USB-C y apaga el mando.
  2. Mantén pulsado **`Options (...)`** mientras conectas el USB-C (entra en `18D1:946B`, LED apagado).
  3. Pulsa simultáneamente **`Options (...)` + `Assistant` + `A` + `Y`** hasta que enumere `1FC9:0135`.
- **Método B (entrada directa):**
  1. Con el mando apagado, mantén pulsado el botón **`Stadia`** durante ~10 s mientras conectas el USB-C hasta enumerar `1FC9:0135`.

### Respaldo obligatorio antes de modificar Flash o eFuses
```bash
# Respaldo de Application Slot A (7,75 MiB) con manifiesto SHA-256
tools/.venv/bin/python tools/flasher/cli.py backup --region app_a --serial <TU_SERIE> --out-dir backups

# Respaldo íntegro de los 16 MiB de Flash NOR (obligatorio antes de FIELD_RETURN)
tools/.venv/bin/python tools/flasher/cli.py backup --region full --serial <TU_SERIE> --out-dir backups
```

> [!CAUTION]
> **Privacidad y velocidad de lectura:**
> - El flashloader firmado de Google (`restricted_ivt_flashloader.bin`) rechaza lecturas FIFO rápidas (`status 0x27d8`), por lo que `flashReadFast32()` lee 4 bytes por ciclo (~8 transacciones USB/word, **~10 min/MiB**). Si cancelas un backup, `suf-cli` borra automáticamente el `.bin` parcial para evitar copias corruptas.
> - **Nunca compartas ni subas a Git** tus backups (especialmente `0x006000–0x03FFFF`: `Factory KVS`, `User KVS` y `BT NVRAM` contienen serie, calibración, claves BT y cifrado único por SoC en **BEE Region 1**).

---

## 4. Paso 3 — Desbloqueo `ROMC` (Temporal) vs `FIELD_RETURN` (Permanente)

Comprueba el estado HAB en `1FC9:0135`:
- `0x56787856` (`FR Blank RT Family` / `OPEN`): ya está desbloqueado; `suf-cli unlock` lo detecta y no vuelve a ejecutar el exploit.
- `0x12343412` (`SP/SE Blank RT Family` / `CLOSED`): requiere `nxp-sdp-overrun` externo.

### Opción A — Bypass temporal `ROMC` (recomendado para pruebas en RAM)
No toca eFuses; desaparece al apagar el mando:
```bash
tools/.venv/bin/python tools/flasher/cli.py unlock --dry-run
tools/.venv/bin/python tools/flasher/cli.py unlock --overrun-path /ruta/a/nxp-sdp-overrun/main.py
```

### Opción B — Desbloqueo permanente `FIELD_RETURN` (IRREVERSIBLE)
Quema el bit 31 de `OCOTP 0x401F4400` (`FIELD_RETURN`) pasando la unidad a `FR Blank RT Family` (`0x56787856`). Permite arranque XIP sin firmar desde Flash NOR de forma permanente; las imágenes stock firmadas siguen arrancando.
```bash
# Requiere confirmación literal REOPEN y debe ejecutarse ANTES de cargar el flashloader 15A2:0073
tools/.venv/bin/python tools/flasher/cli.py unlock --permanent --confirm REOPEN --overrun-path /ruta/a/nxp-sdp-overrun/main.py
```

---

## 5. Paso 4 — Flasheo de `suf-xip.bin` / `suf-ram.bin` y Autocomprobación

Inspecciona siempre el binario antes de escribirlo:
```bash
tools/.venv/bin/python tools/flasher/cli.py inspect releases/v0.1.0-alpha/suf-xip.bin --json
```

### Prueba temporal en DTCM RAM (`0x20000000`, sin escribir NOR)
Tras abrir HAB con `ROMC` temporal:
```bash
tools/.venv/bin/python tools/flasher/cli.py flash releases/v0.1.0-alpha/suf-ram.bin --slot dtcm_ram --serial <TU_SERIE> --dry-run
tools/.venv/bin/python tools/flasher/cli.py flash releases/v0.1.0-alpha/suf-ram.bin --slot dtcm_ram --serial <TU_SERIE>
```

### Flasheo persistente en Application Slot A (`0x60040000`)
Requiere `FIELD_RETURN` activo (o arranque abierto) y que **Slot B (`0x60840000`) no esté vacío** (`check_inactive_slot_nonempty`):
```bash
tools/.venv/bin/python tools/flasher/cli.py flash releases/v0.1.0-alpha/suf-xip.bin --slot app_a --serial <TU_SERIE> --dry-run
tools/.venv/bin/python tools/flasher/cli.py flash releases/v0.1.0-alpha/suf-xip.bin --slot app_a --serial <TU_SERIE>
```

### Autocomprobación y medición de tasa USB (`RateProbe`)
```bash
# Verificar enumeración USB + endpoint de audio del perfil esperado
tools/.venv/bin/python -c "from tools.diagnostics.selfcheck import run_selfcheck; print(run_selfcheck('suf'))"

# Medir frecuencia real de sondeo y jitter (ej. 1000 Hz en perfil Stadia o SUF)
tools/.venv/bin/python tools/flasher/cli.py rate-probe --vid 0x1209 --pid 0x945F --duration 3.0 --expected-hz 1000 --json
```

---

## 6. Paso 5 — Extracción Local de `.hcd` (Bluetooth) y Coexistencia Wi-Fi en Slot B

### Extracción local del firmware Bluetooth `BCM43458F`
SUF no incluye el patchram `.hcd` propietario. Extráelo localmente desde tu respaldo stock de `bruce` o desde `app_a` volcado:
```bash
tools/.venv/bin/python tools/flasher/cli.py extract-hcd backups/tu_backup_app_a.bin \
  --out-hcd firmware/bluetooth/bcm43458f.hcd \
  --out-header firmware/bluetooth/bcm43458f_hcd.h
```
El extractor localiza la secuencia `0xFC2E -> N*0xFC4C -> 0xFC4E` (`53.450 B`) y el enlace débil en `firmware/core/main.c` (`suf_bcm43458f_hcd`) lo incorpora automáticamente en tu compilación local (ambos archivos están bloqueados en `.gitignore`).

### Coexistencia Wi-Fi en Slot B (Gotham `316382` + `suf_wifi_guard.py`)
Para conservar el modo Wi-Fi local compatible con `stadiacast` en Slot B (`0x60840000`):
1. Parchea localmente tu copia verificada por SHA-256 de `gotham 316382`:
   ```bash
   tools/.venv/bin/python tools/flasher/cli.py patch-stock ruta/a/gotham_316382.bin \
     --target gotham_316382 \
     --output backups/gotham_316382_patched.bin
   ```
   *(Aplica parches verificados: polling HID a 1000 Hz, `YetiGamePollMs = 4` / 250 Hz u `8` con `--wired-only`, y `support_no_bat = 1` salvo `--no-no-bat`.)*
2. Valida y lanza la configuración endurecida del receptor local mediante `tools/wifi-companion/suf_wifi_guard.py`, que prohíbe `0.0.0.0`, exige verificación estricta de huella DTLS, protege `/_status`/`/_rumble`/`/_audio`/`/_mic` en `127.0.0.1` con token Bearer efímero y mantiene el micrófono silenciado por defecto.

---

## 7. Uso de `SUF Studio`

Inicia `./tools/suf-studio/launch_macos.sh` (o `launch_macos.sh --mock` para probar sin hardware) y abre `http://127.0.0.1:8765`:

1. **Pestaña 01 — Asistente Flash:** detección en vivo y revisión DVT/PVT, respaldo `App A` / `App B` / `16 MiB`, desbloqueo `ROMC` o `FIELD_RETURN` (con campo literal `REOPEN`), inspector de `.bin` (IVT, `BuildInfo`, SHA-256), flasheo con `Dry-Run`, `Self-Check` y botón de recuperación a `Slot B`.
2. **Pestaña 02 — Configurador:** cambio en caliente de perfil USB (`XInput`, `Universal HID`, `Stadia`, `Switch Pro`, `DS4`), tasa (`250 / 500 / 1000 Hz`), geometría de zonas muertas (`NONE`, `CIRCULAR`, `RADIAL`, `SQUARE_IKUN`), curvas (`LINEAR`, `EXPO`, `S_CURVE`, `AGGRESSIVE`), modo Precisión, deadzones de gatillos Hall, acciones corta/larga de `Assistant` y `Capture`, remapeo de los 17 botones, y exportación/importación JSON.
3. **Pestaña 03 — Audio, Háptica y LED:** estado del jack 3,5 mm (`NONE`, `HEADPHONES_3POLE`, `HEADSET_4POLE`), silenciado de micrófono (activo por defecto), audio USB compuesto (UAC), uso sin batería, auto-suspensión (`0–120 min`), intensidad/perfil háptico y prueba independiente de motores izquierdo/derecho, además de control del anillo LED `LP5562` (`SOLID`, `REACTIVE`, `NIGHT`, `OFF`).
4. **Pestaña 04 — Diagnóstico:** benchmark `RateProbe` en vivo (Hz, mediana, p95, p99, jitter MAD y drops), auditoría de políticas de seguridad `WifiSecurityGuard` e historial de operaciones.

---

## 8. Combinaciones de Botones en Arranque (`recovery.c`)

Mantén pulsada la combinación correspondiente **durante el encendido / conexión USB-C** (decodificada en `suf_recovery_decode_boot_combo()`):

| Combinación | Acción en arranque |
|---|---|
| **`Options (...)` + `Assistant` + `A` + `Y`** | Reinicio forzado a **NXP BootROM SDP** (`1FC9:0135`) |
| **`Stadia` + `Options (...)` + `Menu`** | **Factory Reset** de ajustes SUF en memoria |
| **`Stadia` + `Capture` + `L1` + `R1`** | Handoff a **Application Slot B (Wi-Fi)** (`SRC_GPR7 = 2` + reset, si Slot B no está vacío) |
| **`Stadia` + `A`** | Arrancar con perfil **XInput** (`045E:02F0`) |
| **`Stadia` + `L1`** | Arrancar con perfil **Universal HID** (`1209:945F`) |
| **`Stadia` + `Y`** | Arrancar con perfil **Stadia OEM** (`18D1:9400`) |
| **`Stadia` + `B`** | Arrancar con perfil **Switch Pro** (`057E:2009`) |
| **`Stadia` + `X`** | Arrancar con perfil **DualShock 4** (`054C:09CC`) |

---

## 9. Recuperación y Restauración

### Cambio rápido a Slot B (`SRC_GPR7` / `GPR6 = 2`)
Si Slot A (`0x60040000`) falla al arrancar y Slot B (`0x60840000`) contiene un firmware válido:
```bash
tools/.venv/bin/python tools/flasher/cli.py recover-slot-b --dry-run
tools/.venv/bin/python tools/flasher/cli.py recover-slot-b
```
Esto escribe `2` en `SRC_GPR7` (`0x400F8038`) y reinicia el SoC hacia Slot B a través del bootloader de Google (`0x60800000`).

### Restauración del firmware original
1. Entra en modo SDP (`1FC9:0135`) usando cualquiera de los métodos de la sección 3.
2. Flashea tu respaldo local verificado de `app_a` (`bruce_pvt_a_prod_signed.bin` o tu backup `.bin`):
   ```bash
   tools/.venv/bin/python tools/flasher/cli.py flash backups/tu_backup_app_a.bin --slot app_a --serial <TU_SERIE>
   ```
3. **Importante sobre `FIELD_RETURN`:** restaurar el firmware original en Flash NOR devuelve el comportamiento de fábrica en Slot A/B, pero **no revierte el eFuse físico `FIELD_RETURN`** (`OCOTP 0x401F4400` bit 31). Una vez quemado, el chip permanece permanentemente como `FR Blank RT Family` (`HAB 0x56787856`), aunque sigue ejecutando imágenes firmadas stock de Google con total normalidad.
