# Verificación de protocolos

## USB y HID

PASS_AUTOMATED para la estructura probada. Desde la raíz en macOS o Linux con Clang, ejecutar sucesivamente en una carpeta de trabajo de confianza.

```sh
cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -Ifirmware/usb -isystem third_party/tinyusb/src tests/firmware/test_usb_descriptors.c firmware/usb/usb_descriptors.c -o test_usb
./test_usb
```

60 combinaciones de cinco perfiles, cuatro tasas y tres estados de jack. El analizador independiente recorre la configuración, detecta colisiones de endpoints, cuenta bits por tipo e ID de informe y comprueba la ausencia de interfaces de audio incluso cuando se solicitan. Sin controlador USB físico ni transacciones en el bus. Full Speed nominal de 125, 250, 500 o 1000 Hz según bInterval de 8, 4, 2 o 1 ms. Medición efectiva BLOCKED_HARDWARE.

| Perfil | Entrada ID y bytes totales | Salida | Limitación |
|---|---|---|---|
| Universal | 01 de 16 | 02 de 5 | Vibración específica SUF |
| Stadia | 03 de 10 y 04 de 2 | 05 de 5 | Pendiente validar enumeración compuesta y batería |
| XInput | XUSB de 20 | Motores y LED | Sin autenticación de consola. Enlace del controlador Windows pendiente |
| DS4 | 01 de 64 | 05 de 32 | Datos de calibración nominales, sin IMU real |
| Switch | 30, 21 y 81 de 64 | 01, 10 y 80 de 64 | Requiere host que interprete la carga. Respuestas SPI sintéticas y subcomandos parciales |
| Configuración | F0 a F7 de 64 | F0 a F7 de 64 | Una petición pendiente. Esperar respuesta antes de la siguiente |

El [driver Linux revisado](https://github.com/torvalds/linux/blob/4dd10fbbeb9c33709edc89916e19c03c780a0751/drivers/hid/hid-google-stadiaff.c) valida el ID 5, campo 0 de dos valores, fuerte y débil de 16 bits en ese orden. El mapa y decodificador Stadia coinciden. Sin copiar código GPL.

IMPLEMENTED_UNVERIFIED para el transporte. La interfaz de configuración sigue siendo la 1 pero TinyUSB asigna instancia HID 0 con XInput y 1 con los demás perfiles. Se retiraron el número de serie constante, la atribución de fabricante Microsoft, el anuncio de activación remota y la selección indiscriminada de WinUSB. Solo XInput ofrece MS OS 1.0 XUSB10. Los VID y PID siguen siendo experimentales y su asignación para distribución queda sin demostrar. El cambio de perfil o tasa vía configuración espera a que se libere el endpoint de respuesta. Las respuestas Switch pendientes tienen prioridad sobre la entrada periódica. Hay que medir la pérdida de paquetes con comandos consecutivos y desconexiones.

## Audio

NOT_IMPLEMENTED para reproducción y captura. El callback IN enviaba 96 ceros y OUT no consumía PCM. No había DMA RX/TX conectado al códec. Se retiraron el silencio artificial y los endpoints de ambas direcciones. El código de control WM8904 y TS3A227E y las pruebas con I2C simulado no identifican por sí mismos los componentes ni validan su programación.

Antes de reactivar, confirmar revisión de placa, identificación I2C, alimentación, rutas del jack y micrófono integrado, relojes SAI, DMA y coherencia de caché. Con consentimiento local y mute inicial, ensayar PCM 48 kHz de 16 bits, 192 bytes estéreo OUT y 96 mono IN por ms nominal, compensación de deriva, desbordamientos, desconexión y silencio al retirar el jack. Repetir con HID activo y verificar que no se transmiten muestras antes del consentimiento.

[Android](https://source.android.com/docs/core/audio/usb) documenta un subconjunto UAC1 desde API 21. [Windows](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/usb-2-0-audio-drivers) incluye UAC2 desde 10 versión 1703. Conviene ensayar UAC1 para hosts limitados una vez resuelto el transporte. El controlador de audio TinyUSB incluido comprueba protocolo V2. Cambiar solo el descriptor no basta.

## Radio

NOT_IMPLEMENTED para audio inalámbrico. No se ha integrado negociación A2DP, voz HFP/HSP ni canal Wi-Fi autenticado de PCM u Opus. El procesamiento de comandos HCI aislados no demuestra transporte bidireccional, sincronización con respuestas, coexistencia HID, emparejamiento, reconexión ni audio LE. Registrar trazas con control de flujo y respuestas de la radio antes de habilitar perfiles.
