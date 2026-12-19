La tabla anterior corresponde a audit1. [Comparación 0.2.0-alpha](SOFTWARE_COMPLETION_REPORT.md).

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
