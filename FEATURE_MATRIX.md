> **0.4.0-alpha.** [Resultado vigente, pruebas y pendientes](VALIDACION_040.md). La instalación física sigue bloqueada. El contenido siguiente corresponde a revisiones anteriores.

# Matriz de funcionalidades (`v0.3.0-alpha`)

Estado verificable de `v0.3.0-alpha` (`installation_allowed=false`, `hardware_certified=false`). Ninguna funcionalidad cuenta con `PASS_HARDWARE` debido al bloqueo físico [`B-001`](BLOQUEOS.md). Ver [informe de software](SOFTWARE_COMPLETION_REPORT.md) y [informe de pruebas](TEST_REPORT.md).

| Función (`0.3.0-alpha`) | Estado verificable | Alcance verificado / Límite |
|---|---|---|
| Perfiles USB (`Universal HID`, `Stadia`, `XInput`, `Switch Pro`, `DS4`) y canal Vendor (`0xF0–0xF8`) | `PASS_AUTOMATED` | 60 casos de descriptores USB + endurecimiento `Switch Pro` y `DS4` + `0xF8` redactado. Sin prueba en host físico |
| Pipeline de entrada (17 botones, sticks, Hall, curvas, deadzones, inversión por eje, precisión, tándem) | `PASS_AUTOMATED` | 203 comprobaciones C y Escenario A en host. Sin calibración ni ADC real |
| Tasas de sondeo USB (`125 / 250 / 500 / 1000 Hz`) | `PASS_AUTOMATED` | Intervalos nominales verificados en software; tasa efectiva en bus físico `BLOCKED_HARDWARE` |
| Runtime cooperativo `suf_runtime` (ticks `1/10/250 ms`, aislamiento `SUF_FAULT_*`, fallback `NO_HCD`) | `PASS_SIMULATED` | Escenarios A–J + soak de 10.000 ticks (`HID=10000`, `ACL=1254`) bajo ASan/UBSan. Sin ISR concurrentes reales |
| Bluetooth Classic (`hci_dispatch`, `sdp_classic`, `hid_classic`, `bt_runtime`: Switch Pro + HD Rumble, Universal HID) | `PASS_SIMULATED` | Flujo completo de 17 pasos SDP/HIDP, créditos ACL TX y 25 ciclos de reconexión en simulación. Falta `.hcd` (`B-002`) y radio física (`BLOCKED_HARDWARE`) |
| Bluetooth BLE HOGP (`ble_crypto`, `ble_hogp`, `bt_runtime`: Xbox Series `045E:0B13` w/ MSD Tizen, Universal BLE, 4 slots) | `PASS_SIMULATED` | AES-128, `c1`/`s1`, ATT/GATT, SMP Legacy Pairing y reconexión por slot simulados. En placa: TRNG `.get_entropy=NULL` fail-closed, faltan `EDIV`/`Rand` en NOR y P-256 |
| Audio USB UAC2 + `audio_runtime` + `sai_edma` (variante `integration`, descriptor 241 B, consentimiento 4 polos) | `PASS_SIMULATED` | 14/14 pruebas de integración audio + Escenarios D/G con callbacks TinyUSB UAC2. Falta mover `audio_rt.dma` a `.ocram_dma` y validar placa (`BLOCKED_HARDWARE`) |
| Diario v1->v2 y adaptador NOR (`settings`, `journal`, `nor_store`) | `PASS_SIMULATED` | 416 cortes antes de commit, corrupción NOR y fallback seguro (Escenario J). Guardado físico `FlexSPI` pendiente (`BLOCKED_HARDWARE`) |
| Háptica `FlexPWM4`, GPIO, ADC, LED `LP5562` y energía `BQ2742X` | `IMPLEMENTED_UNVERIFIED` | Lógica, límites, watchdog y fallos I2C probados en host; etapa PWM y lectura eléctrica real `BLOCKED_HARDWARE` |
| Wi-Fi (`suf_wifi_guard` + `stadiacast_proto` + `wifi_manager`) | `PASS_AUTOMATED` / `NOT_IMPLEMENTED` | Validación BLE provisioning WPA2-PSK/AES RSA-2048, filtro SNI Clearcut y `WireHeader2` en `PASS_AUTOMATED`. Radio nativa SDIO y firmware WLAN `NOT_IMPLEMENTED` |
| SUF Studio (paneles BT/Audio/Wi-Fi, monitor ES/EN), CLI y auditoría ARM (`arm_linkage_audit`) | `PASS_AUTOMATED` | 76 pruebas Python, `node --check`, `arm_linkage_audit.py --check` (`PASS`) y `verify-manifest` (6/6). Firma macOS ad-hoc, uso con mando real `BLOCKED_HARDWARE` |
| Carga autónoma, uso sin batería y suspensión física `STOP` | `NOT_IMPLEMENTED` | Máquina de estados de suspensión simulada en `bt_runtime`/`power`; límites físicos de cargador sin modificar |

---

La tabla anterior corresponde a `audit1` (preservada como línea base). [Comparación 0.2.0-alpha y 0.3.0-alpha](SOFTWARE_COMPLETION_REPORT.md).

# Funciones de audit1

| Función | Estado verificable | Límite |
|---|---|---|
| USB Universal, Stadia, XInput, DS4 y Switch | PASS_AUTOMATED | Estructura de descriptores. Ver PROTOCOL_VERIFICATION.md |
| 17 botones, gatillos, curvas, remapeo, precisión, deadzones y calibración | PASS_AUTOMATED | Transformaciones de software. Inversión configurable pendiente |
| GPIO, Hall, ADC, LED y lectura I2C | IMPLEMENTED_UNVERIFIED | Sin calibración individual ni validación eléctrica |
| 125, 250, 500 y 1000 Hz | PASS_AUTOMATED | Intervalos nominales. Tasa efectiva BLOCKED_HARDWARE |
| Vibración, claves y ajustes | PASS_SIMULATED | Solo lógica. Motores físicos inhibidos. Ajustes volátiles |
| Carga autónoma, uso sin batería y suspensión real | NOT_IMPLEMENTED | No se modifican límites de carga |
| BLE Xbox, Classic HID, reconexión y radio | NOT_IMPLEMENTED | Hay estructuras auxiliares y extractor local |
| Wi-Fi, Opus, UAC, A2DP, voz y micrófono | NOT_IMPLEMENTED | Sin transporte activo |
| Studio y CLI | PASS_SIMULATED | Solo diagnóstico en modo físico |
