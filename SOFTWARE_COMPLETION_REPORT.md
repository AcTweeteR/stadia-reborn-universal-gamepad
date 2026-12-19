> **0.5.0-alpha.** [Resultado vigente, pruebas y pendientes](VALIDACION_050.md). La instalación física sigue bloqueada. El contenido siguiente corresponde a revisiones anteriores.

# SUF 0.3.0-alpha · avance funcional frente a 0.2.0-alpha (`0433e0a`) y audit1

La versión permanece en canal experimental con `installation_allowed=false` y `hardware_certified=false`. El ciclo `0.3.0-alpha` parte del commit `0433e0a` (`0.2.0-alpha`) hasta `29031c1` en la rama `main`, manteniendo intactos los hitos previos (`audit1` y `0.2.0-alpha`). No hubo mando Google Stadia conectado (`B-001`), ejecución en silicio ni publicación remota; no se concede `PASS_HARDWARE` ni `GOAL_COMPLETE`.

## Comparativa `audit1` vs `0.2.0-alpha` (`0433e0a`) vs `0.3.0-alpha`

| Subsistema | `audit1` | `0.2.0-alpha` (`0433e0a`) | `0.3.0-alpha` | Evidencia verificada | Pendiente físico / host |
|---|---|---|---|---|---|
| **Bluetooth Classic** | Parser básico y plantillas | H4 incremental, bootstrap con ACK/créditos, UART RT1061, ACL RX/TX y señalización L2CAP | `hci_dispatch`, `sdp_classic`, `hid_classic` y `bt_runtime` integrados: flujo completo de 17 pasos `Switch Pro` (`057E:2009`) con HD Rumble y `Universal HID` | `test_hci_dispatch`, `test_bt_classic_services`, `test_bt_session` (`test_classic_17_step_switch_pro`), Escenario B | `.hcd` local (`B-002`), UART/radio física y pruebas de campo |
| **Bluetooth BLE / HOGP** | No implementado | No implementado | `ble_crypto` (AES-128 FIPS-197, `c1`/`s1`), `ble_hogp` (ATT/GATT, SMP Legacy Pairing, `EDIV`/`Rand` deterministas vía `suf_smp_e` con rechazo `0x201B` en desacuerdo, Xbox Series `045E:0B13` con descriptor MSD Tizen y fallback Universal BLE) y 4 slots en `bt_runtime` | `test_ble_hogp` (7 suites), `test_bt_session` (`test_ble_hogp_xbox_session`), Escenario C + 25 ciclos de reconexión | TRNG real (`hal_rt1061` `.get_entropy=NULL`), persistencia NOR de slots/claves, LE Secure Connections P-256 |
| **Audio y TinyUSB UAC2** | Control parcial de códec | PCM estéreo/mono, consentimiento por sesión, realimentación UAC1/UAC2 y detección de jack | `sai_edma` (ping-pong 48 frames, `g_sai_dma_buffers` `576 B` en `.ocram_dma` @ `0x20200060`, `suf_sai_edma_t = 48 B` ARM, rechazo de tokens obsoletos y `NULL` fail-closed), `audio_runtime` y `usb_audio` (descriptor UAC2 de 241 B) en `integration` | `test_audio_integration` (15/15), Escenario D y Escenario G (`SUF_FAULT_AUDIO` aislado) | Clocks `SAI1`/`eDMA`, ops TCD/D-cache en `hal_rt1061` y códec `WM8904`/`TS3A227E` en placa |
| **Runtime cooperativo** | Bucle simple sin BT/Audio integrados | Módulos aislados (el enlazador descartaba código sin llamador) | `suf_runtime` (`core/runtime.c`) enlazado en `main.c`: ticks `1/10/250 ms`, arranque BT HCD no bloqueante con USB activo, degradación `NO_HCD`, aislamiento de fallos (`SUF_FAULT_*`) | `test_runtime_integration` (Escenarios A–J + soak de 10.000 ticks: `HID=10000`, `ACL=1254`), `arm_linkage_audit.py --check` | Medición de latencia real e ISR concurrentes en RT1061 |
| **Perfiles USB y controles** | 5 perfiles + calibración básica | Inversión por eje, telemetría ADC y correcciones de sesión USB | Endurecimiento `Switch Pro` y `DS4` en USB, estado unificado con `bt_runtime` y `suf_runtime` | `test_usb` (60 casos), `test_suf_firmware` (203 checks), Escenarios A/I | Certificación por SO/consola (`B-001`) |
| **Ajustes y NOR** | Diario lógico | Migración v1->v2, recuperación de primera escritura, geometría/páginas NOR | Integrado en `suf_runtime` con detección de corrupción NOR y fallback seguro (`SUF_FAULT_NOR`) | `test_journal`, `test_nor_store`, Escenario J | Backend físico `FlexSPI` en RT1061 y guardado persistente NOR verificado |
| **SUF Studio y Vendor `0xF8`** | Diagnóstico y simulación básica | Monitor ES/EN y paquete macOS `arm64` ad-hoc | Comando Vendor `0xF8` redactado, paneles BT/Audio/Wi-Fi (re-renderizado instantáneo ES/EN de `state.btStatus`), paquete portátil macOS `arm64` (`PyInstaller==6.22.3`, `SUF-Studio-macOS-arm64.zip`, `15,392,044 B`) | `pytest` (77 passed), `node --check` (`app.js`, `input-monitor.js`), smoke HTTP `200` | Probar mando físico en navegador/SO; firma y notarización Apple Developer ID |
| **Wi-Fi / StadiaCast** | Política local | Evaluación del receptor y rutas (`suf_wifi_guard.py`) | `stadiacast_proto.py` (incluido en el paquete macOS): validación BLE provisioning WPA2-PSK/AES RSA-2048, bloqueo Clearcut (`play.googleapis.com`) y parser `WireHeader2` | `tests/tools/test_v030_runtime_and_wifi.py`, `pytest` (77 passed) | Radio nativa SDIO y firmware WLAN en RT1061 |
| **Auditoría ARM y empaquetado** | 2 builds (`xip`, `ram`) | 2 builds reproducibles (`xip`, `ram`) | 6 builds (`default`, `integration`, `minimal_usb` en XIP y DTCM RAM), `arm_linkage_audit.py --check` (`PASS`) y `verify_layout.py` (6/6 OK) | `make -C firmware verify-layout`, `hygiene_check.py`, `verify-manifest` (6/6) | Carga autorizada en unidad experimental |

## Detalle de compilación cruzada ARM (`arm-none-eabi-gcc 16.2.0`) y alcanzabilidad

La compilación cruzada para `MIMXRT1061` genera 6 artefactos verificados por `verify_layout.py` (todos con `.ocram_dma = 3584` bytes en `0x20200000`) y `arm_linkage_audit.py --check`:

| Variante | ELF | `.text` (B) | `.data` (B) | `.bss` (B) | `.bin` (B) | Delta vs `0.2.0-alpha` | Funciones alcanzables |
|---|---|---:|---:|---:|---:|---:|---:|
| `default` | `suf-ram` | 52712 | 76 | 13552 | 53148 | +29920 | 412 / 413 |
| `default` | `suf-xip` | 52968 | 76 | 13552 | 54804 | +29920 | 412 / 413 |
| `integration` | `suf-ram-integ` | 60048 | 76 | 14212 | 60484 | +37256 | 485 / 493 |
| `integration` | `suf-xip-integ` | 60304 | 76 | 14212 | 62140 | +37256 | 485 / 493 |
| `minimal_usb` | `suf-ram-minimal` | 28244 | 76 | 5212 | 28680 | +5452 | 235 / 239 |
| `minimal_usb` | `suf-xip-minimal` | 28500 | 76 | 5212 | 30336 | +5452 | 235 / 239 |

En `suf-xip` y `suf-ram`, todos los módulos de `settings`, `input`, `haptics`, `profiles`, `audio` (excepto `audio_device` de TinyUSB, reservado para la variante `integration`), `bluetooth` (`hci_dispatch`, `sdp_classic`, `hid_classic`, `ble_crypto`, `ble_hogp`, `bt_runtime`), `sai_edma`, `power`, `recovery`, `wifi_manager`, `usb` y `runtime` quedan enlazados y alcanzables.

## Limitaciones abiertas antes de habilitar hardware físico

1. **Bloqueo de placa (`B-001`) y patchram `.hcd` (`B-002`):** no hay ejecución en silicio ni extracción de `BCM43458F`.
2. **Entropía BLE fail-closed:** `hal_rt1061.c` mantiene `.get_entropy = NULL` hasta conectar el TRNG físico del `MIMXRT1061`.
3. **Ops físicas `SAI1`/eDMA pendientes:** `g_sai_dma_buffers` (`576 B`, alineado a 32 B) ya está ubicado en `.ocram_dma` (`0x20200060`, Wave 6); faltan la configuración TCD/clocks y ops D-cache en `hal_rt1061.c`.
4. **Persistencia NOR real:** el almacenamiento NOR sigue simulado (la derivación determinista de `EDIV`/`Rand` y verificación ante reinicio simulado quedaron resueltas en Wave 6, pero siguen en RAM hasta habilitar `nor_ops`).
5. **Wi-Fi nativo, P-256 y notarización:** pendientes el driver SDIO + firmware WLAN, LE Secure Connections P-256, notarización Developer ID en macOS y la validación por plataforma.

Para reproducir todas las comprobaciones de `v0.3.0-alpha`:

```sh
make -B -C firmware verify-layout
make -C firmware host-test audit-test HOST_CC="clang -Werror -fsanitize=address,undefined -fno-sanitize-recover=all"
python3 tools/diagnostics/arm_linkage_audit.py --check
tools/.venv/bin/python -m pytest -q -p no:cacheprovider tests
python3 tools/firmware-builder/hygiene_check.py
tools/.venv/bin/python -m tools.flasher.cli verify-manifest releases/v0.3.0-alpha/manifest.json
```

---

# SUF 0.2.0-alpha · avance funcional frente a audit1

La versión sigue en canal experimental con installation_allowed=false. Se partió del commit d3533372994180004955eccae9e41d0a9c67f35e, rama main. Se preservó audit1. No hubo mando conectado, ejecución de imágenes ni publicación remota. Queda software por completar y no se concede GOAL_COMPLETE.

| Funcionalidad | audit1 | 0.2.0-alpha | Evidencia | Pendiente |
|---|---|---|---|---|
| Controles USB | Calibración y sensibilidad | Inversión por eje, telemetría ADC y asistente de calibración de solo lectura | Vectores C, Python y monitor de Studio | Ensayo por plataforma |
| Ajustes | Diario lógico | Migración v1, recuperación de primera escritura interrumpida, geometría, regiones y páginas NOR | Simulación de dos sectores y cortes | Backend físico y reserva verificada |
| Bluetooth | Parser básico y plantillas | H4 incremental, bootstrap con ACK/créditos, UART RT1061, ACL RX y señalización L2CAP Classic | Tramas sintéticas y pruebas de fallos | Scheduler ACL TX, SDP/HID, BLE, claves y emparejamiento |
| Audio | Control parcial de códec | PCM estéreo/mono, consentimiento por sesión, realimentación UAC1/UAC2 y detección de jack | Secuencias PCM y USB simuladas | Callbacks TinyUSB, SAI/eDMA y ruta de placa |
| Micrófono | Desactivado | Consentimiento y rechazo de muestras DMA obsoletas | Simulación de revocación y reinicio | Ruta física y validación de privacidad |
| Wi-Fi | Política local | Evaluación del receptor y rutas | Documentación de terceros | Radio nativa y receptor integrado |
| Vibración | Motores desactivados | Decodificación MIT de amplitud, watchdog y limpieza de órdenes de sesión | Pruebas de límites y tramas | Etapa PWM física, señales de fallo |
| Batería y carga | Lecturas básicas | Validez de medidor y cargador separada, SOC imposible y OTG tratados | Fallos I2C y valores límite | Medidas de placa y suspensión |
| Studio | Diagnóstico y simulación | Monitor ES/EN con ejes, gatillos, botones y selección de dispositivo. Paquete macOS arm64 | Pruebas de navegador con fixture y captura de simulación | Comprobar mando real en navegador y SO. Firma ad hoc, sin notarización |
| CLI | Verificación de hashes y simulación | Inspección de vectores e IVT y vínculo del BIN con manifiesto y destino | Alteración de vectores, destino y registros duplicados | Cargador y recuperación físicos autorizados |

## Implementación, hallazgos y verificación

Se adaptó código MIT de gomezluisj para ACL y vibración. TinyUSB permanece como dependencia integrada. Classic y BLE, audio real en placa, Wi-Fi nativo, motores y guardado NOR siguen sin habilitar. Los módulos de HCI, UART, PCM y NOR se compilan para ARM y se prueban en host. El enlazador descarta los módulos todavía sin llamador en el flujo del BIN. Ver UPSTREAM_INTEGRATION_REPORT.md para las fuentes y decisiones.

La revisión detectó órdenes USB antiguas tras una reconexión, comandos Switch confirmados pese a no tener un backend, requisitos DS4 incompatibles con no disponer de IMU ni de MAC, borrado indirecto de la inversión desde clientes audit1 y un diario bloqueado tras corte en el primer guardado. Se corrigieron los falsos ACK, el estado de sesión, la extensión retrocompatible y la recuperación conservadora. La menor compatibilidad DS4 queda abierta y explícita.

Dos compilaciones independientes ARM GNU 16.2.0 verifican la misma estructura y SHA-256. RAM 23228 bytes y XIP 24884 bytes. En ambos ELF .text ocupa 22092 bytes, .data 48, .bss 1340 y .ocram_dma 3584. El enlace reserva 16 KiB de pila, sin medición física de su pico. Hay 203 comprobaciones C, 60 combinaciones de descriptores y pruebas separadas HCI, UART, Classic L2CAP, NOR y PCM/UAC. Se conservan 50.000 vectores de fuzzing y 417 presupuestos de corte en actualización. Se prueban 416 posiciones de corte antes del primer commit. Las 71 pruebas Python pasan con un aviso de obsolescencia de Starlette TestClient. Clang --analyze y ASan/UBSan no informaron de errores en lo ejecutado.

Para repetir, ejecutar desde la raíz.

```sh
make -B -C firmware verify-layout
make -C firmware host-test audit-test HOST_CC="clang -Werror -fsanitize=address,undefined"
tools/.venv/bin/python -m pytest -q -p no:cacheprovider tests
python3 tools/firmware-builder/hygiene_check.py
tools/.venv/bin/python -m tools.flasher.cli inspect releases/v0.2.0-alpha/suf-xip.bin --manifest releases/v0.2.0-alpha/manifest.json --json
```

HARDWARE_DEPENDENCIES.md lista las verificaciones de placa. REMAINING_WORK.md lista dependencias de software y prioridades. COMPATIBILITY_MATRIX.md y USB_PROFILE_VALIDATION.md conservan los perfiles candidatos por equipo. Para Mac M1 Pro y Android, comenzar por Universal HID USB durante la futura validación autorizada. iPhone y Apple TV 4K solo tienen una vía propuesta cuando se complete Bluetooth de SUF. La prueba en aplicaciones, Smart TV, Switch y servicios de streaming está pendiente.
