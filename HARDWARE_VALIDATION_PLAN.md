# Campaña de validación futura

Crear una ficha por combinación de unidad anonimizada, versión de sistema, juego, firmware, perfil y transporte. Conservar fecha, registro bruto, resultado esperado, resultado observado y asistencia externa. Repetir tras reiniciar. Ninguna simulación habilita automáticamente la fase siguiente.

| Etapa | Registro o criterio antes de avanzar |
|---|---|
| 1 Inventario | Comparar dos ejecuciones de tools.diagnostics.campaign sin y con mando |
| 2 Diagnóstico | Identidad, revisión, firmware y modo coinciden con la etiqueta y consultas independientes |
| 3 Referencia | Guardar resultados OEM y condiciones del ensayo manual |
| 4 Respaldo | Bloqueado. Requiere lector validado para la unidad y mapa verificado |
| 5 Integridad | Dos lecturas completas iguales, hashes, tamaño y regiones críticas, almacenamiento privado y prueba de recuperación |
| 6 RAM | Solo con procedimiento autorizado demostrado, alimentación estable y salida comprobada al original |
| 7 USB | Capturar enumeración y descriptores por perfil, 60 s de intervalos por tasa, mediana, p95 y pérdidas |
| 8 Controles | 17 botones, combinaciones, diagonales, centrado, extremos, gatillos, rebotes y remapeo |
| 9 Bluetooth | Validar radio y HCI antes de medir emparejamiento, cifrado, cambio de host y diez reconexiones |
| 10 Vibración | Verificar protecciones antes de activar motores por separado, parada y desconexión |
| 11 Audio | Confirmar mute inicial, inserción y retirada, dos canales, micrófonos por separado y juego simultáneo |
| 12 Energía | Medir consumo y temperatura en reposo, carga y suspensión sin cambiar límites |
| 13 Desbloqueo | Fuera de esta entrega. Requiere revisión de precondiciones y consentimiento específico para esa unidad |
| 14 Instalación | Bloqueada hasta verificar imagen, destino, recuperación y comparación completa posterior |
| 15 Reinicio | Comparar arranques en frío y caliente y fallback seguro |
| 16 Persistencia | Confirmar versión, CRC, valores tras reinicio y restauración de fábrica |
| 17 Plataformas | Repetir ficha por equipo, transporte y juego con y sin intermediario |
| 18 Recuperación | Comprobar retorno al original y repetir 1–3. Restaurar NOR no revierte un eFuse |

Ante calentamiento inusual, pérdida de identidad, error de lectura o hashes distintos, cancelar la progresión. No simular cortes reales de alimentación en una unidad sin recuperación probada.
