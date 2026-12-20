# Guía de Contribución (`CONTRIBUTING.md`)

¡Gracias por tu interés en contribuir a **Stadia Universal Firmware (SUF)**! Cualquier persona que tenga un Google Stadia Controller o quiera aportar mejoras de firmware, herramientas multiplataforma, protocolos, pruebas o documentación es muy bienvenida.

---

## 1. Formas de Contribuir

### A. Sin modificar el firmware de tu mando (riesgo cero)
1. **Pruebas de diagnóstico USB de solo lectura:** conecta tu mando Stadia original (`18D1:9400`) por cable USB de datos, ejecuta `SUF Studio` (`python tools/suf-studio/app.py`) o la campaña de observación ([HARDWARE_VALIDATION_ES.md](HARDWARE_VALIDATION_ES.md)) y verifica la detección de botones, recorrido de ejes/gatillos y enumeración de audio.
2. **Pruebas del puente de mando virtual (`pad_bridge.py`):** valida la integración con `OpenJoystickDriver` (macOS), `/dev/uinput` (Linux) o `ViGEmBus` / `vgamepad` (Windows) siguiendo [PUENTE_ES.md](PUENTE_ES.md).
3. **Interfaz y experiencia de usuario en `SUF Studio`:** mejoras de accesibilidad, diseño responsive, empaquetado nativo para Linux/Windows y documentación.

### B. Ingeniería embebida, protocolos y bring-up físico (`NXP i.MX RT1061`)
Consulta la lista priorizada de tareas abiertas en **[REMAINING_WORK.md](REMAINING_WORK.md)**:
- **`HW-BRINGUP` / `AUDIO-DMA` / `BT-TRNG`:** validación en banco físico de relojes, `LPI2C1`/`LPI2C2`, transferencias físicas `SAI1`/eDMA con `WM8904` y `TS3A227E`, y conexión del periférico `TRNG` del `MIMXRT1061` para entropía criptográfica BLE.
- **`NOR-PERSIST`:** backend físico `FlexSPI` sobre sectores libres verificados, manteniendo intactas las regiones protegidas (`FCB`, `Boot IVT`, `BEE Region 1` y `Factory KVS`).
- **`BT-LESC` y perfiles:** soporte LE Secure Connections (`ECDH P-256`) y pruebas de interoperabilidad con consolas, Smart TVs (Tizen/webOS), móviles y PC.

---

## 2. Reglas Legales y de Higiene (Obligatorias)

Para mantener el proyecto **100 % distribuible bajo licencia MIT**, toda contribución debe respetar estas reglas verificadas automáticamente en CI:

1. **Cero binarios o blobs propietarios:**
   - **Nunca** adjuntes en commits, Issues o Pull Requests imágenes de firmware de Google (`bruce_*.bin`, `ota.*.bin`), flashloaders firmados (`restricted_ivt_flashloader.bin`), patchrams Broadcom (`.hcd` / `bcm43458f_hcd.h`), claves (`identity.bin`) ni volcados de flash privados (`.dump`).
2. **Privacidad en reportes:**
   - Enmascara siempre los números de serie reales (conservando como máximo los 4 primeros dígitos de revisión, p. ej. `9901********`), direcciones MAC/BD_ADDR, Link Keys/LTKs y rutas privadas de tu equipo. No subas grabaciones de micrófono.
3. **Procedencia limpia de código:**
   - Todo código nuevo debe ser original bajo licencia **MIT** o proceder de proyectos con licencia permisiva compatible (`MIT` / `BSD` / `Apache-2.0`) debidamente atribuida en **[NOTICE.md](NOTICE.md)**.
   - **Prohibido** copiar o traducir código de repositorios sin archivo `LICENSE` (*All Rights Reserved*), con cláusulas no comerciales (`wxl0055 v2.3`) o copyleft (`GPL-2.0`, `GPL-3.0`, `LGPL-2.1`) dentro del árbol MIT.
4. **Cabecera SPDX:**
   - Incluye `// SPDX-License-Identifier: MIT` (en `.c`, `.h`, `.js`, `.swift`) o `# SPDX-License-Identifier: MIT` (en `.py`, `.sh`) al inicio de cualquier archivo nuevo.

---

## 3. Verificación Local Antes de Abrir un Pull Request

Ejecuta estos comandos desde la raíz del repositorio y asegúrate de que todos terminan sin errores ni advertencias:

```bash
# 1. Higiene de blobs propietarios
tools/.venv/bin/python tools/firmware-builder/hygiene_check.py

# 2. Compilación de las 6 variantes ARM + verificación de layout + tests C con ASan/UBSan
make -C firmware -j4 verify-layout host-test audit-test size

# 3. Auditoría estática de alcanzabilidad del grafo de llamadas ARM
tools/.venv/bin/python tools/diagnostics/arm_linkage_audit.py --check

# 4. Sintaxis JavaScript de SUF Studio
node --check tools/suf-studio/web/app.js
node --check tools/suf-studio/web/input-monitor.js

# 5. Suite completa de pruebas Python e integración
tools/.venv/bin/python -m pytest -q tests/tools tests/integration
```

---

## 4. Seguridad Física y Sinceridad de Estados

- No habilites `installation_allowed: true` ni declares `PASS_HARDWARE` sin adjuntar evidencia reproducible y verificable sobre hardware real conforme a [HARDWARE_SAFETY.md](HARDWARE_SAFETY.md) y [RECOVERY.md](RECOVERY.md).
- Mantén siempre diferenciados en código y documentación los estados `PASS_HARDWARE`, `PASS_AUTOMATED`, `UPSTREAM_VERIFIED` y `EXPERIMENTAL`.
