# Flasheador y recuperación

El inspector offline de imágenes de SUF verifica la consistencia de dirección de carga, MSP, Thumb, la entrada de IVT, su puntero propio y el rango del Reset Handler en el vector. Las pruebas alteran ambos BIN y esperan un error. Se mantiene la inspección de metadatos de imágenes anteriores para diagnóstico. La presencia de un puntero CSF en los metadatos no valida una firma.

El manifiesto de 0.2.0-alpha mantiene installation_allowed=false. El diagnóstico HID es el único flujo físico previsto. Las pruebas de comparación de lectura, desconexión, verificación de respaldo y escritura son simuladas. El flasheador conservó los bloqueos en CLI y Studio. Falta validar revisión, contrato del cargador, respaldo, retorno y operaciones autorizadas sobre una unidad.

La opción inspect --manifest vincula nombre, tamaño, SHA-256 y destino a un único registro. Devuelve error ante duplicados o destinos incompatibles y comunica installation_allowed=false.

La lectura de firmware y batería OEM vincula las vistas HID y PyUSB por serie. Una serie ausente o duplicada deja los campos desconocidos. La prueba simula dos mandos iguales con distinto firmware y un tercero con serie duplicada.
