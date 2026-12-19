# Stadia Universal Firmware 0.5.0-alpha

**Diagnóstico y simulación disponibles en el Mac. Firmware sin instalar y sin certificación física.** El 19 de diciembre de 2026 no se detectó un mando Stadia conectado al Mac. La aplicación de diagnóstico devolvió ausencia de dispositivo. La consulta real de macOS no encontró endpoints de audio asociados. No hay un HCD de la radio de esta unidad en el proyecto. No se ha modificado ningún mando.

## Uso inmediato

1. Abre `dist/SUF-0.5.0-alpha/SUF-Studio/SUF-Studio.app` en la copia del Mac. La firma es local ad hoc, sin notarización de Apple.
2. Pulsa **Simular sin mando**. En **Entradas**, selecciona **Simular prueba** y **Simular audio**. Cuatro informes de ejemplo y los canales de audio simulados permiten comprobar la interfaz. **Iniciar monitor** muestra la animación de entradas.
3. Para una prueba real, cierra Studio, conecta un solo mando por USB de datos en modo normal y abre **Diagnóstico USB**. Ve a **Entradas → Probar 8 s** y después a **Consultar audio**. [Guía del mando original](PUENTE_ES.md) · [Primera conexión](HARDWARE_VALIDATION_ES.md).

## Resultados de software

| Prueba | Resultado |
|---|---|
| Compilación y enlace | Seis imágenes ARM. Dos ubicaciones de ejecución para cada variante, predeterminada, de integración y USB mínima. Se comprobó su distribución en memoria y la coincidencia entre cada BIN y su ELF |
| C y USB | 210 comprobaciones C, 60 combinaciones de descriptores y 256 identificadores de interfaz de audio. El análisis del informe 3 verifica posición y uso de los 15 botones y las tres teclas multimedia |
| Reloj y vibración | Modelos de registros para divisores, conflictos de reloj, fallo de PLL, carga PWM y parada por fallo o tras 50 ms sin actualización. El temporizador de protección depende de que SysTick siga funcionando |
| Audio | 17 pruebas de integración con periféricos simulados. Reloj objetivo de 12,288 MHz, secuenciación del WM8904, eDMA, revocación del micrófono y liberación de teclas. Pruebas UAC2 y DMA independientes |
| Bluetooth | Pruebas de transporte H4, créditos ACL, L2CAP, SDP/HID, BLE y reconexión. Enlace aparte con datos sintéticos de prueba, excluidos de la entrega |
| Ejecución | Escenarios A a J y 10 000 ciclos simulados, incluidos fallos aislados de audio y Bluetooth. Los estados de vibración de ambas conexiones son independientes |
| Python | 98 pruebas superadas. Un aviso de obsolescencia del cliente Starlette/httpx |
| Studio | Se verificó la app en WebKit, incluida la pulsación de los dos controles de prueba. Se verificaron los bloqueos del servicio en modo diagnóstico y la respuesta real del Mac sin mando |
| Puente | 10 pruebas incluidas en las 98 de Python. Conversión a eventos Linux, proceso de prueba compatible con la interfaz OJD y doble de la biblioteca de Windows. Sin controlador virtual real |
| Archivos | El manifiesto enumera seis BIN. Se comprueban hashes y se rechaza una versión que contradiga la cabecera. La prueba de higiene no encontró binarios ajenos en las fuentes |

[Informe ARM](releases/v0.5.0-alpha/ARM_LINKAGE.md) · [Manifiesto](releases/v0.5.0-alpha/manifest.json) · [Referencias y atribución](NOTICE.md). La existencia de una ruta en el ejecutable no demuestra que un periférico esté habilitado ni probado.

## Límites que impiden instalarlo

- **Placa y USB.** Faltan identificación y calibración del mando, arranque, medición de relojes y alimentación, enumeración y pruebas de botones con cada sistema. No se ha certificado el uso con iOS, Apple TV, Android, ordenadores o consolas.
- **Bluetooth.** Sin un HCD local de la revisión correcta, el firmware degrada el servicio de radio. Quedan la validación del generador de entropía, UART, emparejamiento y reconexión reales. No se ofrece LE Secure Connections.
- **Jack, micrófono y vibración.** Las salidas físicas de audio y motores se mantienen deshabilitadas. Faltan mediciones de señal y corriente, verificación de MCLK, rutas analógicas, latencia, continuidad DMA y correspondencia de las teclas con las resistencias del auricular. La consulta de canales no prueba reproducción ni captura. No hay audio por Bluetooth.
- **Wi-Fi.** El puente consume eventos locales de otro receptor. Faltan una sesión real y soporte de red nativo en el firmware.
- **Persistencia y recuperación.** Faltan controladores de memoria de la placa y un mapa de sectores verificado. La persistencia de ajustes y vínculos está simulada. No se ha verificado un respaldo físico, recuperación o restauración. El flasheador real sigue bloqueado. No probar RAM, XIP ni desbloqueos.

## Repetir las comprobaciones

En el repositorio Git del Mac con el entorno de herramientas instalado, antes de cambiar el código del firmware.

```sh
export PATH="$PWD/tools/.venv/bin:/opt/homebrew/bin:$PATH"
make -C firmware -j6 verify-layout host-test
make -C firmware audit-test
python -m pytest -q tests/tools tests/integration
python tools/diagnostics/arm_linkage_audit.py --check
python tools/firmware-builder/hygiene_check.py
python -m tools.flasher.cli verify-manifest releases/v0.5.0-alpha/manifest.json
(cd releases/v0.5.0-alpha && shasum -a 256 -c SHA256SUMS.txt)
```

Para regenerar las imágenes en un checkout Git se usa `python tools/firmware-builder/package_release.py`. El comando reconstruye la carpeta de la versión. Los binarios se mantienen fuera del historial Git. El paquete local de análisis incluye las seis imágenes verificadas en releases/v0.5.0-alpha.

Para construir la aplicación hacen falta macOS Apple Silicon, las herramientas de compilación de Apple, Python 3.13 y las dependencias de tools/requirements-audit.txt y tools/suf-studio/requirements-package.txt. Ejecuta `python tools/suf-studio/build_macos.py NUEVA_CARPETA` en una sesión gráfica. Su prueba automática abre WebKit sin mostrar la ventana y comprueba la telemetría de simulación.
