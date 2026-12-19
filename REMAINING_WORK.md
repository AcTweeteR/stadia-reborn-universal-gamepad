> **0.4.0-alpha.** [Resultado vigente, pruebas y pendientes](VALIDACION_040.md). La instalación física sigue bloqueada. El contenido siguiente corresponde a revisiones anteriores.

## Actualización posterior a b4bc084 — no instalar

El estado de v0.3.0-alpha que sigue es histórico. Véase [validación local](VALIDACION_LOCAL.md).
Se corrigió la búsqueda de interfaces TinyUSB, el bombeo por SOF y el rearme RX.
La caché ya tiene callbacks en integración. Faltan transferencias físicas SAI/eDMA,
inicialización y comprobación TRNG, placa y radio reales, NOR, PWM, Wi-Fi y recuperación.

# Trabajo pendiente y estado tras `v0.3.0-alpha`

En `v0.3.0-alpha` (`installation_allowed=false`, `hardware_certified=false`) la pila software principal queda implementada y verificada en simulación/host y compilación cruzada ARM (`arm_linkage_audit.py --check`: `PASS`). El trabajo restante se concentra en la habilitación física sobre placa real (`B-001` / `B-002`) y brechas de seguridad/radio específicas.

## Resuelto en software (`v0.3.0-alpha`)

| Módulo / Área | Implementación completada en `v0.3.0-alpha` | Evidencia |
|---|---|---|
| **Bluetooth transporte y servicios Classic** | `hci_dispatch`, `sdp_classic`, `hid_classic` (SDP + HIDP para Switch Pro `057E:2009` + HD Rumble y Universal HID) | `test_hci_dispatch`, `test_bt_classic_services` |
| **Bluetooth BLE HOGP y criptografía** | `ble_crypto` (AES-128, `c1`, `s1`) y `ble_hogp` (ATT/GATT, SMP Legacy Pairing, `EDIV`/`Rand` deterministas vía `suf_smp_e` con rechazo `0x201B`, Xbox Series `045E:0B13` w/ MSD Tizen + Universal BLE) | `test_ble_hogp` (7 suites) |
| **Runtime unificado Bluetooth** | `bt_runtime` (máquina de estados Classic + BLE, 4 slots de host, degradación `NO_HCD`, suspensión y recuperación ante fallos) | `test_bt_session` (4 suites) |
| **Audio y puente TinyUSB UAC2** | `sai_edma` (ping-pong 48 frames, `g_sai_dma_buffers` `576 B` en `.ocram_dma` @ `0x20200060`, `suf_sai_edma_t = 48 B` ARM, `NULL` fail-closed), `audio_runtime` y `usb_audio` (`integration` 241 B) | `test_audio_integration` (15/15) |
| **Runtime cooperativo principal** | `suf_runtime` (`core/runtime.c`) integrado en los 6 binarios ARM (`default`, `integration`, `minimal_usb`), aislamiento de fallos (`SUF_FAULT_*`) | `test_runtime_integration` (Escenarios A–J + soak 10k) |
| **Diagnóstico, Studio y Wi-Fi** | Vendor `0xF8` redactado, paneles BT/Audio/Wi-Fi (re-render ES/EN de `state.btStatus`), paquete macOS `arm64` (`PyInstaller==6.22.3`), `stadiacast_proto` y `arm_linkage_audit` | `pytest` (77 passed), `arm_linkage_audit.py --check` |

## Pendiente real (priorizado)

| Prioridad | ID | Área | Tarea pendiente | Dependencia / Nota técnica |
|---|---|---|---|---|
| **P0** | `HW-BRINGUP` | Placa RT1061 | Bring-up físico en mando Stadia experimental (`B-001`): relojes, ADC/Hall, I2C (`LP5562`, `TS3A227E`, `WM8904`, `BQ2742X`), PWM háptico y UART HCI | Unidad física disponible y banco de medida autorizado |
| **P0** | `BT-HCD` | Bluetooth | Extracción local del patchram `BCM43458F` (`.hcd`) mediante `suf-cli extract-hcd` y validación en UART real (`B-002`) | Volcado autorizado local (no redistribuible en el repo) |
| **P0** | `BT-TRNG` | Seguridad BLE | Conectar el callback de entropía en `hal_rt1061.c` (`.get_entropy = NULL` en `v0.3.0-alpha`, fail-closed) al periférico TRNG del `MIMXRT1061` | Requisito obligatorio antes de permitir emparejamiento BLE en hardware |
| **P0** | `AUDIO-DMA` | Audio `SAI1`/eDMA | Completar ops físicas TCD/clocks y D-cache en `hal_rt1061.c` (`g_sai_dma_buffers` `576 B` ya ubicado en `.ocram_dma` @ `0x20200060` en Wave 6) | Coherencia DMA / D-cache en Cortex-M7 (`32 B` alineado) |
| **P1** | `NOR-PERSIST` | Ajustes y bonding | Backend NOR físico (`FlexSPI`), guardado desde Studio (`0xF6`) sin interferir con `BEE Region 1` ni `Bootloader KVS`, y persistencia NOR de slots/claves BLE (`EDIV`/`Rand` deterministas ya en Wave 6) | Regiones verificadas en flash real y ejecución fuera de NOR durante programación |
| **P1** | `BT-LESC` | Seguridad BLE | Añadir soporte LE Secure Connections (ECDH P-256) sobre `ble_crypto`/`ble_hogp` para hosts que rechacen Legacy Pairing | Ampliación criptográfica y pruebas de interoperabilidad |
| **P1** | `WLAN-SDIO` | Wi-Fi | Driver SDIO nativo para radio WLAN en RT1061, carga de firmware WLAN extraído localmente e integración nativa de `stadiacast` en placa | Firmware WLAN, interfaz física y protocolo verificado |
| **P2** | `MAC-NOTARY` | SUF Studio | Firma con Developer ID y notarización Apple para el paquete macOS `arm64` (actualmente firma ad-hoc) | Cuenta Apple Developer y entorno de firma |
| **P2** | `QA-PLAT` | Certificación | Validación física completa por plataforma (Windows, macOS, Linux, Steam Deck, Android, iOS/tvOS, Tizen/webOS, Switch/Switch 2) | Superar `B-001` y registrar resultados en `COMPATIBILITY_MATRIX.md` |

## Nota heredada sobre diario y NOR (`0.2.0-alpha`)

El diario migra la versión 1 a 2 en memoria. El adaptador NOR revalida identidad y geometría, alinea sectores, separa reservas de rangos protegidos y divide cada programación por página. El marcador se programa al final y se conserva la copia anterior. No se ha asignado una dirección al mando. Permanecen volátiles los cambios de configuración en el firmware experimental mientras no se habilite el backend NOR físico.
