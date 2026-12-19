Versión 0.2.0-alpha. Consulta [notas de versión](RELEASE_NOTES.md) y [resultado de software](SOFTWARE_COMPLETION_REPORT.md).

# Stadia Universal Firmware · 0.2.0-alpha

**Experimental. No instalar en el mando.** La revisión independiente retiró rutas que mostraban éxito sin demostrar el efecto físico. Solo está habilitado el diagnóstico de hardware. El paquete contiene imágenes de análisis.

- [Primera conexión y diagnóstico](HARDWARE_VALIDATION_ES.md)
- [Dictamen](PRE_HARDWARE_CERTIFICATION.md) y [auditoría](INDEPENDENT_AUDIT.md)
- [Funciones](FEATURE_MATRIX.md) y [plataformas](COMPATIBILITY_MATRIX.md)
- [Pruebas reproducibles](TEST_REPORT.md) y [memoria](FIRMWARE_MEMORY_MAP.md)
- [Studio y CLI](FLASHER_CERTIFICATION.md) y [seguridad](SECURITY_AUDIT.md)
- [Fuentes](UPSTREAM_COMPARISON.md) y [pendientes](BLOQUEOS.md)

Para ensayar sin mando usa `tools/.venv/bin/python tools/suf-studio/app.py --mock`. Las respuestas de esta sesión son simuladas. El entorno de referencia usa Python 3.13 y tools/requirements-audit.txt. Para reconstruirlo en otra copia crea tools/.venv con python3.13 -m venv y usa su pip con install -r tools/requirements-audit.txt. La instalación de dependencias requiere acceso al índice o una caché local. Studio opera en loopback.
