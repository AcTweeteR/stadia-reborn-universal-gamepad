Los candidatos de prueba se amplían en [validación USB](USB_PROFILE_VALIDATION.md).

# Compatibilidad pendiente por plataforma

Cada fila incluye todas las variantes nombradas. Ninguna se ensayó con SUF. El perfil es una propuesta para probar. En cada dispositivo registrar reconocimiento, botones y juego por separado, versión del SO y si se usó software adicional.

| Equipo | Primer ensayo | Segundo ensayo |
|---|---|---|
| Windows 10 y 11 | XInput USB | Universal y Steam Input |
| macOS Intel y Apple Silicon | Universal USB | Stadia y DS4 |
| Linux, Steam Deck y Raspberry Pi | Stadia USB | Universal con y sin Steam Input |
| iPhone, iPad, Apple TV 4K | Firmware OEM Bluetooth si está disponible | SUF solo cuando exista radio |
| Android, Lenovo Tab M11, Android TV, Google TV, Shield y Fire TV | Universal USB si hay host | Comparar juego local y streaming |
| Samsung Tizen y LG webOS | HID por USB donde sea viable | BLE pendiente |
| Switch y Switch 2 | Analizar negociación USB | Classic pendiente |
| RetroArch, emuladores y juego en streaming | Registrar primero el host | Comparar mapeo propio y del juego |

Reconocimiento, botones, juego y necesidad de intermediarios quedan BLOCKED_HARDWARE para los perfiles USB implementados. Vibración física, audio, micrófono y reconexión Bluetooth quedan NOT_IMPLEMENTED en SUF para todas las filas. XInput no acredita autenticación Xbox. No se afirma MFi, compatibilidad PS5 ni soporte nativo por semejanza de identificadores.
