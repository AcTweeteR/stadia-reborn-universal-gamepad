# Validación de SUF Studio

El monitor de entradas consulta la API Gamepad cuando el usuario pulsa **Iniciar monitor** en la pestaña **Entradas**. Los botones, gatillos y ejes estándar se muestran numéricamente y sobre un esquema del mando. Si el navegador no ofrece un mapa estándar, el monitor presenta los índices. En caso de varios mandos se puede seleccionar el origen. Las muestras quedan en memoria en el navegador. El monitor no usa endpoints, mide latencia USB ni envía comandos de salida.

La sesión de simulación usa una señal sintética explícitamente etiquetada y prescinde del acceso a la API de mandos. El monitor se detiene al cambiar de pestaña dentro de Studio o al ocultar la página. El configurador conserva la máscara de inversión LX, LY, RX, RY y permite editarla mediante cuatro casillas en español e inglés. En modo físico siguen bloqueadas las operaciones que modifican el dispositivo.

| Prueba | Resultado |
|---|---|
| Separación de orígenes, selección, lecturas numéricas, desconexión, ocultación y acceso denegado | PASS_SIMULATED. Fixture independiente de la API Gamepad con Node.js |
| Navegación, renderizado, cambio ES/EN y parada al cambiar de pestaña | PASS_AUTOMATED en Chrome, Studio servido en macOS arm64, modo simulación |
| Entradas físicas del Stadia y mapeo de Assistant/Capture | BLOCKED_HARDWARE. Dependen también del SO y del navegador |
| Paquete macOS arm64 portátil | PASS_AUTOMATED. Arranque desde ZIP extraído con firma ad hoc, Python incluido y pruebas HTTP en simulación. No notarizado |
| Operaciones de hardware y asistente de instalación | PARTIAL. El monitor no cambia la disponibilidad del flasheador |

Para repetir, ejecuta \`tools/.venv/bin/python -m pytest -q tests/tools/test_studio_input_monitor.py\` con Node.js. Después, ejecuta \`tools/.venv/bin/python tools/suf-studio/app.py --mock\` y abre **Entradas**, **Iniciar monitor**. La captura de la ejecución en Chrome acompaña la entrega con el nombre \`SUF-Studio-monitor-simulacion.png\`.

La exposición inicial de mandos puede requerir que se pulse un botón con la página visible. El navegador decide el mapeo y el nombre de dispositivo. Referencias de [MDN](https://developer.mozilla.org/en-US/docs/Web/API/Gamepad_API/Using_the_Gamepad_API) y de la [especificación Gamepad](https://w3c.github.io/gamepad/).

Para reconstruir el ZIP, instala las dependencias de tools/requirements-audit.txt y tools/suf-studio/requirements-package.txt en un entorno CPython 3.13 arm64. Ejecuta su intérprete con tools/suf-studio/build_macos.py y una ruta de salida nueva. El paquete se comprobó tras extraerlo en otra ruta, usando el lanzador de simulación con --no-browser. Devolvió la página, el JavaScript del monitor y la configuración, y rechazó un origen cruzado con 403. El ZIP no incluye libusb.

Se reconstruyó el portable tras vincular la telemetría OEM a la serie. La comprobación de la entrega extraída verificó firma ad hoc, modo simulación, HTML, recurso del monitor, lectura de ajustes y rechazo de origen externo. La suma SHA-256 se entrega al lado del ZIP.
