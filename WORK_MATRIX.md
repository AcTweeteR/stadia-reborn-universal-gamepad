# Matriz de trabajo

| ID | Subsistema y problema inicial | Desarrollo y dependencia | Referencia y evidencia | Implementar y probar sin mando | Estado |
|---|---|---|---|---|---|
| RT | Arranque y periféricos, reloj asumido | Medir reloj de arranque, UART aislado y límites. Cargador y reset de placa pendientes | SDK RT1061 y programa upstream | Backend y pruebas de temporización abstracta sí | PARTIAL / PASS_SIMULATED |
| BT | HCI sin host | Parser, arranque con ACK y fragmentación ACL. Faltan servicios y claves | bt_hid.h y trazas Classic | Transporte y máquina de estados sí | PARTIAL / PASS_SIMULATED |
| AUDIO | Sin PCM | Colas, consentimiento, adaptador UAC. Faltan callbacks y enrutado de placa | Hojas TI/Cirrus y TinyUSB | Transporte independiente sí | PARTIAL / PASS_SIMULATED |
| WLAN | Sin receptor integrado | Separar opciones nativa, OEM y externa. Falta transporte autorizado | StadiaCast, StadiaRemote y receptor ESP32 | Evaluación documental sí | NOT_IMPLEMENTED |
| USB | Respuestas nominales y sesiones obsoletas | NACK, consistencia de sesión, perfiles limitados | Contrato HID y trabajo anterior | Descriptores y lógica sí | PARTIAL / PASS_AUTOMATED |
| INPUT | Sin inversión ni lectura ADC para calibrar | Máscara y migración, informe F0 y asistente | Descriptores propios y pinout MIT | Cálculo y datos brutos sintéticos sí | IMPLEMENTED_UNVERIFIED / PASS_AUTOMATED |
| PWR | Lecturas ambiguas y motores inhibidos | Validez de medición, vigilancia de motor y código MIT de amplitud | TI REG08 y bt_hid.h | Interpretación y límites sí | PARTIAL / PASS_SIMULATED |
| NOR | Diario sin geometría | Política explícita de sectores, escritura por página y recuperación | Diario audit1 | Simular flash sí | PARTIAL / PASS_SIMULATED |
| STUDIO | Sin monitor ni distribución | Gamepad API, modo simulado, empaquetado portable arm64 | Browser y PyInstaller | Interfaz, origen y paquete sí | IMPLEMENTED_UNVERIFIED / PASS_AUTOMATED |
| FLASH | Imagen sin vínculo a destino | Inspector IVT y manifiesto de solo lectura | Formato de enlace SUF | Validar ficheros sí | PARTIAL / PASS_AUTOMATED |
| QA | Revisión externa incompleta | Cotejar fuentes y licencias pendientes | UPSTREAM_COMPARISON.md | Parcial según disponibilidad | PARTIAL |
