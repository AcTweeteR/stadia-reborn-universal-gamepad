# SUF Studio para Mac con Apple Silicon

Extrae el ZIP entero y abre **SUF Studio.app**. Elige **Simular sin mando** para ensayar el configurador. Los datos del mando, la batería, los perfiles y el audio son simulados. **Diagnóstico USB** solo permite consultas y análisis. El cierre de la ventana detiene el servicio local. Para cambiar de modo, vuelve a abrir la app.

La ventana nativa usa WebKit del sistema. El paquete incluye el motor Python 3.13 y HIDAPI. El motor escucha en una dirección de bucle local con un puerto asignado por macOS. El diagnóstico OEM por PyUSB requiere un backend libusb local. Los registros y simulaciones están en Library/Application Support/SUF Studio en tu carpeta de usuario. La instalación física está desactivada.

La firma es ad hoc para uso local. La app carece de notarización de Apple. Si macOS bloquea una descarga, verifica el hash y usa la compilación local o el código fuente del repositorio. Mantén activas las protecciones del sistema.
