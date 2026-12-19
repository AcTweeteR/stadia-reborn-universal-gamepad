# SUF Studio portátil para Apple Silicon

Extrae el ZIP entero y abre **Abrir SUF Studio.command**. Para ensayar sin mando, abre **Simulación SUF Studio.command**. El navegador se conecta a http://127.0.0.1:8765. Si la página no se abre, escribe esa dirección. Cierra la ventana de Terminal o pulsa Ctrl+C para apagar Studio.

El paquete incluye Python 3.13, los recursos de la interfaz y HIDAPI. La detección básica usa HIDAPI. Las consultas de firmware y batería OEM mediante PyUSB requieren un backend libusb disponible en el equipo. La aplicación es local y experimental. La instalación física de firmware está bloqueada. Los registros y respaldos de simulación se guardan en la carpeta SUF Studio de Application Support del usuario.

El binario tiene firma ad hoc para la compilación local y no está notarizado. macOS aplica sus controles normales de ejecución. Si bloquea una descarga, verifica el hash y utiliza una compilación local, o ejecuta Studio desde el código fuente con el entorno indicado en el repositorio.
