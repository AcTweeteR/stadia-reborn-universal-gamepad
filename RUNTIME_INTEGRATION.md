# Integración de Runtime Cooperativo (`v0.3.0-alpha`)

> **Estado de certificación:** `installation_allowed=false` · `hardware_certified=false` · `release_channel="alpha"` · `proprietary_blobs_included=false`.  
> Ninguna afirmación de este documento equivale a `PASS_HARDWARE`. Todas las validaciones dinámicas se ejecutaron en simulación determinista sobre host con ASan + UBSan (`make -C firmware audit-test` y `make -C firmware host-test`) y verificación estática sobre los 6 ELF ARM Cortex-M7.

---

## 1. Auditoría: código desconectado en `0433e0a` vs runtime real en `v0.3.0-alpha`

### 1.1 Estado en la línea base `0433e0a` (`v0.2.0-alpha`)

En el commit [`0433e0a`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/firmware/core/main.c), `firmware/Makefile` compilaba en `CORE_SRCS` varios subsistemas de audio, Bluetooth y persistencia NOR, pero `firmware/core/main.c` contenía un bucle acoplado directamente a `hal_*` que **no los instanciaba ni los ejecutaba**:

| Subsistema / Módulo | Estado en `0433e0a` | Motivo de desconexión |
|---|---|---|
| `audio/uac_bridge.c`, `audio/pcm_stream.c` | Compilado solo en `CORE_SRCS` / `host-test` | `main.c` solo declaraba `static suf_audio_manager_t g_audio;` con `g_audio.state.mic_muted = true;` fijo; sin `audio_runtime`, sin `sai_edma`, sin `usb_audio.c` ni `TinyUSB audio_device.c`. |
| `bluetooth/hci_h4.c`, `hci_boot.c`, `hci_acl.c`, `hci_acl_tx.c`, `l2cap_classic.c` | Compilado solo en `CORE_SRCS` / `host-test` | No existía `hci_dispatch`, `sdp_classic`, `hid_classic`, `ble_hogp` ni `bt_runtime`; `main.c` no inicializaba UART3 ni procesaba tráfico HCI/L2CAP. |
| `settings/nor_store.c`, `settings/journal.c` | Compilado en `CORE_SRCS` / `host-test` | `main.c` llamaba a `suf_settings_defaults(&g_settings)` sin abrir `suf_nor_store_t`; `0xF6` no tenía backend en runtime. |
| `usb/usb_audio.c`, `hardware/sai_edma.c` | Inexistentes en `0433e0a` | No había capa de enlace entre TinyUSB UAC2 y el bus SAI1/eDMA. |

### 1.2 Grafo de llamadas real en `v0.3.0-alpha` (`f14e1e8` + `29031c1`)

En `v0.3.0-alpha`, [`firmware/core/main.c`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/firmware/core/main.c#L1-L14) delega toda la ejecución a [`suf_runtime_init`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/firmware/core/runtime.c#L218-L323) y [`suf_runtime_tick`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/firmware/core/runtime.c#L325-L498) mediante la tabla de inyección de dependencias [`suf_board_ops_t`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/firmware/core/runtime.h#L30-L62) provista por [`hal_rt1061_board_ops()`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/firmware/hardware/hal_rt1061.c#L758-L810):

```text
Reset_Handler (startup.c)
 └─► suf_start() [VTOR, .data, .bss, hal_ocram_dma_init]
      └─► main() [main.c]
           ├─► suf_runtime_init(&g_runtime, hal_rt1061_board_ops())
           │    ├─► board->init_clocks() / board->init_peripherals()
           │    ├─► nor_store (si nor_ops != NULL && nor_policy != NULL) ──► settings
           │    ├─► suf_wifi_init() + apply_boot_combo() + suf_input_init() + suf_haptics_init()
           │    ├─► suf_power_init() + suf_power_poll_i2c(i2c1) [BQ2742X/BQ25601]
           │    ├─► suf_audio_runtime_init() [si !SUF_BUILD_MINIMAL_USB]
           │    │    └─► uac_bridge + pcm_stream + sai_edma + audio_manager (WM8904/TS3A227E)
           │    ├─► suf_bt_runtime_init() + suf_bt_runtime_start() [si board->bt_enabled]
           │    │    └─► h4 + hci_boot + hci_dispatch + hci_acl + hci_acl_tx + l2cap + sdp + hid_classic + ble_hogp
           │    └─► board->usb_init() ──► suf_usb_init() + suf_usb_attach_audio_runtime()
           │
           └─► bucle infinito: suf_runtime_tick(&g_runtime)
                ├─► Cada tick (1 ms nominal):
                │    ├─► board->usb_task() [tud_task(), re-enumeración, respuestas HID/Vendor]
                │    ├─► read_buttons() + read_adc() ──► suf_input_process()
                │    ├─► handle_special_action() [Assistant/Capture] + combo BT Stadia+A/B/X/Y
                │    ├─► board->usb_send_input() [XInput / HID Gamepad]
                │    └─► suf_bt_runtime_tick() + suf_bt_runtime_send_input() (~125 Hz / 8 ms) + batería
                ├─► Cada 10 ms: suf_haptics_update() [+ set_haptics_pwm() si haptics_hw_verified]
                ├─► Cada 250 ms:
                │    ├─► suf_power_poll_i2c(i2c1)
                │    ├─► suf_led_mix() + suf_lp5562_apply(i2c2) [siempre B_PWM == 0]
                │    ├─► suf_audio_runtime_poll() [+ usb_reenum si audio_hw_verified && usb_audio_enable]
                │    └─► suf_power_check_auto_sleep() ──► bt_prepare_sleep() + enter_stop_sleep() + bt_resume()
                └─► handle_vendor_requests() [0xF0..0xF8] + suf_runtime_sync_vendor()
```

En variantes mínimas (`-DSUF_BUILD_MINIMAL_USB=1`), `bt_rt` y `audio_rt` se sustituyen por `suf_audio_manager_t audio_stub` con `mic_muted = true` y `bt_enabled = false`, manteniendo exactamente la misma máquina de estados cooperativa para USB HID/XInput, entrada, alimentación, LED y protocolo Vendor.

---

## 2. Diseño del planificador cooperativo no bloqueante

El planificador de [`runtime.c`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/firmware/core/runtime.c) carece de RTOS (`CFG_TUSB_OS = OPT_OS_NONE`), evitando cambios de contexto y asignaciones dinámicas:

1. **Presupuestos acotados por tick (`1 ms`):**
   - **USB:** `tud_task()` procesa eventos del controlador ChipIdea HS (`USB_OTG1_IRQHandler` encola eventos en `_dcd_data`) y gestiona re-enumeraciones no bloqueantes mediante ventana temporal (`reenum_until_ms = now_ms + 250`).
   - **Bluetooth:** `suf_bt_runtime_tick()` limita cada tick a `SUF_BT_RX_BUDGET_BYTES = 256 B` de lectura UART H4 y `SUF_BT_TX_FRAGS_PER_TICK = 4` fragmentos ACL TX. La descarga de parches HCD (`suf_hci_boot_tick`) y la configuración HCI (`suf_hci_dispatch_tick`) avanzan por máquina de estados, manteniendo el tráfico USB HID activo al 100 % durante el arranque BT (verificado en el Escenario E de `test_runtime_integration.c`).
   - **Entrada inalámbrica:** `SUF_BT_INPUT_INTERVAL_MS = 8` ms (~125 Hz) desacopla la cadencia BT del polling USB de hasta 1000 Hz.
2. **Temporización de periféricos lentos:**
   - **Háptica (`10 ms`):** actualización de envolvente y apagado automático.
   - **Telemetría I2C y sueño (`250 ms`):** lectura de `BQ2742X`/`BQ25601` en `LPI2C1`, mezcla y envío a `LP5562` en `LPI2C2`, sondeo de jack `TS3A227E` (con debounce de `50 ms`) y comprobación de auto-sleep (`suf_power_check_auto_sleep`).
3. **Suspensión cooperativa (`STOP mode`):**
   - Antes de invocar `enter_stop_sleep()`, `suf_bt_runtime_prepare_sleep()` desconecta limpiamente el enlace activo, deshabilita publicidad/escaneo y conserva los slots en DTCM (`RT_PGC_CPU_CTRL = 0` en `hal_rt1061.c`). Al despertar por flanco descendente en el botón Stadia (`GPIO2_11`), `suf_bt_runtime_resume()` reactiva escaneo o publicidad sin perder claves ni emparejamientos en RAM.

---

## 3. Aislamiento de fallos por subsistema (`fault_mask`)

Cada subsistema mantiene su estado independiente y publica errores agregados en `rt->fault_mask` (expuesto al host en Vendor `0xF0[47]` y `0xF8[31]`):

| Bit | Constante (`runtime.h`) | Origen del fallo | Degradación segura y aislamiento |
|---|---|---|---|
| Bit 0 (`0x01`) | `SUF_FAULT_BT` | `rt->bt_rt.state == SUF_BT_STATE_FAULT` (error UART, H4, boot, timeout HCI, Hardware Error `0x10`, L2CAP o ACL TX) | Desmonta enlaces (`teardown_link`), apaga háptica asociada, fija `FAULT` sin bucle de resets; USB, entrada, audio y LED continúan operando (Escenario F). |
| Bit 1 (`0x02`) | `SUF_FAULT_AUDIO` | `rt->audio_rt.rt_state == SUF_AUDIO_STATE_FAULT` (fallo de probe I2C WM8904 o fallo en `sai_edma_start` / `submit_rx`) | Fuerza `mic_muted = true`, `mic_active = false`, `usb_uac_enabled = false`; USB HID/XInput y Bluetooth continúan operando (Escenario G). |
| Bit 2 (`0x04`) | `SUF_FAULT_ADC` | `board->read_adc == NULL` o retorno `false` (timeout ADC1) | Centra ejes (`stick_center`) y gatillos (`trig_idle_adc`) conservando los 17 botones digitales GPIO activos (`runtime.c:350-361`). |
| Bit 3 (`0x08`) | `SUF_FAULT_POWER` | Fallo de lectura `LPI2C1` en `suf_power_poll_i2c` | Mantiene el último estado válido de batería o modo sin batería según `support_no_bat` sin bloquear el tick. |
| Bit 4 (`0x10`) | `SUF_FAULT_NOR` | Fallo al abrir `nor_store`, doble slot corrupto al cargar, o rechazo de escritura en journal doble-corrupto | Carga valores por defecto en RAM y rechaza sobrescrituras inseguras (`journal.c inspect() == -2`); permite recuperación limpia si el medio vuelve a estar íntegro (Escenario J). |

---

## 4. Barreras de seguridad física activas (`v0.3.0-alpha`)

En [`firmware/hardware/hal_rt1061.c`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/firmware/hardware/hal_rt1061.c#L673-L799) todas las salidas físicas no validadas sobre placa real permanecen bloqueadas por defecto en tiempo de compilación y de ejecución:

| Barrera en `g_hal_board_ops` / `settings` | Valor actual | Efecto verificado |
|---|---|---|
| `audio_hw_verified` | `false` | `suf_audio_runtime_init` deja `rt_state = SUF_AUDIO_STATE_DISABLED_UNVERIFIED`; cero escrituras I2C al WM8904 y cero arranques SAI1/eDMA. |
| `haptics_hw_verified` | `false` | `suf_runtime_tick` nunca llama a `set_haptics_pwm` (que además es `NULL`); Vendor `0xF5` devuelve `VENDOR_ERR_CMD` fuera de `SUF_HOST_TEST` (`profile_suf_vendor.c:244-246`). |
| `bt_ops.get_hcd` | `hal_bt_get_hcd_weak` -> `false` | `suf_bt_runtime_start` transiciona a `SUF_BT_STATE_NO_HCD` sin inicializar LPUART3 ni pulsar `BT_REG_ON` (`reset_radio`). |
| `bt_ops.get_entropy` | `NULL` | Falla en cerrado (*fail-closed*) para operaciones criptográficas SMP que requieran entropía hasta validar el TRNG de la placa. |
| `nor_ops` / `nor_policy` | `NULL` / `NULL` | `persistence_mode = 0` (`volatile_ram`); Vendor `0xF6` op `0x01` devuelve `VENDOR_ERR_CMD` sin tocar la Flash QSPI/FlexSPI. |
| `set_haptics_pwm` | `NULL` | `hal_haptics_init()` mantiene `GPIO_B1_00`/`GPIO_B1_01` en estado seguro sin PWM activo. |
| `sai_ops` | `NULL` (`default`/`minimal`) o `&g_hal_sai1_edma_ops` (`integ`) | Incluso en `integ`, `hal_sai1_edma_start` comprueba `hal_rt1061_board_ops()->audio_hw_verified` y devuelve `false` mientras sea `false`. |
| `settings.usb_audio_enable` / `mic_default_muted` | `0` / `1` | Descriptor UAC2 ausente por defecto; micrófono silenciado por defecto. |

Estas barreras mantienen coherente el manifiesto [`releases/v0.3.0-alpha/manifest.json`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/releases/v0.3.0-alpha/manifest.json): `installation_allowed: false`, `hardware_certified: false`.
