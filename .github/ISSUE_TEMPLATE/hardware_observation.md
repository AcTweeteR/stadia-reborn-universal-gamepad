---
name: Hardware & OS Observation / Observación de Hardware y Compatibilidad
about: Share read-only USB diagnostic or virtual gamepad bridge results / Comparte resultados de diagnóstico USB o puente virtual
title: "[Hardware/OS] "
labels: hardware-observation
---

## 🇬🇧 Host System / 🇪🇸 Equipo y Sistema Operativo
- **Operating System / Sistema Operativo:** (e.g. macOS Apple Silicon, Linux kernel 6.x, Windows 11)
- **Tool Tested / Herramienta probada:** (`SUF Studio` 8s USB Diagnostics / `pad_bridge.py --source usb` / `OpenJoystickDriver` / `uinput` / `ViGEm`)
- **Controller Revision Prefix (first 4 digits ONLY) / Prefijo de revisión (solo 4 primeros dígitos):** (e.g. `9901********` — **do not** share the full serial number / **no** publiques el número de serie completo)

## Observed Results / Resultados observados
- [ ] USB enumeration (`18D1:9400`) detected cleanly / Enumeración USB detectada correctamente
- [ ] All buttons respond in the 8s test / Todos los botones responden en la prueba de 8 s
- [ ] Full range on sticks (`LX`, `LY`, `RX`, `RY`) & triggers (`L2`, `R2`) / Recorrido completo de sticks y gatillos
- [ ] USB Audio endpoints detected (with / without TRRS headset) / Endpoints de audio USB detectados
- [ ] Virtual gamepad bridge working (`ojd` / `uinput` / `vigem`, if tested) / Puente virtual operativo (si se probó)

## Additional Notes / Notas adicionales
Describe any helpful observations (resting axis behavior, USB cables/hubs, games or streaming clients tested). / Describe cualquier detalle útil (ejes en reposo, cables/hubs USB, juegos o clientes probados).

> **Important / Importante:** Do not attach flash memory dumps, proprietary `.bin`/`.hcd` files, or audio recordings. / No adjuntes volcados de memoria flash, archivos `.bin`/`.hcd` propietarios ni grabaciones de audio.
