Los resultados de 0.2.0-alpha están en [informe de software](SOFTWARE_COMPLETION_REPORT.md).

# Informe de audit1

En el Mac local se obtuvieron 196 comprobaciones C sin fallos, 60 combinaciones USB y 63 pruebas Python. Un aviso de obsolescencia de Starlette TestClient. No se suman estas cifras como pruebas independientes equivalentes. Las comprobaciones C incluyen aserciones dentro de bucles. La entrega original declaraba 179 y 40 y se modificaron los vectores que legitimaban resultados incorrectos.

```sh
make -B -C firmware verify-layout
make -C firmware host-test audit-test HOST_CC="clang -Werror -fsanitize=address,undefined -fno-sanitize-recover=all"
tools/.venv/bin/python -m pytest -q tests
tools/.venv/bin/python -m pip check
python3 tools/firmware-builder/hygiene_check.py
python3 tools/firmware-builder/package_release.py
```

PASS_AUTOMATED para la estructura tras dos builds separados con GCC ARM 16.2.0 y hashes iguales. RAM 23108 bytes y XIP 24764 bytes. Consultar releases/v0.1.0-alpha.audit1/SHA256SUMS.txt. El compilador trata los avisos propios como errores. Clang --analyze sobre settings, input, profiles, power, bluetooth, haptics, wifi, audio y recovery quedó sin diagnósticos tras eliminar una asignación muerta. pip check sin conflictos. El filtro de higiene excluye builds y releases, no prueba licencias.

PASS_SIMULATED para I2C, HID de herramientas, CLI y diario. El test de diario recorre 0–416 bytes de presupuesto, altera un bit por byte y ejercita 50000 entradas deterministas de HCD y vendor. No cubre brownout real, borrado parcial de páginas, coherencia DMA, ISR concurrentes ni latencia. No se ejecutó una imagen en QEMU o Renode. Sus catálogos no proporcionaron evidencia suficiente de una placa con los periféricos y radio de este mando. Se usaron pruebas nativas e inyección de fallos.

Catálogos consultados de [QEMU](https://www.qemu.org/docs/master/system/target-arm.html) y [Renode](https://renode.readthedocs.io/en/latest/introduction/supported-boards.html). Sin coincidencia literal para RT1061.
