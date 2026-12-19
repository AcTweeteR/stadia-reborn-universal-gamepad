[Resultado de 0.5.0-alpha](VALIDACION_050.md) · [Adaptadores experimentales de escritorio](PUENTE_ES.md)

Los candidatos de prueba se amplían en [validación USB](USB_PROFILE_VALIDATION.md).

# Compatibilidad pendiente por plataforma

Cada fila incluye todas las variantes nombradas. **Ninguna se ha ensayado con SUF en hardware físico (`NOT_TESTED`, bloqueado por [`B-001`](BLOQUEOS.md)).** En `v0.3.0-alpha`, los protocolos **Bluetooth Classic** (`Switch Pro 057E:2009` con HD Rumble y `Universal HID`) y **BLE HOGP** (`Xbox Series 045E:0B13` con descriptor MSD compatible con Samsung Tizen y `Universal BLE`) ya cuentan con implementación verificada en simulación/host (`PASS_SIMULATED`), pero su validación sobre consolas, ordenadores, teléfonos y televisores reales sigue `BLOCKED (B-001)`.

El perfil indicado en cada fila es una propuesta de ensayo. En cada dispositivo registrar reconocimiento, botones y juego por separado, versión del SO y si se usó software adicional.

| Equipo | Primer ensayo | Segundo ensayo | Preparación software en `v0.3.0-alpha` | Estado físico |
|---|---|---|---|---|
| **P0** · Windows 10 y 11 | XInput USB | Universal USB, BLE Xbox (`045E:0B13`) y Steam Input | USB XInput/Universal + BLE HOGP Xbox listos en simulación | `BLOCKED (B-001)` (`NOT_TESTED`) |
| **P0** · macOS Intel y Apple Silicon | Universal USB | Stadia, DS4 y BLE Xbox / Classic Switch Pro | USB + BLE HOGP + Classic listos en simulación | `BLOCKED (B-001)` (`NOT_TESTED`) |
| **P0** · Linux, Steam Deck y Raspberry Pi | Stadia USB | Universal USB (con/sin Steam Input) y Classic/BLE | USB + Classic + BLE listos en simulación | `BLOCKED (B-001)` (`NOT_TESTED`) |
| **P1** · iPhone, iPad, Apple TV 4K | Firmware OEM Bluetooth si está disponible | BLE Xbox (`045E:0B13`) / Classic Switch Pro tras desbloquear `B-001`/`B-002` + TRNG | BLE HOGP + Classic listos en simulación (requiere TRNG real en placa) | `BLOCKED (B-001)` (`NOT_TESTED`) |
| **P1** · Android, Lenovo Tab M11, Android TV, Google TV, Shield y Fire TV | Universal USB si hay host | BLE HOGP / Classic HID (comparar juego local y streaming) | USB + BLE HOGP + Classic listos en simulación | `BLOCKED (B-001)` (`NOT_TESTED`) |
| **P2** · Samsung Tizen y LG webOS | HID por USB donde sea viable | BLE HOGP Xbox (`045E:0B13`, incluye descriptor MSD Tizen) | BLE HOGP con descriptor MSD Tizen listo en simulación | `BLOCKED (B-001)` (`NOT_TESTED`) |
| **P2** · Switch y Switch 2 | Analizar negociación USB (`057E:2009` endurecido) | BT Classic Switch Pro (SDP + HIDP + HD Rumble) | USB Switch Pro endurecido + Classic Switch Pro 17 pasos en simulación | `BLOCKED (B-001)` (`NOT_TESTED`) |
| **Streaming / Emulación** · RetroArch, emuladores y juego en streaming | Registrar primero el host | Comparar mapeo propio y del juego; validar `stadiacast_proto` si aplica | Perfiles USB/BT + validador `stadiacast_proto` listos en host | `BLOCKED (B-001)` (`NOT_TESTED`) |

## No soportado / Fuera de alcance en `v0.3.0-alpha`

- **Consolas Xbox (Xbox One / Series X|S) nativas:** XInput USB no acredita autenticación Xbox ni chip de seguridad propietario; tampoco se garantiza aceptación en consola por BLE sin validación física.
- **PlayStation 5 (juegos exclusivos DualSense) y certificación MFi oficial:** no se afirma MFi, soporte DualSense ni compatibilidad nativa PS5 por semejanza de identificadores DS4.
- **Wi-Fi nativo en RT1061 (`stadiacast` en placa):** sigue `NOT_IMPLEMENTED` en firmware (solo existe política/validador en host `tools/wifi-companion/`).
- **Audio/micrófono físico en placa, vibración física `FlexPWM4` y reconexión BLE cifrada tras reinicio (`EDIV`/`Rand` en NOR):** implementados o simulados en software, pero `BLOCKED_HARDWARE` en todos los equipos hasta superar `B-001`.
