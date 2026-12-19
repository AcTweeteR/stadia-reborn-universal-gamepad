# SUF 0.4.0-alpha · Resultado del 19 de diciembre de 2026

**Apto para simulación y análisis. Instalación bloqueada.** No se ha conectado un mando para esta revisión. Se han probado procesos de software y archivos ARM en un Mac con Apple Silicon. No se ha escrito en la memoria del mando ni cambiado su estado de bloqueo.

## Probar la aplicación

1. Abre `dist/SUF-0.4.0-alpha/SUF-Studio/SUF-Studio.app` en la copia de trabajo del Mac. El ZIP y el DMG de esa carpeta contienen la misma versión. La app tiene firma local ad hoc y carece de notarización de Apple.
2. Elige **Simular sin mando**. En **Entradas**, pulsa **Iniciar monitor** para ver la secuencia sintética de botones y ejes. Los cambios del configurador afectan al dispositivo virtual.
3. Cierra la ventana para apagar el servicio local. Cuando tengas el mando, sigue [primera conexión](HARDWARE_VALIDATION_ES.md). Abre **Diagnóstico USB** únicamente para observación. No pruebes imágenes RAM ni XIP.

La app usa Swift y WebKit. El motor local de Python escucha en 127.0.0.1 en un puerto libre. La versión CLI conserva el puerto 8765. No se ha certificado la enumeración HIDAPI, PyUSB, Gamepad API ni la interoperabilidad de los perfiles con un dispositivo físico. El diagnóstico OEM por PyUSB necesita libusb disponible en el Mac.

## Evidencia

| Prueba | Resultado |
|---|---|
| Compilación con arm-none-eabi-gcc 16.2.0 | Seis imágenes RAM/XIP en dos copias de trabajo. Los seis pares son idénticos byte a byte |
| Manifiesto y enlace | Seis archivos válidos. Cada BIN coincide con la extracción de su ELF. La prueba negativa rechaza un byte alterado y variantes ausentes |
| Pruebas C y USB | 203 comprobaciones C, 60 combinaciones de descriptores USB y 256 identificadores de interfaz UAC2 |
| Audio | 15 pruebas de integración. Modelo de registros eDMA, aislamiento de errores y revocación del permiso de micrófono ante fallo |
| Bluetooth | Servicios Classic SDP/HID, HCI y ACL, sesiones BLE simuladas y enlace temporal con HCD sintético. Se conserva NO_HCD sin un proveedor local |
| Ejecución integrada | Escenarios A a J y 10 000 ciclos simulados. Escenario D con 135 bloques de entrada, 137 envíos RX y continuidad USB al fallar el audio |
| Python | 82 pruebas superadas. Un aviso de obsolescencia de Starlette sobre httpx en el cliente de pruebas |
| Aplicación | Firma local y ventana real de WebKit verificadas en la compilación y tras extraer el ZIP. Las pruebas del motor comprueban simulación, telemetría y rechazo de escritura. DMG verificado con hdiutil |
| Código externo | Comparación byte a byte de los dos módulos MIT de Stadiacast y su licencia. Sin datos del mando en el paquete |

El [informe ARM](releases/v0.4.0-alpha/ARM_LINKAGE.md) estima rutas estáticas desde las entradas del programa. Sigue tablas de punteros anidadas según su tamaño ELF. Una ruta enlazada puede tener sus periféricos desactivados. La coincidencia entre compilaciones se comprobó en el mismo Mac con el mismo compilador.

## Qué queda pendiente

| Área | Estado y requisito para continuar |
|---|---|
| Placa y USB | Faltan reloj de placa, identificación física, calibración, alimentación, enumeración y prueba de entradas reales con cada host. Solo se ha generado el paquete nativo de macOS arm64 |
| Bluetooth | Falta una copia local autorizada del HCD de la revisión correcta y verificar UART, reloj, emparejamiento y reconexión en el mando. El TRNG se configuró en un modelo de registros contrastado con MCUXpresso 8a289764, con prueba de compilación independiente. El permiso de entropía sigue desactivado. No se ofrece LE Secure Connections |
| Audio | El controlador de integración usa dos bloques y consulta de finalización. Requiere validar MCLK1 de 12,288 MHz, enrutamiento, reloj, códec, coherencia de caché y margen entre bloques. No se garantiza continuidad en tiempo real. Siguen desactivados audio físico y captura. No hay transmisión de audio Bluetooth |
| Wi-Fi | Se validan cabeceras WireHeader2 y se convierten eventos locales de Stadiacast en valores XInput. Faltan una sesión real, conexión de red nativa y un controlador virtual del sistema. El lector por sí solo no hace que un juego detecte un mando |
| Vibración y ajustes | Faltan PWM físico y acceso NOR de placa con un mapa de sectores verificado. El adaptador simulado revalida el chip antes de cada página. No hay persistencia física de ajustes ni de vínculos |
| Recuperación | No se han probado copias reales, restauración, arranque ni recuperación. El instalador conserva los bloqueos. El comando compare-backups solo compara archivos. Una serie enmascarada y dos hashes iguales no demuestran origen, independencia de lectura ni recuperabilidad |

## Repetir las comprobaciones

En el repositorio Git del Mac con el entorno de herramientas instalado, antes de cambiar el código del firmware.

```sh
export PATH="$PWD/tools/.venv/bin:/opt/homebrew/bin:$PATH"
make -C firmware -j6 verify-layout host-test
make -C firmware audit-test
python -m pytest -q tests/tools tests/integration
python tools/diagnostics/arm_linkage_audit.py --check
python tools/firmware-builder/hygiene_check.py
python -m tools.flasher.cli verify-manifest releases/v0.4.0-alpha/manifest.json
(cd releases/v0.4.0-alpha && shasum -a 256 -c SHA256SUMS.txt)
```

Para regenerar las imágenes en un checkout Git se usa `python tools/firmware-builder/package_release.py`. El comando reconstruye la carpeta de la versión. Los binarios se mantienen fuera del historial Git. El paquete local de análisis incluye las seis imágenes verificadas en releases/v0.4.0-alpha.

Para construir la aplicación hacen falta macOS Apple Silicon, las herramientas de compilación de Apple, Python 3.13 y las dependencias de tools/requirements-audit.txt y tools/suf-studio/requirements-package.txt. Ejecuta `python tools/suf-studio/build_macos.py NUEVA_CARPETA` en una sesión gráfica. Su prueba automática abre WebKit sin mostrar la ventana y comprueba la telemetría de simulación.
