# Software pendiente

| ID | Área | Tarea | Dependencia |
|---|---|---|---|
| BT | Bluetooth | Scheduler ACL TX y enlace de L2CAP con SDP/HID Classic, ATT/GATT, seguridad, bonding y claves | Transporte y banco de pruebas, elección de pila y licencia |
| AUDIO | Audio | Integrar TinyUSB/SAI y DMA, manejo asíncrono y códec de placa | Confirmar contrato de clocks y enrutado analógico |
| WLAN | Wi-Fi | Radio nativa y receptor autorizado | Firmware WLAN, interfaz física y protocolo compatible |
| USB | Compatibilidad | Completar identidad y modos Switch, interoperabilidad DS4 | Capturas del host y VID/PID asignados |
| NOR | Ajustes | Backend en RT1061 y guardado de Studio a NOR | Regiones verificadas, ejecución fuera de la NOR durante su modificación |
| POWER | Energía | Habilitar señal de fallo PWM y reanudación | Medición de placa y comportamiento OEM |
| TOOLS | Flasheador | Elegibilidad de respaldo y recuperación real | Cargador y validación física específica |
| QA | Revisión | Cotejar fuentes y licencias restantes; validar plataformas | Acceso a repositorios y equipos de ensayo |

El diario migra la versión 1 a 2 en memoria. El adaptador NOR revalida identidad y geometría, alinea sectores, separa reservas de rangos protegidos y divide cada programación por página. El marcador se programa al final y se conserva la copia anterior. No se ha asignado una dirección al mando. Permanecen volátiles los cambios de configuración en el firmware experimental.
