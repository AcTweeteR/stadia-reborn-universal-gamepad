# Audio de SUF

| Componente | Implementación | Verificación |
|---|---|---|
| PCM USB a placa, estéreo S16LE a 48 kHz | Cola circular, conversión, salida por bloques y contador de underruns | PASS_AUTOMATED |
| PCM placa a USB, mono S16LE a 48 kHz | Cola circular, fragmentación, control de consentimiento y contador de overrun | PASS_SIMULATED |
| Reloj asíncrono | Cálculo Q16.16 a partir de recuentos en la misma ventana temporal | PASS_AUTOMATED |
| Detección TS3A227E | Interpretación de TRS, CTIA y OMTP, filtrado de bits reservados y debounce | PASS_SIMULATED |
| Identificación WM8904 | Lectura I2C del identificador de 16 bits previa a escrituras | PASS_SIMULATED |
| DMA, reloj SAI y rutas analógicas | Pendientes de integración | NOT_IMPLEMENTED |
| UAC compuesto con HID o XInput | Pendiente de integración | NOT_IMPLEMENTED |
| A2DP Sink, HFP/HSP y audio de red | Pendientes de integración | NOT_IMPLEMENTED |

Audit1 conservaba un control experimental de códec con pruebas de I2C simuladas. El módulo `firmware/audio/pcm_stream.c` añade el transporte reproducible por separado. Sus dos colas contienen 256 muestras por canal, 1536 bytes de carga en conjunto y hasta 5,33 ms de audio por dirección. Se aceptan paquetes completos de hasta 49 marcos USB y se informa de descartes. Antes de entregar captura el módulo exige consentimiento en la sesión en curso. Revocar o detener borra los datos en cola. Solo se rellenan con ceros las muestras de **reproducción** ausentes al solicitar un bloque. Una lectura de captura sin datos produce longitud cero.

USB y las notificaciones DMA deben pasar por un único ejecutor serializado. El adaptador de placa aporta los buffers DMA, invalida o limpia la caché, establece la ruta analógica y cancela las transferencias pendientes al perder permiso de captura o reiniciar el reloj. Los buffers DMA y las transferencias USB ya entregadas a la pila quedan fuera de la memoria gestionada por PCM. El adaptador debe descartar las finalizaciones de una sesión anterior antes de permitir otra. Para medir realimentación debe contar marcos SAI efectivos y eventos SOF sobre exactamente la misma ventana. El cálculo no corrige deriva por sí mismo. Falta realimentar al host y elegir tamaño de bloque y ventana con medidas de latencia.

El detector anterior usaba el bit de detección de 3 polos como si fuera el indicador de inserción y deducía teclas a partir de bits reservados. TI separa los resultados de detección, en 0x0B, de los eventos de pulsación y liberación, en el registro 0x02 de lectura destructiva. Los umbrales de teclas dependen del sesgo del micrófono. La lectura del registro 0x0B no acredita ese ajuste. [TI SCDS358B, tablas 3 y 12](https://www.ti.com/lit/ds/symlink/ts3a227e.pdf)

El escaneo de gomezluisj identifica WM8904 a 0x1A y TS3A227E a 0x3B. Eso permite contrastar los identificadores. No determina si el micrófono integrado es analógico o digital en la placa ni la conexión del ADC, si se comparte con el jack ni qué reloj gobierna SAI. El WM8904 admite entradas analógicas y digitales, I2S y roles de reloj maestro o esclavo. Se consultó el driver ALSA para ubicar la secuencia de reloj y ajuste digital. Su licencia GPL-2.0-only impide incorporarlo al módulo MIT en los términos del proyecto. MCUXpresso documenta APIs portables de WM8904 y SAI/eDMA. Antes de incorporar un driver de placa hay que fijar su revisión y dependencias y verificar pinmux, relojes, DMAMUX y recorrido del jack. La inicialización experimental heredada permanece fuera del arranque. No se ha importado código externo de audio.
[Captura del hardware](https://github.com/gomezluisj/stadia-controller-re/blob/94a19710032d820ab80d636a974c0f32e98e25d9/evidence/cdc_i2c_scan.log) · [Cirrus Logic WM8904](https://www.cirrus.com/docs/ds/wm8904-datasheet.pdf) · [Linux ALSA](https://github.com/torvalds/linux/blob/master/sound/soc/codecs/wm8904.c) · [MCUX WM8904](https://mcuxpresso.nxp.com/api_doc/dev/4575/a00064.html) · [MCUX SAI eDMA](https://mcuxpresso.nxp.com/api_doc/dev/4367/a00086.html)

TinyUSB documenta un ejemplo de auricular UAC1 a velocidad completa y UAC2 a alta velocidad. La copia vendorizada en SUF es anterior y cuenta con controladores y formato de feedback propios de esa revisión. Conviene reutilizar esas APIs al activar UAC y comprobar el formato de realimentación que espera cada host. Para USB compuesto se deben probar descriptores, alt settings, presupuesto isócrono y la errata del controlador USB del RT1061 antes de activar reproducción o micrófono. El arranque actual sigue sin anunciar UAC. [Ejemplo TinyUSB](https://docs.tinyusb.org/en/stable/examples/device/uac2_headset.html) · [API de audio TinyUSB](https://docs.tinyusb.org/en/latest/reference/class/audio.html)

A2DP Sink permitiría evaluar reproducción desde hosts que admitan el rol Source. HFP/HSP requiere negociar el rol correspondiente y transportar audio SCO/eSCO. El transporte HCI UART por sí solo no confirma la ruta física SCO, ni el consumo o la coexistencia con HID. Gotham y receptores externos son alternativas independientes para estudiar Opus y voz bidireccional.

El test independiente verifica muestras de signo opuesto y extremos, intercalado estéreo, circulación repetida, underrun y overrun, consentimiento, longitud de captura, reinicio, contadores y valores de referencia de realimentación. El test de codec y jack usa periféricos simulados. Aún faltan medidas de consumo, latencia, continuidad analógica, relojes y desconexión física.

