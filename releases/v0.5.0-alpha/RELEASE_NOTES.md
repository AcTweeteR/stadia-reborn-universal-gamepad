# SUF 0.5.0-alpha · Solo análisis

**Ninguna de las seis imágenes se ha probado en un mando. No ejecutar en RAM ni escribir en flash.** El manifiesto declara `installation_allowed=false` y `hardware_certified=false`.

- Perfil Stadia con informe USB 3 de 11 bytes, orden de botones corregido, cruceta y controles multimedia. El diagnóstico de Studio también admite el formato de 10 bytes anterior.
- Relojes del RT1061 calculados a partir de sus registros. La variante de integración incorpora la preparación de SAI1 y el controlador FlexPWM4 con corte por fallo o falta de actualización. Audio y motores físicos desactivados.
- Correcciones de alimentación, secuenciación y silencio del WM8904. La retirada de auriculares revoca la autorización de captura desde la primera lectura sospechosa. La lectura opcional de teclas del TS3A227E requiere detección ya activa.
- Studio para macOS ofrece diagnóstico USB y consulta de audio. El [puente de entradas](../../PUENTE_ES.md) opcional se ejecuta por separado.

Véanse [pruebas y límites](../../VALIDACION_050.md), [enlace de las imágenes](ARM_LINKAGE.md), [manifiesto](manifest.json) y [sumas SHA-256](SHA256SUMS.txt). El ZIP de análisis contiene los BIN. Git conserva código y metadatos.
