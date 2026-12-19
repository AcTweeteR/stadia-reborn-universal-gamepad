# Energía y vibración

El firmware distingue lectura del medidor BQ2742x, lectura del cargador BQ25601 y presencia de batería. Un SOC superior a 100 invalida la lectura. OTG se distingue de una fuente de entrada. El USB de configuración expone los indicadores de validez y los lectores Python preservan los informes de audit1. Las pruebas ejercitan valores imposibles y fallos de lectura.

El decodificador de vibración de Switch adopta la función MIT del upstream y convierte el resultado a la escala SUF. El procesamiento USB deja de usar el último envío de entradas como reloj de una orden de vibración. Desconexión, suspensión y cambio de perfil limpian ese estado. Las salidas PWM continúan deshabilitadas hasta validar temporización, cableado de fallos y límites del motor. El sueño profundo y la política autónoma de carga quedan pendientes. No se cambian límites de tensión, temperatura ni corriente.

Se contrastaron REG08 en [BQ25601](https://www.ti.com/lit/ds/symlink/bq25601.pdf) y BAT_DET en [BQ27421-G1](https://www.ti.com/lit/ug/sluuac5c/sluuac5c.pdf).

La espera de periféricos de 0.2.0-alpha sondea COUNTFLAG y tiene límite. Descarta el primer intervalo parcial y devuelve error si el temporizador se detiene. SysTick conserva la frecuencia nominal, pendiente de verificar sobre placa.
