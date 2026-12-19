# Release Notes — `SUF v0.1.0-alpha`

> [!CAUTION]
> **PRE-RELEASE `0.1.0-alpha` (NO ESTABLE — pendiente de certificación física en hardware).**  
> Todos los artefactos han superado compilación cruzada y pruebas automatizadas en host/simulación (`PASS_AUTOMATED`), pero **no han sido ejecutados ni validados todavía en un mando Google Stadia físico** debido al bloqueo [`B-001`](../../BLOQUEOS.md).

- **Fecha:** 2026-12-19
- **Canal:** `alpha` (`hardware_certified: false`)
- **Licencia:** `MIT` (`proprietary_blobs_included: false`)
- **SoC objetivo:** NXP `MIMXRT1061` (`USB_ANALOG_DIGPROG = 0x006C0000`, revisado `106XA0`)

---

## 1. Artefactos y Sumas de Verificación (`SHA-256`)

| Archivo | Destino | Tamaño | Secciones ELF (`arm-none-eabi-size`) | SHA-256 |
|---|---|---|---|---|
| `suf-xip.bin` | Application Slot A (`0x60040000`) | `28.816` bytes | `text=27520, data=48, bss=5632`, `.ocram_dma=3584 @ 0x20200000` | `b374982debf75b95d678ca7d3ccbcb2351df95afb002a2e98a75be6606ae330c` |
| `suf-ram.bin` | DTCM RAM (`0x20000000`) | `27.792` bytes | `text=27264, data=48, bss=5632`, IVT sin firmar `0xD1002041 @ +0x400`, entry `0x20003A45` | `0dda7b2e96284a8788abfb50eddda784a92dc8abf5ee942a6de4537e5b9313c9` |
| `manifest.json` | Metadatos de release | `832` bytes | `hardware_certified: false`, `release_channel: "alpha"` | `79a072018c5f475aa1bd4c8b7022dc990e0df41decbd26f5b1a060c1d886c414` |

Marcadores verificados en `suf-xip.bin`:
- **IVT (`+0x000`):** `0xD1002041`
- **`BuildInfo` (`+0x400`):** magic `0x747315A2`, footer `0x4786CD88`, `target_hint = "SUF-0.1.0-rt1061-xip"`

---

## 2. Componentes Incluidos

- **Firmware SUF (`MIT`) + TinyUSB `0.17.0` (`MIT`, sin modificar):**
  - Arranque dual XIP (`suf-xip.bin`) y DTCM RAM (`suf-ram.bin`) con DMA USB1 en `.ocram_dma` (`0x20200000`).
  - 5 perfiles USB (`XInput`, `Universal HID`, `Stadia`, `Switch Pro`, `DS4`) + canal Vendor Configurator (`0xF0–0xF7`) + tasas `250 / 500 / 1000 Hz`.
  - Mitigación `ERR050101` activada (`EP 0x87` para micrófono ISO IN en descriptor UAC2 de 234 B).
  - Pipeline de entrada completo (17 botones, ADC sticks, Hall `GPIO2_10 = 0`, zonas muertas `NONE/CIRCULAR/RADIAL/SQUARE_IKUN`, curvas, modo Precisión y modo Tándem).
  - Háptica dual `FlexPWM4` a 30 kHz (sin acceso a `DISMAP1`), LED `LP5562` (W/O/R), detección `TS3A227E` + códec `WM8904`, gestión energética `BQ2742X`/`BQ25601`/`STOP`, protocolo BT `BCM43458F`, combos de arranque y handoff `SRC_GPR7 = 2` a Slot B.
- **Herramientas Python (`MIT`):**
  - `suf-cli` (`tools/flasher/cli.py`): `detect`, `diagnose`, `inspect`, `backup`, `unlock`, `flash`, `recover-slot-b`, `verify-manifest`, `rate-probe`, `extract-hcd`, `patch-stock`.
  - `SUF Studio` (`tools/suf-studio/`): servidor FastAPI loopback (`127.0.0.1:8765`), launcher macOS Apple Silicon (`launch_macos.sh`) e interfaz web de 4 pestañas con modo `--mock`.
  - `suf_wifi_guard.py` (`tools/wifi-companion/`): política de seguridad endurecida para Slot B / `stadiacast`.

---

## 3. Resumen de Pruebas (`PASS_AUTOMATED`)

| Suite / Verificación | Comando | Resultado |
|---|---|---|
| Tests unitarios C en host | `make -C firmware host-test` (`clang -std=c11 -Wall -Wextra`) | **179 passed, 0 failed** |
| Compilación cruzada Cortex-M7 | `make -C firmware xip ram` (`arm-none-eabi-gcc 16.2.0` + TinyUSB `0.17.0`) | **0 errores, 0 warnings** |
| Tests Python herramientas e integración | `tools/.venv/bin/pytest -q tests/tools tests/integration` | **40 passed, 0 failed** (`0.68 s`) |
| Sintaxis JS de SUF Studio | `node --check tools/suf-studio/web/app.js` | **OK** |
| Higiene de licencias y blobs | `tools/firmware-builder/hygiene_check.py` | **PASSED (0 blobs propietarios)** |

---

## 4. Limitaciones Conocidas y Atajos Documentados

1. **Sin certificación en hardware físico (`B-001`):** no se ha conectado todavía un mando Stadia real al MacBook Pro M1 Pro; por tanto, **todas las pruebas de campo (`PASS_HARDWARE`) están pendientes**.
2. **Sin blob Bluetooth `.hcd` incluido (`B-002`):** el patchram `BCM43458F` (`53.450 B`) no se redistribuye; debe extraerse localmente con `suf-cli extract-hcd`.
3. **Captura de micrófono UAC2 en silencio (`shortcut:`):** `tud_audio_tx_done_pre_load_cb()` en `firmware/usb/usb_device.c` transmite tramas de silencio de 96 bytes hasta validar el anillo DMA RX de `SAI1` en hardware real.
4. **Persistencia de ajustes en RAM (`shortcut:`):** `SUF_VENDOR_PERSIST` (`0xF6`) conserva la configuración en RAM hasta asignar y verificar en hardware un sector NOR dedicado posterior al bootloader sin interferir con `BEE Region 1` ni `Bootloader KVS`.
5. **Desbloqueo HAB cerrado externo (`GPL-3.0-only`):** `nxp-sdp-overrun` no está incluido ni enlazado en SUF; si la unidad está en `SP/SE Blank` (`0x12343412`), el usuario debe aportarlo externamente para que `suf-cli unlock` lo ejecute como subproceso aislado.
