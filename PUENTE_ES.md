# Usar el mando original sin cambiar su firmware

Empieza con un cable USB de datos en modo normal. Si el juego ya recibe las pulsaciones, déjalo así. El puente es una opción experimental para juegos que necesiten un mando virtual. Puede aparecer una segunda entrada si el juego reconoce también el mando físico.

## Comprobar la entrada

En el Mac, abre SUF Studio y elige **Diagnóstico USB → Entradas → Probar 8 s**. Mueve los dos sticks, los gatillos y la cruceta, y pulsa los botones. Los valores corresponden al recorrido observado durante la prueba. No son una calibración. En **Consultar audio** verás los canales anunciados por macOS con nombre Stadia o SUF. Si falta un dato se muestra un guion. El nombre no acredita que el dispositivo sea el mando. Repite con y sin los auriculares. El programa no reproduce sonido ni solicita acceso al micrófono.

Cierra Studio antes de abrir el puente. La CLI requiere Python 3.11 o posterior con hidapi para USB. En el repositorio del Mac puedes usar el entorno ya preparado.

```sh
cd /Users/alberto/Documents/AI-Projects/Stadia-controller
tools/.venv/bin/python tools/wifi-companion/pad_bridge.py
tools/.venv/bin/python tools/wifi-companion/pad_bridge.py --source usb
```

La primera orden de Python procesa cuatro muestras de ejemplo. La segunda cuenta informes reales durante ocho segundos. Ninguna crea un mando virtual. Si aparece `absent`, comprueba el cable y cierra otros programas que usen el mando. Se exige un único gamepad USB 18D1:9400 con uso HID 1/5 y transporte USB declarado. `multiple` indica más de una ruta candidata. El lector no abre interfaces de arranque.

## Adaptadores opcionales

Los siguientes comandos parten de la raíz del proyecto con Python y las dependencias disponibles. Son alternativas para cada sistema. No instalan software ni conceden permisos. No se han probado contra controladores virtuales reales.

| Sistema | Requisito previo | Comando |
|---|---|---|
| macOS | OpenJoystickDriver instalado y autorizado, con la interfaz de órdenes virtual feed. Studio no lo incluye. No estaba disponible en el Mac al verificar esta versión | `tools/.venv/bin/python tools/wifi-companion/pad_bridge.py --source usb --output ojd` |
| Linux | Permiso de usuario sobre /dev/uinput y sobre el mando USB | `python3 tools/wifi-companion/pad_bridge.py --source usb --output uinput` |
| Windows | vgamepad y un entorno ViGEmBus ya operativo | `python tools/wifi-companion/pad_bridge.py --source usb --output vigem` |

Para salir pulsa Ctrl+C. El programa intenta soltar los botones y cerrar el dispositivo. Si pasan 1000 ms sin informes válidos, vuelve a posición neutra para evitar pulsaciones retenidas. Un mando que solo envíe cambios puede perder una pulsación larga. No envía vibración ni audio al dispositivo físico. Assistant y Captura no tienen asignación XInput. Los gatillos se toman de su valor analógico.

## Entrada local de Stadiacast

Con un receptor independiente ya configurado se puede sustituir `--source usb` por `--source cast` y pasarle eventos JSONL por la entrada estándar. Se admite un solo identificador por sesión y eventos completos de tipo gamepad o rpc_input. La entrada no abre puertos, no empareja dispositivos, no gestiona credenciales y no transporta audio. Prueba local sin red ni mando virtual.

```sh
printf '%s\n' '{"event":"input","type":"rpc_input","buttons":4096}' '{"event":"input","type":"rpc_input","buttons":0}' | tools/.venv/bin/python tools/wifi-companion/pad_bridge.py --source cast
```

El resultado esperado son dos eventos y `virtual_pad=false`. Los módulos de terceros y sus condiciones figuran en [NOTICE.md](NOTICE.md).
