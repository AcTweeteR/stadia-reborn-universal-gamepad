# Validación local posterior a v0.3.0-alpha

Base b4bc084. Código comprobado hasta daff5a7. Sin pruebas físicas. No instalar.
La carpeta releases permanece intacta. Las seis imágenes de desarrollo de firmware/build
son experimentales. El manifiesto de la versión anterior no les corresponde.

## Evidencia

- make -C firmware -B -j6 verify-layout host-test. Seis diseños ARM y 203 pruebas C.
- make -C firmware audit-test. 60 combinaciones USB, 15 pruebas de audio, escenarios A–J y 10 000 ciclos simulados.
- make -C firmware uac-test. La prueba fallaba en la base. La versión local de TinyUSB
  reconoce AC 2 y AS 3/4, rechaza los demás identificadores. Se probaron callbacks
  reales con colas USB, I2C y DMA simulados, silencio inicial, fallo de codec, fallo
  de rearme DMA, desconexión y SOF duplicado. Sin enumeración USB física.
- tools/.venv/bin/python -m pytest -q tests/tools tests/integration. 78 pruebas y un aviso de obsolescencia de Starlette/httpx.
- tools/.venv/bin/python tools/diagnostics/arm_linkage_audit.py --check. PASS.
- private-hcd-check. Enlace RAM temporal con muestra sintética, fuera del empaquetado.
  El hash solo compara bytes. No acredita origen, revisión de radio ni autorización.
  El objetivo normal conserva NO_HCD. No se usaron datos del mando.

## Límites

El código de lectura TRNG sigue el mapa MIMXRT1061 y la lectura adicional del SDK
MCUXpresso 8a289764d763ad06e0c3a05c885644ed98b970af. Solo se compiló el adaptador
condicional y se probaron estados simulados. Falta configurar y validar el generador.
El firmware normal conserva el bloqueo BLE por falta de entropía.
La salida SAI y la captura física siguen bloqueadas. No se ha configurado DMAMUX,
transferencias TCD, reloj, interrupciones ni enrutamiento analógico de la unidad.
El escenario D exige 135 bloques completos de captura y 137 envíos RX incluyendo
los dos iniciales. La simulación no acredita calidad acústica ni latencia real.
No se han modificado los permisos de instalación, el flasheador ni la placa.
