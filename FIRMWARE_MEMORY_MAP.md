# Memoria y arranque experimental

**PASS_AUTOMATED** para la estructura interna de los dos binarios. **BLOCKED_HARDWARE** para el arranque. Ninguna imagen está autorizada para instalación. La tabla IVT es propia de una carga directa con entrada Thumb, sin Boot Data, DCD ni CSF. El puntero Boot Data nulo impide inferir longitud y destino desde esa estructura. XIP supone que un cargador anterior configuró FlexSPI y reconoce este formato de Slot A. Falta demostrar el contrato de entrada, la aceptación del bloque BuildInfo, la revisión de placa, el mapa NOR y la política del cargador. No contiene FCB ni sustituye una imagen completa de fábrica.

| Región | RAM | XIP |
|---|---|---|
| Base de carga | 0x20000000 | 0x60040000 |
| IVT de 32 bytes | 0x20000400 | 0x60040000 |
| BuildInfo experimental | Ausente | 0x60040400 |
| VTOR de 174 entradas | 0x20000000 | 0x60040800 |
| .data | En DTCM | LMA en Slot A, VMA 0x20000000 |
| .bss | DTCM a cero | DTCM a cero |
| Reserva de pila descendente | 0x2001C000 a 0x20020000 exclusivo | Igual |
| DMA NOLOAD | OCRAM desde 0x20200000, límite exclusivo 0x20220000 | Igual |

El enlace limita Slot A a 0x60800000 exclusivo y DTCM a 128 KiB. No hay heap ni región asignada para ajustes. La reserva de 16 KiB evita solapamiento estático, sin medir el pico real de pila. Separamos RX y RW en ELF, sin protección MPU propia. Se requiere entrada privilegiada en modo hilo con DTCM accesible, ejecutable en la variante RAM, bancos FlexRAM válidos, caché coherente y watchdog compatible. Se deshabilitan interrupciones externas heredadas y SysTick antes de activar la tabla nueva. La entrada carga MSP antes del primer prólogo C. OCRAM se limpia explícitamente y se alinea a 2048 bytes. Quedan por validar la política de caché heredada, las transferencias DMA y los relojes efectivos. SysTick aún supone 528 MHz.

## Evidencia reproducible

Ejecutar `make -C firmware verify-layout` con GNU Arm Embedded y Python 3. En dos directorios BUILD limpios con GCC 16.2.0 se obtuvieron BIN idénticos por variante. Para auditar cada ELF usar `arm-none-eabi-readelf -l`, `arm-none-eabi-objdump -d`, `arm-none-eabi-nm` y el mapa .elf.map. La comprobación compara los vectores, la IVT, MSP, límites y longitud con símbolos de enlace. No autentica el código. Los tamaños finales dependen del conjunto de fuentes compilado.

## Contraste técnico

[SDK de NXP para RT1061](https://github.com/nxp-mcuxpresso/mcux-sdk/tree/main/devices/MIMXRT1061). SHA-256 de las cabeceras consultadas

- MIMXRT1061.h `c992e979c109d9924fb586ffd4eb849f6fb3295265a3fce4d21bba84faf038e4`
- drivers/fsl_clock.h `f017f0b95b4a0796a2cb27130bbe7e444da002beb25070afd4ada3b8d6e6fdce`
- drivers/fsl_iomuxc.h `f5407a4cb8f44ce1cdd313f4be9ea0e3c68a2967fbd379a7675e4b9ae857ccd8`

ADC1 HS/R0/CFG/GC pasan a +20/+24/+44/+48 hex y CCGR1 CG8. Se descarta la primera conversión tras cambiar canal. Un error de calibración o lectura lleva los ejes a reposo. Se corrigieron los desplazamientos de SAI1 y PWM4. Se deshabilitó la salida de motores que anulaba las entradas de fallo. PLL USB1 usa POWER en bit 12 y BYPASS en 16. Un timeout impide arrancar USB. I2C espera STOP y comprueba errores. El código de [stadia-ram-hello](https://github.com/gomezluisj/stadia-controller-re/tree/main/firmware/stadia-ram-hello) coincide en los 17 GPIO, alimentación Hall GPIO2_10 activa baja y canales LX/LY/RX/RY/L2/R2 11/12/9/10/13/8. Falta confirmar sobre cada revisión. STOP automático y salto directo a la tabla ROM quedan fuera del flujo activo hasta verificar reanudación y API.

La espera de periféricos de 0.2.0-alpha sondea COUNTFLAG y tiene límite. Descarta el primer intervalo parcial y devuelve error si el temporizador se detiene. SysTick conserva la frecuencia nominal, pendiente de verificar sobre placa.
