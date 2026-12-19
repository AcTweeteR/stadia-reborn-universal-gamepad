# SUF · Auditoría independiente de v0.1.0-alpha

**No instalar.** Se conserva la serie experimental 0.1.0. El paquete audit1 sirve para análisis offline. El primer contacto con el mando se limita al inventario y a observar el firmware original.

La revisión partió de bb53ed9 en main, sin cambios locales ni remoto configurado. Se revisó el historial de cinco commits y se inventariaron 310 archivos iniciales, incluidos 205 de TinyUSB. El recuento incluye código proveedor ajeno a la compilación. Se contrastaron las rutas activas del firmware, pruebas, herramientas y declaraciones de las fases 0–9. No se completó una inspección manual línea a línea de cada dependencia, rama externa o imagen histórica. Los hashes de proveedor permiten identificar la copia local, sin demostrar su equivalencia con una versión publicada.

Tres revisores trabajaron en arranque, USB y herramientas. Los dos últimos revisaron además cambios ajenos en configuración y herramientas. La segunda pasada detectó informes de simulación ambiguos, un CRC obsoleto y límites incompatibles. Se corrigieron y se repitieron las pruebas. [Hallazgos](FINDINGS.md) · [Correcciones](FIXES.md) · [Pruebas](TEST_REPORT.md) · [Referencias](UPSTREAM_COMPARISON.md) · [Dictamen](PRE_HARDWARE_CERTIFICATION.md).

## Decisión de arquitectura

Mantener tres rutas separadas. A conserva SUF para HID y control de entradas, donde es posible comprobar estructuras en host. B conserva los parches locales de imágenes conocidas solo para investigación. Preservar el audio original es una hipótesis razonable que requiere comparar la misma revisión antes y después. Verificar el hash de entrada y los bytes esperados no demuestra seguridad al arrancar. C conserva el firmware original como punto de referencia y evalúa receptores opcionales externos con Gotham. Bruce y Gotham tienen builds, servicios y compatibilidad distintos. No intercambiar mapas, offsets ni blobs. La estrategia C permite investigar Wi-Fi sin condicionar el uso por cable al receptor.

El componente integrado reutilizado es TinyUSB. La evidencia de gomezluisj se empleó para corregir el formato HCD, revisar GPIO, ADC y cotejar trazas. No se importó su programa completo, que presupone otro arranque y usa CDC y un bucle propio. No se incorporaron binarios propietarios ni herramientas externas de desbloqueo. No se desarrolló ni validó una vía para eludir la protección del arranque.
