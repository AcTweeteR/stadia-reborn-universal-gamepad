# Cambios y comprobaciones

| Commit | Alcance | Evidencia |
|---|---|---|
| f63331d | Lectura HCD, batería, calibración y rechazo de persistencia ficticia | Truncamientos y casos negativos |
| 9ccd65b | Host y origen local, separación del simulador, transferencias cortas | FastAPI TestClient y CLI |
| bee2f68 | VTOR, MSP, DMA, GPIO, PLL, ADC y aislamiento de periféricos | ELF y verificador de enlaces |
| d7679b4 | HID, orden de respuestas y retirada de UAC | 60 descriptores |
| 9d0bcfb | Región, simulación explícita y comparación por bloques | Error inyectado en el último bloque |
| a2c4e9d | Dos registros alternos, CRC, verificador de Slot B y límites | 417 presupuestos de escritura, 208 corrupciones y fuzzing |
| cc06980 | Inventario privado, política de red y captura | Pruebas sin abrir dispositivos |
| 574ef1a | Entorno Python y empaquetado experimental | Comparación de dos compilaciones |

El diario escribe primero en la unidad inactiva, comprueba los datos y programa al final un marcador independiente. La secuencia participa en el CRC. Se evitan escrituras idénticas. Si ambos registros son inválidos y hay datos, se bloquea el guardado. Un fallo en la primera inicialización puede exigir intervención. No se ha implementado migración entre versiones, desgaste físico, provisión segura de claves ni borrado de fábrica persistente. El CRC detecta corrupción accidental.
