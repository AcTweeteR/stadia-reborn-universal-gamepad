# Primera conexión · solo observación

Usa el MacBook Pro M1 Pro, el mando original y un cable USB de datos directo. Cierra otros configuradores. No pulses combinaciones de arranque. Abre Terminal y ejecuta primero sin el mando.

```sh
cd /Users/alberto/Documents/AI-Projects/Stadia-controller
tools/.venv/bin/python -m tools.diagnostics.campaign
```

Conecta el mando en modo normal y repite la segunda línea. Cada ejecución guarda una instantánea JSON privada en backups/inventory. El código 1 indica ausencia de interfaces candidatas y el 2 un error de inventario. Compara los dos archivos. Una interfaz adicional permite investigar la unidad. Varias interfaces pueden pertenecer a un solo dispositivo. Un VID/PID por sí solo no confirma la revisión.

En la aplicación 0.5.0-alpha selecciona **Diagnóstico USB**. Abre **Entradas → Probar 8 s** y pulsa los botones. Elige **Consultar audio** con y sin los auriculares. La [guía de lectura](PUENTE_ES.md) explica los resultados. El puerto se asigna automáticamente y la ventana controla el servicio. Si prefieres usar la versión de Terminal, sigue los pasos siguientes.

```sh
tools/.venv/bin/python tools/suf-studio/app.py
```

Comprueba que veas la indicación de diagnóstico real. Si no se abre el navegador, visita http://127.0.0.1:8765. Anota en privado el producto, revisión visible en etiqueta, versión cuando se pueda leer y batería indicada. Si no aparece, prueba otro cable y puerto. Si se muestra un cargador, hay varias unidades, un valor desconocido o datos contradictorios, detente. Cierra con Ctrl+C.

Con el firmware original, abre el panel de mandos del sistema o un juego conocido. Registra cada botón, recorrido de ambos gatillos y ejes en reposo y extremos. Anota por separado vibración, auriculares, captura de voz solo con permiso, desconexión y reconexión. No guardes voz ni identificadores en informes compartidos. Repite con iPhone, Apple TV 4K, Lenovo Tab M11 y Raspberry Pi solo cuando el modo original lo permita.

**Detente antes de realizar el respaldo por software o cargar imágenes.** Esta entrega no tiene una ruta de instalación ni de restauración verificada. Conserva el mando en su estado original. El plan de las etapas restantes está en HARDWARE_VALIDATION_PLAN.md.
