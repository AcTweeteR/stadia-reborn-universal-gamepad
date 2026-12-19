# Seguridad de SUF Studio y CLI

Base bb53ed9. Revisión defensiva del código y pruebas locales sin mando.

| Gravedad | Hallazgo | Control actual |
|---|---|---|
| P0 | El cliente HTTP podía seleccionar un script externo y una simulación podía ejecutar un proceso real | La API rechaza la ruta. El ejecutor predeterminado se eliminó. Las pruebas inyectan una función falsa |
| P0 | La petición elegía transporte, revisión y excepciones de regiones protegidas | Modo fijado al arrancar. Se bloquean mutaciones físicas en la API, CLI y clientes de arranque. La simulación rechaza la excepción de protección |
| P1 | Faltaba separar peticiones del navegador por origen | Host local, Origin coincidente cuando está presente, Fetch Metadata, cabecera propia en mutaciones, sin CORS y sin caché |
| P1 | Lectura de rutas arbitrarias y destino de copia elegido desde el navegador | Solo carga directa, máximo 24 MiB de petición y 16 MiB de imagen. Copias de simulación en subdirectorio propio |
| P1 | Configurador aceptaba audio activo | F4 exige micrófono silenciado al inicio y en ejecución, con audio USB desactivado |
| P2 | Un error del sistema de audio podía contarse como detección | Se elimina la detección por texto global. El sonido sin asociación inequívoca a la unidad queda sin verificar |

Ejecutar desde la raíz con `tools/.venv/bin/python -m pytest -q tests/tools`. Las pruebas HTTP usan TestClient. La cabecera propia evita peticiones simples de páginas externas. Un proceso local puede fabricarla. No hay autenticación entre usuarios del mismo host. Usar el lanzador en 127.0.0.1. Los registros y la enumeración pueden contener datos personales. No publicar volcados ni registros.

Pendientes de auditoría adicional quedan el inventario de vulnerabilidades de dependencias, el navegador real en cada plataforma, el empaquetado firmado y la validación del protocolo USB con dispositivos reales. La comprobación de política Wi-Fi es local. No prueba cifrado ni emparejamiento de una sesión.
