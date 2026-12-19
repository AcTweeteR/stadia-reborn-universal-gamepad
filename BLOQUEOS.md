> **0.4.0-alpha.** [Resultado vigente, pruebas y pendientes](VALIDACION_040.md). La instalación física sigue bloqueada. El contenido siguiente corresponde a revisiones anteriores.

Consulta [trabajo restante](REMAINING_WORK.md) y [dependencias físicas](HARDWARE_DEPENDENCIES.md) para 0.2.0-alpha.

# Bloqueos de audit1

## Trabajo de software abierto

1. Confirmar el contrato de entrada y Boot Data del cargador, limitar configuración heredada y verificar transición RAM, XIP y recuperación. Falta trazabilidad de una imagen de prueba autorizada.
2. Integrar recepción UART, control de flujo, respuestas y timeouts HCI, SDP/L2CAP, GATT, emparejamiento, claves y reconexión. Falta autenticar procedencia y compatibilidad del HCD.
3. Completar rutas SAI y DMA, control del WM8904 y TS3A227E, sincronización UAC y privacidad. Falta un receptor de red integrado con autenticación.
4. Completar Studio para observación física, calibración, restauración y verificación. Falta instalador autónomo validado. El entorno fijado es de desarrollo.
5. Sustituir respuestas nominales DS4 y Switch, integrar inversión de ejes, validar VID/PID y comprobar protocolos de consola. Falta cerrar licencias y equivalencia de archivos de terceros.
6. Implementar backend NOR tras verificar sectores. El interruptor de funcionamiento sin batería y autoapagado no habilita esas funciones físicas.

## Evidencia estrictamente física

- Revisión, número de serie, firmware, chip NOR, mapa y dos lecturas coincidentes de la misma unidad.
- FlexRAM real, relojes, watchdog, arranque y reinicio, caché y DMA.
- Pines y calibración individuales, latencia, tasa efectiva y juegos en cada host.
- Tensión, consumo, carga, temperatura, Hall, PWM, LEDs y suspensión.
- HCD de la unidad, radio, coexistencia, pérdidas y reconexión.
- Jack, micrófonos, calidad del audio y deriva bajo carga USB.
- Recuperación, persistencia y retorno al firmware original una vez que haya una ruta validada.
