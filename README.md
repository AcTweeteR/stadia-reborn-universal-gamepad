# Stadia Universal Firmware · 0.5.0-alpha

**Solo simulación y análisis. Instalación bloqueada.** [Resultado actual y limitaciones](VALIDACION_050.md) · [Informe ARM](releases/v0.5.0-alpha/ARM_LINKAGE.md) · [Manifiesto](releases/v0.5.0-alpha/manifest.json)

En el Mac, abre `dist/SUF-0.5.0-alpha/SUF-Studio/SUF-Studio.app` y elige **Simular sin mando**. En **Entradas**, pulsa **Simular prueba** y **Simular audio**. Para probar el mando original, consulta la [guía del puente y del diagnóstico USB](PUENTE_ES.md). Sal de la aplicación para cambiar de modo. El modo de diagnóstico permite consultas. Ninguna imagen está autorizada para instalación.

## Documentación por área

Los documentos históricos reflejan la revisión que indica su título. Prevalecen las pruebas y pendientes de [0.5.0-alpha](VALIDACION_050.md).

- [Primera conexión y diagnóstico](HARDWARE_VALIDATION_ES.md)
- [Dictamen](PRE_HARDWARE_CERTIFICATION.md) y [auditoría](INDEPENDENT_AUDIT.md)
- [Funciones](FEATURE_MATRIX.md) y [plataformas](COMPATIBILITY_MATRIX.md)
- [Pruebas reproducibles](TEST_REPORT.md) y [memoria](FIRMWARE_MEMORY_MAP.md)
- [Studio y CLI](FLASHER_CERTIFICATION.md) y [seguridad](SECURITY_AUDIT.md)
- [Fuentes](UPSTREAM_COMPARISON.md) y [pendientes](BLOQUEOS.md)

Para ensayar sin mando usa `tools/.venv/bin/python tools/suf-studio/app.py --mock`. Las respuestas de esta sesión son simuladas. El entorno de referencia usa Python 3.13 y tools/requirements-audit.txt. Para reconstruirlo en otra copia crea tools/.venv con python3.13 -m venv y usa su pip con install -r tools/requirements-audit.txt. La instalación de dependencias requiere acceso al índice o una caché local. Studio opera en loopback.
