# Reutilización en 0.2.0-alpha

GitHub devolvió main en 94a19710032d820ab80d636a974c0f32e98e25d9 de gomezluisj/stadia-controller-re, la misma revisión de audit1. Se usa con su licencia MIT. Los cambios integrados son el reensamblado RX de ACL y la conversión de amplitudes HD a ERM. El código mantiene la atribución. No se incluye HCD. TinyUSB sigue integrado. Las capturas del upstream siguen correspondiendo a su programa RAM y su placa.

| Referencia | Clasificación | Resultado |
|---|---|---|
| stadia-controller-re main.c y bt_hid.h | PARTIAL_SOURCE_AUDIT, ADAPTED | Comparados arranque RAM, UART, ACL, SDP, formateo HID, batería, LEDs y mandos. Se adaptan rutinas de ámbito limitado. El arranque, CDC y el bucle de demostración tienen otro contrato |
| TinyUSB | REUSED | Proveedor existente, construcción ARM y 60 combinaciones de descriptores |
| NXP MCUXpresso | PARTIAL_SOURCE_AUDIT | Cotejo de cabecera y registros, sin nuevo código de proveedor |
| StadiaCast | DOCUMENTATION_ONLY | El receptor local está documentado upstream para ota.282115, junto con sus dependencias y límites de confianza |
| StadiaRemote y stadiacast-esp32 | DOCUMENTATION_ONLY | Descripciones de Gotham, audio Opus y receptores. Sin prueba de interoperabilidad local |
| Lodolala/Stadia-Xbox-Firmware | REJECTED_WITH_REASON para copiar | Licencia reutilizable sin confirmar |
| Driver Linux de vibración | PARTIAL_SOURCE_AUDIT | Contrato del informe 5. Código GPL sin incorporar |
| Inventario anterior | PARTIAL_SOURCE_AUDIT / DOCUMENTATION_ONLY / METADATA_ONLY / UNAVAILABLE | Conserva 47 revisiones fijadas, 17 referencias sin resolver y un repositorio sin rama predeterminada. Queda abierta la inspección de fuentes, ramas y licencias fila por fila |

El firmware SUF independiente da control sobre los perfiles y el software. Personalizar firmware OEM conservaría más capacidades si existiera un procedimiento autorizado y reproducible para la misma revisión. El enfoque OEM más aplicación tiene menor coste para diagnóstico y posible uso por Wi-Fi, sujeto a la confianza del receptor. Un receptor externo solo aporta valor cuando resuelve el protocolo y el transporte del host. KetsuMonda, TommyLiu06, Lodolala, kleinerluki, rinkehorb y StadiaToolBox siguen como referencias históricas en UPSTREAM_COMPARISON.md sin atribuirles integración.

[Fuente MIT fijada](https://github.com/gomezluisj/stadia-controller-re/tree/94a19710032d820ab80d636a974c0f32e98e25d9) · [StadiaCast](https://github.com/jkfran/stadiacast)

La consulta no devolvió forks ni PR abiertos para el upstream principal. Para las pilas de host, GitHub informó actividad de BTstack el 18, NimBLE el 17 y Zephyr el 19 de diciembre de 2026. NimBLE y Zephyr informan Apache-2.0. BTstack requiere revisar sus términos propios, que GitHub no clasifica. No se midió la memoria de una compilación completa de esas pilas.

## Referencias adicionales localizadas

La consulta recuperó 16 HEAD de las referencias que faltaban. El inventario conjunto tiene 63 revisiones exactas, un repositorio sin rama predeterminada y una referencia para la que no hay revisión verificada. Las siguientes filas son METADATA_ONLY. La columna de licencia refleja el clasificador de GitHub, sin auditoría legal del contenido.

| Proyecto | Commit de HEAD | Licencia declarada | Última actividad indicada |
|---|---|---|---|
| Espeer5/Esp32StadiaCon | `5e17c773f0cd7694d5c0f3ae9aeba407c180bbc4` | Sin clasificar | 2024-05-31T22:19:22Z |
| SerjTargarien/stadiacast-esp32-decky | `9cfd2c0957c3d3bda2644bbc06c72cabc53a638e` | NOASSERTION | 2026-12-05T20:48:44Z |
| StadiaMemories/firmware | `c86e2a397a747ce51c0988cd967142e5324ef0f9` | Sin clasificar | 2023-04-05T02:39:35Z |
| Zacolgame/stadia-pico-wifi-dongle | `a8c7f12ed241285ae9f5fa432101d32053689f50` | MIT | 2026-11-09T14:59:52Z |
| cappsyco/stadia-controller-reconnect | `89daa9dc51b103d7c78a71f90000118f52c81c6d` | MIT | 2026-12-15T19:18:30Z |
| danzig666/stadia-controller-guide | `cfd99a831f427571f71a3c4f11c5fdd8c6ebabd3` | Sin clasificar | 2026-12-18T16:21:48Z |
| dinoyoshi/stadiacast-dongle | `a1f0fad29c5c1ebfece1da5ec38491ace7e929bb` | MIT | 2026-11-18T17:27:12Z |
| linlinvae/pico2w-receiver | `0bb503b876eb454c29751aabb2ad5e9d1d161169` | Apache-2.0 | 2026-12-16T13:49:01Z |
| merlinschumacher/Stadia-Controller-Bluetooth-Firmware-Bin | `4b6185ebaa3024f5602d0ffad51f1a642fd2c4ca` | Sin clasificar | 2023-01-17T21:27:04Z |
| mroberts19vibe/stadia-BT-windows | `14877f9d5d02494ae19bc914cf383cce35b44fe5` | NOASSERTION | 2026-08-24T21:52:23Z |
| nileshchakraborty/stadia-bluetooth-vibration | `b69981c366887b9d0b3c91ec124f72621480f77f` | Sin clasificar | 2026-09-21T08:07:52Z |
| r3pwn/stadia-controller-flasher | `aaadf7735c89e2af389fff16fb9ab723af94f04d` | Sin clasificar | 2026-12-01T03:22:17Z |
| ricky8k/Stadia-Controller-Firmware | `1d21f37da3660296ca51800557bacb75273d7760` | Sin clasificar | 2023-01-18T13:01:09Z |
| tentacle-pro/stadia_wave | `90fe8f6b7b3adbc6817fc523c731b84293433001` | NOASSERTION | 2026-12-14T07:34:10Z |
| vlT-vl/stadia-unlock | `8e5c14305e6c434c192251fca4df1765b7b667c2` | NOASSERTION | 2026-10-20T08:16:04Z |
| vouiren/StadiaFW | `45ab8f6f818e0b3c41f57a0e2f015802cbe3275b` | Sin clasificar | 2025-01-07T05:49:46Z |
