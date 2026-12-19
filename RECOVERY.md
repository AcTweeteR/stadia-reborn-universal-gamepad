# RECOVERY — Procedimientos de Respaldo y Recuperación (H2B / RT1061)

Guía técnica verificada para respaldar memoria Flash NOR de forma segura y recuperar unidades tras flasheos interrumpidos o arranque fallido.

---

## 1. Respaldo Seguro y Límites Reales de Velocidad

### 1.1 Limitación del Flashloader Oficial (`restricted_ivt_flashloader.bin`)
- El flashloader firmado de Google (`15A2:0073`, `restricted_ivt_flashloader.bin`) **rechaza** lecturas por lotes del FIFO FlexSPI `RFDR` (8, 16 o 128 bytes) devolviendo **`status 0x27d8`**.
- Para leer Flash a través de `restricted_ivt_flashloader.bin` es necesario usar comandos de registro IP de FlexSPI (`FLSH 0x402A8000`, `RFDR 0x402A8100`) leyendo **4 bytes por transacción** (`~5 ms/word`):
  - **`flashRead32()` (stock `stadiatool`)**: ~16 transacciones USB por palabra de 4 B → **~20 minutos por cada 1 MiB**. Volcar un slot completo de `7,75 MiB` (`0x7C0000`) tarda **~2,5 horas**.
  - **`flashReadFast32()` (optimizado en `Stadia-CFW-Studio`)**: reduce a **8 transacciones USB por palabra de 4 B** (aprox. el doble de rápido, ~10 min/MiB).
- **Alternativa rápida para volcado completo de 16 MiB (`0x60000000`–`0x61000000`):**
  1. Entrar en SDP (`1FC9:0135`).
  2. Ejecutar desbloqueo temporal **`ROMC`** (`nxp-sdp-overrun` *sin* `--permanent`) o usar unidad ya `FR Blank`.
  3. Cargar **`MIMXRT1062` `ivt_flashloader.bin` estándar** (sin restricciones `0x27d8`), que sí habilita lectura rápida de memoria Flash/OCOTP completa.

### 1.2 Reglas de Higiene en Copias de Seguridad
1. Guardar todos los backups fuera del repositorio (o bajo `backups/`, excluido en `.gitignore`) con marca temporal y SHA-256.
2. Si un respaldo se cancela o sufre error USB, el tool **debe eliminar automáticamente el archivo `.bin` parcial** para no confundir nunca un volcado truncado con una copia válida.
3. Antes de quemar `FIELD_RETURN` o tocar bootloaders, obtener **un volcado íntegro de 16 MiB** (incluyendo `FCB`, `Boot IVT`, `0x006000–0x03FFFF` BEE KVS y Slots A/B). Para actualizaciones rutinarias de Slot A/B sin cambiar bootloaders, es aceptable respaldar al menos la longitud real ocupada del slot (`~1,05–4,16 MiB`).

---

## 2. Qué se Puede Restaurar y Qué es Irreversible

| Elemento | ¿Restaurable? | Condición / Procedimiento |
|---|---|---|
| **Application Slot A (`0x60040000`)** | **SÍ** | Re-flashear `bruce_pvt_a_prod_signed.bin` (`1.050.984 B`, SHA-256 `466ddd2dbcd8d1a66e2826f25849a6e5e45d9bb7e696e3fe0d500af56a5507a3`) o backup propio del slot. |
| **Application Slot B (`0x60840000`)** | **SÍ** | Re-flashear `gotham` OTA `316382` (`4.163.944 B`, SHA-256 `4545a7bcc889b911f19409ae363586806922c1423ca519ccdb44c595c1d9c261`) o backup propio. También recuperable con el flasher WebHID parchado (`Revert to Wi-Fi mode` corregido). |
| **FCB (`0x000000`) / Boot IVT (`0x001000`) / Bootloader A (`0x800000`)** | **SÍ (solo con backup previo)** | Requiere haber volcado los 16 MiB antes; escribir con HAB abierto (`ROMC` o `FR Blank`). |
| **`Factory KVS` (`0x038000`), `User KVS` (`0x028000`), `BT NVRAM` (`0x030000`), `Bootloader KVS` (`0x03C000`)** | **Solo con backup exacto del MISMO mando** | Cifrado por hardware **BEE Region 1** con clave única por SoC; los datos de otro mando **no sirven**. Si se borran sin backup propio, la calibración/serie de fábrica se pierde. |
| **`FIELD_RETURN` eFuse (`OCOTP 0x401F4400` bit 31)** | **NO (Irreversible)** | Fusible OTP físico. `FR Blank RT Family` (`HAB 0x56787856`) permanece abierto permanentemente, aunque las imágenes firmadas stock (`bruce`/`gotham`) siguen arrancando con normalidad. |

---

## 3. Recuperación Rápida hacia Slot B (`GPR6` / `SRC_GPR7 = 2`)

El selector de arranque del bootloader de Google reside en el registro **`SRC_GPR7` (`0x400F8038`)** (referido históricamente como `GPR6` en herramientas iniciales):
- **Cuándo usarlo:** Cuando un firmware flasheado en **Slot A (`0x60040000`)** no arranca o cuelga la inicialización USB/BT, mientras **Slot B (`0x60840000`)** contiene una imagen válida (ej. `gotham` de fábrica).
- **Procedimiento:**
  1. Entrar en modo **NXP BootROM SDP (`1FC9:0135`)**.
  2. Cargar el flashloader (`15A2:0073`) o escribir directamente tras bypass `ROMC` / estado `FR Blank`.
  3. Escribir el valor **`2`** en **`0x400F8038` (`SRC_GPR7`)** y emitir reinicio (`Reset`).
  4. El bootloader de 2ª etapa arrancará `Application Slot B` (`0x60840000`).

---

## 4. Recuperación ante Flasheo Interrumpido (Vía NXP BootROM SDP)

La BootROM de máscara (`0x00200000`) es inmutable y **no puede corromperse** aunque la Flash NOR quede completamente vacía o corrupta.

### 4.1 Entrada Forzada a NXP BootROM SDP (`1FC9:0135`)
- **Método A (desde Bootloader Google `18D1:946B`):**
  1. Desconectar USB-C y apagar el mando (`PMIC_KILL` o esperar apagado).
  2. Mantener pulsado **`Options (...)`** mientras se conecta el cable USB-C (el mando entra en `18D1:946B`, el LED permanece apagado).
  3. Pulsar simultáneamente **`Options (...)` + `Assistant` + `A` + `Y`** → el dispositivo re-enumera como **`1FC9:0135`** (`SP Blank` o `FR Blank RT Family`).
- **Método B (entrada directa):**
  1. Con el mando apagado, mantener pulsado el botón **`Stadia`** durante ~10 segundos mientras se conecta el cable USB-C hasta enumerar `1FC9:0135`.

### 4.2 Secuencia de Recuperación en `1FC9:0135`
1. Comprobar estado HAB con comando SDP `ERROR_STATUS` (`0x0505`):
   - `0x56787856` → Unidad ya `FR Blank` (HAB abierto).
   - `0x12343412` → Unidad `SP/SE Blank` (HAB cerrado). Si se desea restaurar stock `bruce`/`gotham` firmado, cargar `restricted_ivt_flashloader.bin` directamente; si se necesita reparar arranque no firmado, ejecutar primero `nxp-sdp-overrun` (modo `ROMC` temporal).
2. Cargar flashloader (`15A2:0073`) en `0x20000000` y saltar a `0x20000400`.
3. Ejecutar **una** de las dos acciones:
   - **Opción 1 (recuperación rápida):** fijar `SRC_GPR7` (`0x400F8038`) = `2` para arrancar el Slot B intacto.
   - **Opción 2 (restauración limpia):** verificar `ConfigureMemory`, borrar únicamente la región del slot corrupto (`0x60040000` o `0x60840000`) — **nunca** `0x000000–0x03FFFF` ni `0x800000` salvo restauración íntegra verificada — y escribir el respaldo `.bin` verificado por SHA-256, finalizando con `Reset`.
