# SUF 0.2.0-alpha · avance funcional frente a audit1

La versión sigue en canal experimental con installation_allowed=false. Se partió del commit d3533372994180004955eccae9e41d0a9c67f35e, rama main. Se preservó audit1. No hubo mando conectado, ejecución de imágenes ni publicación remota. Queda software por completar y no se concede GOAL_COMPLETE.

| Funcionalidad | audit1 | 0.2.0-alpha | Evidencia | Pendiente |
|---|---|---|---|---|
| Controles USB | Calibración y sensibilidad | Inversión por eje, telemetría ADC y asistente de calibración de solo lectura | Vectores C, Python y monitor de Studio | Ensayo por plataforma |
| Ajustes | Diario lógico | Migración v1, recuperación de primera escritura interrumpida, geometría, regiones y páginas NOR | Simulación de dos sectores y cortes | Backend físico y reserva verificada |
| Bluetooth | Parser básico y plantillas | H4 incremental, bootstrap con ACK/créditos, UART RT1061, ACL RX y señalización L2CAP Classic | Tramas sintéticas y pruebas de fallos | Scheduler ACL TX, SDP/HID, BLE, claves y emparejamiento |
| Audio | Control parcial de códec | PCM estéreo/mono, consentimiento por sesión, realimentación UAC1/UAC2 y detección de jack | Secuencias PCM y USB simuladas | Callbacks TinyUSB, SAI/eDMA y ruta de placa |
| Micrófono | Desactivado | Consentimiento y rechazo de muestras DMA obsoletas | Simulación de revocación y reinicio | Ruta física y validación de privacidad |
| Wi-Fi | Política local | Evaluación del receptor y rutas | Documentación de terceros | Radio nativa y receptor integrado |
| Vibración | Motores desactivados | Decodificación MIT de amplitud, watchdog y limpieza de órdenes de sesión | Pruebas de límites y tramas | Etapa PWM física, señales de fallo |
| Batería y carga | Lecturas básicas | Validez de medidor y cargador separada, SOC imposible y OTG tratados | Fallos I2C y valores límite | Medidas de placa y suspensión |
| Studio | Diagnóstico y simulación | Monitor ES/EN con ejes, gatillos, botones y selección de dispositivo. Paquete macOS arm64 | Pruebas de navegador con fixture y captura de simulación | Comprobar mando real en navegador y SO. Firma ad hoc, sin notarización |
| CLI | Verificación de hashes y simulación | Inspección de vectores e IVT y vínculo del BIN con manifiesto y destino | Alteración de vectores, destino y registros duplicados | Cargador y recuperación físicos autorizados |

## Implementación, hallazgos y verificación

Se adaptó código MIT de gomezluisj para ACL y vibración. TinyUSB permanece como dependencia integrada. Classic y BLE, audio real en placa, Wi-Fi nativo, motores y guardado NOR siguen sin habilitar. Los módulos de HCI, UART, PCM y NOR se compilan para ARM y se prueban en host. El enlazador descarta los módulos todavía sin llamador en el flujo del BIN. Ver UPSTREAM_INTEGRATION_REPORT.md para las fuentes y decisiones.

La revisión detectó órdenes USB antiguas tras una reconexión, comandos Switch confirmados pese a no tener un backend, requisitos DS4 incompatibles con no disponer de IMU ni de MAC, borrado indirecto de la inversión desde clientes audit1 y un diario bloqueado tras corte en el primer guardado. Se corrigieron los falsos ACK, el estado de sesión, la extensión retrocompatible y la recuperación conservadora. La menor compatibilidad DS4 queda abierta y explícita.

Dos compilaciones independientes ARM GNU 16.2.0 verifican la misma estructura y SHA-256. RAM 23228 bytes y XIP 24884 bytes. En ambos ELF .text ocupa 22092 bytes, .data 48, .bss 1340 y .ocram_dma 3584. El enlace reserva 16 KiB de pila, sin medición física de su pico. Hay 203 comprobaciones C, 60 combinaciones de descriptores y pruebas separadas HCI, UART, Classic L2CAP, NOR y PCM/UAC. Se conservan 50.000 vectores de fuzzing y 417 presupuestos de corte en actualización. Se prueban 416 posiciones de corte antes del primer commit. Las 71 pruebas Python pasan con un aviso de obsolescencia de Starlette TestClient. Clang --analyze y ASan/UBSan no informaron de errores en lo ejecutado.

Para repetir, ejecutar desde la raíz.

```sh
make -B -C firmware verify-layout
make -C firmware host-test audit-test HOST_CC="clang -Werror -fsanitize=address,undefined"
tools/.venv/bin/python -m pytest -q -p no:cacheprovider tests
python3 tools/firmware-builder/hygiene_check.py
tools/.venv/bin/python -m tools.flasher.cli inspect releases/v0.2.0-alpha/suf-xip.bin --manifest releases/v0.2.0-alpha/manifest.json --json
```

HARDWARE_DEPENDENCIES.md lista las verificaciones de placa. REMAINING_WORK.md lista dependencias de software y prioridades. COMPATIBILITY_MATRIX.md y USB_PROFILE_VALIDATION.md conservan los perfiles candidatos por equipo. Para Mac M1 Pro y Android, comenzar por Universal HID USB durante la futura validación autorizada. iPhone y Apple TV 4K solo tienen una vía propuesta cuando se complete Bluetooth de SUF. La prueba en aplicaciones, Smart TV, Switch y servicios de streaming está pendiente.
