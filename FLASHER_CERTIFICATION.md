# Evaluación del flasheador experimental

**Instalación bloqueada.** No ejecutar instrucciones de escritura de la entrega anterior. Iniciar el diagnóstico con `tools/.venv/bin/python tools/suf-studio/app.py`. Añadir `--mock` para otra sesión simulada. Reiniciar para cambiar de modo.

| Alcance | Estado | Evidencia y límites |
|---|---|---|
| Filtrado de llamadas e imágenes desconocidas | PASS_AUTOMATED | Tests de CLI y FastAPI. Un IVT o puntero CSF por sí solo no autentica una imagen |
| Lectura, cancelación y hash de copia | PASS_SIMULATED | MockTransport y lecturas cortas inyectadas. Studio lee toda la región por bloques simulados y compara cada bloque tras una escritura. Las copias grandes usan ReadMemory simulado sin emular FlexSPI |
| Integridad de manifiestos | PASS_AUTOMATED | Esquema, tamaño, SHA-256, rutas y duplicados. Un hash local no prueba procedencia, versión ni compatibilidad física |
| Tramas SDP y flashloader | PASS_SIMULATED | Se separa la palabra HAB del informe de datos. Se rechazan tramas vacías o truncadas. Falta comparar trazas físicas |
| Enumeración y diagnóstico de audio | IMPLEMENTED_UNVERIFIED | Coincidencia de VID/PID. Un endpoint de audio sin asociación inequívoca queda sin verificar |
| Identidad PVT, estado del silicio y respaldo íntegro real | BLOCKED_HARDWARE | Faltan lecturas cruzadas, fabricante y capacidad NOR, revisión y asociación a una única unidad |
| Instalación RAM, NOR, restauración y desbloqueo físicos | NOT_IMPLEMENTED | Rutas bloqueadas. Sin verificación posterior de lectura, recuperación probada, confirmación vinculada al dispositivo ni cadena de arranque validada |

Una copia mediante FlexSPI implica escrituras de registros. Por eso también está bloqueada. Los ocho bytes de la ranura alternativa no demuestran que arranque. Verificar de forma independiente el mapa, el cargador autorizado y su protocolo, comparar dos lecturas completas y ensayar recuperación antes de habilitar instalaciones. No hay evidencia de arranque RAM previo al desbloqueo en esta entrega. Restaurar NOR no revierte un eFuse.
