> **0.5.0-alpha.** [Resultado vigente, pruebas y pendientes](VALIDACION_050.md). La instalación física sigue bloqueada. El contenido siguiente corresponde a revisiones anteriores.

# Informe de verificación `v0.3.0-alpha`

Todas las pruebas de `v0.3.0-alpha` se ejecutaron en el host local (`macOS arm64`, `Apple clang 21.0.0`, `arm-none-eabi-gcc 16.2.0`) con **`installation_allowed: false`** y **`hardware_certified: false`**. No se ejecutaron binarios en un mando Google Stadia físico (`B-001`).

## Comandos ejecutados y resultados

```sh
make -B -C firmware verify-layout
make -C firmware host-test audit-test HOST_CC="clang -Werror -fsanitize=address,undefined -fno-sanitize-recover=all"
clang --analyze -std=c11 -Wall -Wextra -DSUF_HOST_TEST=1 -Ifirmware/core -Ifirmware/hardware -Ifirmware/usb firmware/settings/*.c firmware/input/*.c firmware/haptics/*.c firmware/profiles/*.c firmware/audio/*.c firmware/bluetooth/*.c firmware/hardware/sai_edma.c firmware/power/*.c firmware/recovery/*.c firmware/wifi/*.c firmware/core/runtime.c
python3 tools/diagnostics/arm_linkage_audit.py --check
tools/.venv/bin/python -m pytest -q -p no:cacheprovider tests
node --check tools/suf-studio/web/app.js && node --check tools/suf-studio/web/input-monitor.js
python3 tools/firmware-builder/hygiene_check.py
tools/.venv/bin/python -m tools.flasher.cli verify-manifest releases/v0.3.0-alpha/manifest.json
```

### 1. Batería C en host bajo ASan + UBSan + `-Werror` (`host-test` + `audit-test`: 15 ejecutables / 14 suites `audit-test`)

| Ejecutable | Alcance | Resultado observado |
|---|---|---|
| `test_suf_firmware` (`host-test`) | Pipeline de entrada, perfiles, energía, háptica, BT/audio base | **203 passed, 0 failed** |
| `test_journal` | Diario v1->v2, 416 posiciones de corte previas a commit | **PASS** |
| `test_usb` | Matriz de descriptores USB (`XInput`, `Universal`, `Stadia`, `Switch Pro`, `DS4`, `UAC2`) | **60 cases passed** |
| `test_nor_store` | Alineación, reservas protegidas y paginación NOR simulada | **PASS** |
| `test_hci` | H4 sintético, PatchRAM y RX ACL | **PASS** |
| `test_pcm_stream` | Ruta PCM estéreo/mono y consentimiento | **PASS** |
| `test_uart_h4_io` | UART H4 plazos, RX y errores | **PASS** |
| `test_l2cap_classic` | Señalización L2CAP Classic | **PASS** |
| `test_hci_acl_tx` | Fragmentación ACL TX, créditos y desconexión | **PASS** |
| `test_hci_dispatch` | Despacho HCI y L2CAP saliente (`sizeof(suf_hci_dispatch_t)=624`) | **PASS** |
| `test_bt_classic_services` | SDP Classic + HIDP (`Switch Pro` / `Universal HID`) | **PASS: 4 test groups** |
| `test_ble_hogp` | `ble_crypto` + `ble_hogp` GATT/ATT/SMP (`sizeof(suf_ble_hogp_t)=168`) | **PASS (7 suites)** |
| `test_audio_integration` | `sai_edma` (`48 B` ARM / `640 B` host; `g_sai_dma_buffers` `576 B` en `.ocram_dma`, `NULL` fail-closed) + `audio_runtime` (`2368 B` host) | **PASS: 15/15** |
| `test_bt_session` | `bt_runtime` (`6824 B`): `NO_HCD`, 17 pasos Classic Switch Pro, BLE Xbox (`EDIV`/`Rand` determinista + `0x201B`), slots/sleep/faults | **ALL BT SESSION TESTS PASSED** |
| `test_runtime_integration` | `suf_runtime` completo: Escenarios **A–J** (incl. Escenario C reinicio BLE `EDIV`/`Rand`) + soak de **10.000 ticks** (`HID=10000`, `ACL=1254`) | **ALL runtime integration scenarios A-J + 10k soak PASSED** |

### 2. Análisis estático, compilación ARM y herramientas Python/JS

| Verificación | Resultado observado |
|---|---|
| `clang --analyze` (módulos C del firmware incluido `runtime.c`, `bluetooth/*`, `audio/*`, `sai_edma.c`) | **0 errores, 0 diagnósticos** (exit code `0`) |
| `arm_linkage_audit.py --check` (`arm-none-eabi-gcc 16.2.0`) | **PASS**: `suf-ram` `412/413`, `suf-xip` `412/413`, `suf-ram-integ` `485/493`, `suf-xip-integ` `485/493`, `suf-ram-minimal` `235/239`, `suf-xip-minimal` `235/239` |
| `firmware/linker/verify_layout.py` (6 imágenes) | **6/6 layout OK** (`53148`, `54804`, `60484`, `62140`, `28680`, `30336` bytes; `.ocram_dma = 3584 bytes` en todas) |
| `pytest` (`tests/`) | **77 passed**, 1 aviso (`StarletteDeprecationWarning` en `TestClient`; incluye regresión `build_macos.py` para `stadiacast_proto.py`) |
| `build_macos.py` (`PyInstaller==6.22.3`, `SUF-Studio-macOS-arm64.zip`) | **PASS**: `15,392,044 B`, SHA-256 `01064c9e9437ae0a06ea593814ec70804c0b9aafdd99ab4546acc412818872d9`, `codesign --verify --strict` exit 0, HTTP `200` en `/api/health`, `/api/bt/status`, `/api/audio/telemetry`, `/api/wifi-guard/validate-frame` (puerto `18766`) |
| `node --check` (`app.js`, `input-monitor.js`) | **OK** |
| `hygiene_check.py` | **PASSED** (`0 proprietary blobs or forbidden binaries in source tree`) |
| `verify-manifest releases/v0.3.0-alpha/manifest.json` | **`valid: true`, `checked: 6`, `errors: []`** (`installation_allowed: false`, `hardware_certified: false`) |

---

Los resultados previos de `0.2.0-alpha` y `audit1` se conservan en [informe de software](SOFTWARE_COMPLETION_REPORT.md) y a continuación.

# Informe de audit1

En el Mac local se obtuvieron 196 comprobaciones C sin fallos, 60 combinaciones USB y 63 pruebas Python. Un aviso de obsolescencia de Starlette TestClient. No se suman estas cifras como pruebas independientes equivalentes. Las comprobaciones C incluyen aserciones dentro de bucles. La entrega original declaraba 179 y 40 y se modificaron los vectores que legitimaban resultados incorrectos.

```sh
make -B -C firmware verify-layout
make -C firmware host-test audit-test HOST_CC="clang -Werror -fsanitize=address,undefined -fno-sanitize-recover=all"
tools/.venv/bin/python -m pytest -q tests
tools/.venv/bin/python -m pip check
python3 tools/firmware-builder/hygiene_check.py
python3 tools/firmware-builder/package_release.py
```

PASS_AUTOMATED para la estructura tras dos builds separados con GCC ARM 16.2.0 y hashes iguales. RAM 23108 bytes y XIP 24764 bytes. Consultar releases/v0.1.0-alpha.audit1/SHA256SUMS.txt. El compilador trata los avisos propios como errores. Clang --analyze sobre settings, input, profiles, power, bluetooth, haptics, wifi, audio y recovery quedó sin diagnósticos tras eliminar una asignación muerta. pip check sin conflictos. El filtro de higiene excluye builds y releases, no prueba licencias.

PASS_SIMULATED para I2C, HID de herramientas, CLI y diario. El test de diario recorre 0–416 bytes de presupuesto, altera un bit por byte y ejercita 50000 entradas deterministas de HCD y vendor. No cubre brownout real, borrado parcial de páginas, coherencia DMA, ISR concurrentes ni latencia. No se ejecutó una imagen en QEMU o Renode. Sus catálogos no proporcionaron evidencia suficiente de una placa con los periféricos y radio de este mando. Se usaron pruebas nativas e inyección de fallos.

Catálogos consultados de [QEMU](https://www.qemu.org/docs/master/system/target-arm.html) y [Renode](https://renode.readthedocs.io/en/latest/introduction/supported-boards.html). Sin coincidencia literal para RT1061.
