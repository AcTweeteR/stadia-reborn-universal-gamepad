---
name: Observación de Hardware / Compatibilidad
about: Comparte resultados de diagnóstico USB de solo lectura o pruebas del puente virtual con tu mando Stadia
title: "[Hardware/OS] "
labels: hardware-observation
---

## Equipo y Sistema Operativo
- **Sistema Operativo:** (p. ej. macOS Apple Silicon, Linux kernel 6.x, Windows 11)
- **Herramienta probada:** (`SUF Studio` Diagnóstico USB 8 s / `pad_bridge.py --source usb` / `OpenJoystickDriver` / `uinput` / `ViGEm`)
- **Prefijo de revisión del mando (solo los 4 primeros dígitos):** (p. ej. `9901********` — **no** publiques el número de serie completo)

## Resultados observados
- [ ] Enumeración USB (`18D1:9400`) detectada correctamente
- [ ] Todos los botones responden en la prueba de 8 s
- [ ] Recorrido completo de sticks (`LX`, `LY`, `RX`, `RY`) y gatillos (`L2`, `R2`)
- [ ] Detección de endpoints USB Audio (con / sin auriculares TRRS conectados)
- [ ] Funcionamiento del puente virtual (`ojd` / `uinput` / `vigem`, si se probó)

## Notas adicionales
Describe cualquier detalle útil (comportamiento de ejes en reposo, cables/hubs USB, juegos o clientes probados).

> **Importante:** No adjuntes volcados de memoria flash, archivos `.bin`/`.hcd` propietarios ni capturas de audio.
