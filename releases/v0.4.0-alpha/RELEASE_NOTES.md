# SUF 0.4.0-alpha · Solo análisis

Seis imágenes experimentales del RT1061. No instalar ni ejecutar en el mando. El firmware carece de certificación física y el paquete excluye el HCD propietario de la radio.

- Las variantes estándar incorporan los servicios Bluetooth y el procesamiento de audio sin activar circuitos de audio.
- Las variantes de integración añaden TinyUSB UAC2 y el controlador experimental SAI1/eDMA. El permiso de audio de la placa está desactivado.
- Las variantes mínimas excluyen la pila Bluetooth y el transporte de audio.
- El manifiesto y SHA256SUMS.txt permiten comprobar los archivos. Su integridad no acredita el arranque ni la recuperación de una unidad.

Los binarios se generan localmente con tools/firmware-builder/package_release.py en un checkout Git. Las comprobaciones de enlace se aplican antes del empaquetado. Véase [validación y límites](../../VALIDACION_040.md).
