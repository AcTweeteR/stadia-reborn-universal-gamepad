En 0.2.0-alpha, abre la pestaña Entradas en Studio, pulsa un botón del mando y selecciónalo. La etiqueta de observación indica origen navegador y la etiqueta de simulación indica un mando sintético.

# SUF Studio experimental

Para el mando real, sigue [primera conexión](../HARDWARE_VALIDATION_ES.md). Las órdenes de instalación de la versión anterior quedan retiradas.

Para ensayar, abre Terminal en la raíz y ejecuta `tools/.venv/bin/python tools/suf-studio/app.py --mock`. Comprueba la etiqueta de simulación, cambia el idioma ES/EN y utiliza los controles de perfil y ajustes. Una copia simulada no sirve para restaurar el mando. No introduzcas datos de tu unidad en la demostración. Cierra el servidor con Ctrl+C. El transporte se elige al iniciar y no se cambia desde el navegador. La demostración y la simulación comparten actualmente una única sesión ficticia. No hay un tercer asistente autónomo ni instalador firmado.

Para una futura sesión con SUF autorizar primero la carga de firmware según el plan físico. Después, tools/.venv/bin/python -m tools.diagnostics.calibration propone campos ADC mediante consultas de solo lectura y muestra en Terminal los pasos de reposo y recorrido. Este comando requiere una única interfaz de configuración SUF identificable.
