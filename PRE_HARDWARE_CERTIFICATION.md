> **0.4.0-alpha.** [Resultado vigente, pruebas y pendientes](VALIDACION_040.md). La instalación física sigue bloqueada. El contenido siguiente corresponde a revisiones anteriores.

Para 0.2.0-alpha se mantiene la instalación deshabilitada. Consulta [resultado de software](SOFTWARE_COMPLETION_REPORT.md).

# Dictamen de preinstalación

**No se concede PRE_HARDWARE_READY.** Se conserva v0.1.0-alpha.audit1 en canal experimental y la telemetría sigue indicando 0.1.0. No hay resultado físico. Los identificadores USB de referencia no acreditan titularidad para distribuir, certificación MFi ni autenticación de consola.

| Estado | Alcance |
|---|---|
| PASS_AUTOMATED | Estructura ELF/BIN, descriptores, pruebas locales y hashes |
| PASS_SIMULATED | I2C simulado, transporte de prueba, respaldos, cortes y lectura posterior |
| UPSTREAM_VERIFIED | Capturas publicadas en stadia-controller-re para su propia placa y firmware |
| IMPLEMENTED_UNVERIFIED | Arranque directo, GPIO, ADC, LEDs y transporte USB de SUF |
| NOT_IMPLEMENTED | Instalación, recuperación real, audio, Bluetooth operativo, WLAN propia, persistencia física, PWM activo y certificación de plataformas |
| BLOCKED_HARDWARE | Identidad, mapa efectivo, carga, enumeración, temporización, consumo y comportamiento del ejemplar |

La prohibición de instalar se mantiene incluso si los hashes coinciden. El manifiesto declara installation_allowed=false. Para reabrir el dictamen deben resolverse primero los pendientes de software de BLOQUEOS.md y revisarse el contrato del cargador, la protección de regiones y la recuperación.
