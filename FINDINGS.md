# Hallazgos por impacto

P0 indica riesgo de dañar la unidad o ejecutar operaciones reales inesperadas. P1 impide confiar en una función esencial. P2 altera resultados o interoperabilidad. P3 afecta a mantenimiento.

| Nivel | Evidencia en la entrega inicial | Situación tras la revisión |
|---|---|---|
| P0 | Studio admitía elegir transporte y ruta de proceso en la petición | Contenido en 9ccd65b. La API física queda restringida |
| P0 | Dos palabras sin borrar bastaban para iniciar Slot B. La IVT no acredita el contrato de carga | Se exige verificador independiente. Sin proveedor real ni instalación |
| P0 | PWM anulaba fallos. Registros de ADC, PLL, SAI y vectores incorrectos | Correcciones estáticas y motores inhibidos. Pendientes mediciones |
| P1 | HCI transmitía sin respuesta y exigía FC2E en el volcado | Extracción estructural corregida. Falta transporte bidireccional y pila |
| P1 | Micrófono emitía 96 ceros. OUT sin ruta de reproducción | Eliminado anuncio UAC. Falta PCM, reloj, DMA y control de códec |
| P1 | Guardar devolvía éxito antes de descartar la solicitud | Devuelve error. Diario simulado, sin backend NOR |
| P1 | HID de configuración mal encaminado en XInput y report maps divergentes | Matriz offline superada. Compatibilidad real pendiente |
| P1 | Batería ausente presentada al 100 %. Audio detectado por nombre genérico | Se usa el indicador de presencia y se retira la inferencia de audio |
| P1 | Copia parcial podía confundirse con completa y la verificación simulada era insuficiente | Metadatos de región y lectura de retorno comprobados en simulación |
| P1 | SPI de Switch y calibración DS4 contienen respuestas nominales | Siguen parciales. No interpretar como lecturas de sensores ni certificación |
| P2 | SET parcial de calibración, CRC obsoleto, ausencia de 125 Hz, simulación ambigua | Validación atómica, actualización de CRC, cuatro tasas y modo en JSON |
| P2 | Faltan inversión configurable, captura física en Studio, verificación de identidad y pruebas de juego | Trabajo de software abierto |
| P3 | TestClient avisa de obsolescencia de httpx | Dependencias registradas. Migración pendiente |
