# Pruebas de Sesión Bluetooth (`BLUETOOTH_SESSION_TESTS.md`)

> **Alcance de verificación:** Todas las pruebas documentadas aquí pertenecen a la suite simulada en host con **AddressSanitizer + UndefinedBehaviorSanitizer** (`-fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror`). No representan pruebas sobre silicio RT1061/BCM43458F físico (`installation_allowed=false`, `hardware_certified=false`).

---

## 1. Resultados ejecutados con ASan / UBSan (`make -C firmware audit-test`)

Salida exacta observada al ejecutar `make -C firmware audit-test`:

```text
build/test_hci
Synthetic H4, PatchRAM and ACL tests passed
build/test_uart_h4_io
UART H4 deadline, RX and error tests passed
build/test_l2cap_classic
Classic L2CAP signaling tests passed
build/test_hci_acl_tx
ACL TX fragmentation, credits and disconnect passed
build/test_hci_dispatch
HCI dispatch & outbound L2CAP tests passed (sizeof(suf_hci_dispatch_t)=624)
build/test_bt_classic_services
PASS: 4 test groups (bt classic sdp + hidp)
build/test_ble_hogp
BLE HOGP tests passed (7 suites, sizeof(suf_ble_hogp_t)=168)
build/test_bt_session
sizeof(suf_bt_runtime_t) = 6824 bytes
[PASS] test_missing_hcd_safe_degradation
[PASS] test_classic_17_step_switch_pro
[PASS] test_ble_hogp_xbox_session
[PASS] test_slots_sleep_and_fault_recovery
ALL BT SESSION TESTS PASSED
```

Adicionalmente, en `build/test_runtime_integration` pasaron los escenarios BT integrados `Scenario B`, `Scenario C`, `Scenario E`, `Scenario F`, `Scenario H`, `Scenario I` (25 ciclos Classic + 25 BLE + 25 USB) y el soak de `10,000` ticks (`ACL=1254` tramas TX sin fallos).

---

## 2. Desglose exacto de los 17 pasos Classic Switch Pro (`test_classic_17_step_switch_pro`)

Definido en [`tests/firmware/test_bt_session.c:550-760`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/tests/firmware/test_bt_session.c#L550-L760), utilizando `SUF_BT_MODE_CLASSIC` y `SUF_PROFILE_SWITCH_PRO`:

| Paso | Fase simulada | Estímulo / Trama verificada | Aserciones exactas |
|---|---|---|---|
| **1–3** | Boot HCD + *trailing H4 byte* + Config HCI | HCD (`Write_RAM 0xFC4C` + `Launch_RAM 0xFC4E`) con cola parcial `{0x04, 0xFF, 0x02}` al final del 2.º `HCI_Reset`, completada después con `{0xAA, 0xBB}`. | `sim.reset_count == 2`, `!sim.partial_tail_sent`, `rt.hci.unknown_event_count == 1`, `sim.saw_link_policy_0005 == true`, `strcmp(sim.captured_name, "Pro Controller") == 0`, `bd_addr` coincidente, `sim.last_scan_enable == 0x03`, estado `SUF_BT_STATE_READY`. |
| **4–5** | Conexión ACL entrante + Seguridad + L2CAP SDP | Evento `0x04` (`Connection Request`) -> `0x0409` (`Accept`); `0x03` (`handle = 0x000B`), `0x06` (`Auth`), `0x08` (`Enc`); apertura L2CAP `PSM 0x0001` (`peer_cid = 0x0050`, MTU 672). | `rt.state == SUF_BT_STATE_CONNECTING`, `rt.l2cap.authorized == true`, `sdp_local == 0x0040`. |
| **6–7** | SDP paginado estilo macOS (`max_attr = 64`) | `ServiceSearchAttributeRequest` (`0x06`) por UUID `0x0100` (L2CAP) con rango `0x0000..0xFFFF` y `ContinuationState` iterado hasta `cont_len == 0`. | Reensamblado byte a byte igual a `0x36 || len || suf_sdp_build_hid_record(SWITCH_PRO) || suf_sdp_build_pnp_record(SWITCH_PRO)`. |
| **8–9** | Apertura de canales HID Control e Interrupt | L2CAP `PSM 0x0011` (`0x0051` -> `0x0041`) y `PSM 0x0013` (`0x0052` -> `0x0042`) tras autorización. | `rt.state == SUF_BT_STATE_CONNECTED`, `prt.bt_connected == true`. |
| **10 & 12** | Reporte de entrada compacto `0x3F` en cable H4 | `A | B | Menu`, `lx=16384`, `ly=-16384`, `rx=-8192`, `ry=8192`, `rt=65535`. | Comparación exacta (`memcmp`) contra `k_ref_3f_wire` (22 B: `02 0B 20 11 00 | 0D 00 52 00 | A1 3F 83 02 08 00 B2 F0 B1 00 67 F0 66`). |
| **11** | Subcomandos Switch Pro y paso a modo `0x30` | Inyección `0xA2 0x01` con subcomandos `0x01(0x03)`, `0x02(0x00)`, `0x10(0x00)`, `0x03(0x30)`, `0x48(0x01)` y envío de entrada posterior. | 5 respuestas `0xA1 0x21` de `50 B` con `sdu[15] == subcmds[i]`, `prt.input_mode == 0x30`, y siguiente reporte de entrada emitido como trama H4 ACL de `59 B` (`0xA1 0x30` de `50 B`). |
| **13–14** | Rumble HD entrante (`0xA2 0x10`) | Trama `{0xA2, 0x10, 0x01, 0x80, 0xC8, 0x40, 0x40, 0x80, 0x64, 0x40, 0x40}`. | `hap.active == true`, `hap.raw_left == 65535`, `hap.raw_right == 32767`. |
| **15–16** | Desconexión HCI (`0x05`, razón `0x13`) | `Disconnection Complete` sobre `handle = 0x000B`. | `rt.state == SUF_BT_STATE_READY`, `!acl_rx.connected`, `!acl_tx.connected`, `outstanding == 0`, canales HID cerrados, `!hap.active`, `pwm == 0`, `!prt.bt_connected`, `last_scan_enable == 0x03`. |
| **17** | Reconexión reutilizando el mismo `handle = 0x000B` | Nueva secuencia `0x04`/`0x03`/`0x06`/`0x08` + L2CAP HID + entrada + rumble. | `prt.input_mode == 0x3F` (sin fuga de `0x30` de la sesión previa), `k_ref_3f_wire` exacto y rumble funcional. |

---

## 3. Sesión BLE HOGP + SMP + Tizen MSD Xbox Series `045E:0B13` (`test_ble_hogp_xbox_session`)

Definida en [`tests/firmware/test_bt_session.c:762-999`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/tests/firmware/test_bt_session.c#L762-L999), en modo `SUF_BT_MODE_BLE` con `SUF_PROFILE_XINPUT`:

1. **Publicidad y Scan Response:** verifica el bloque Samsung Tizen Microsoft MSD `{0x06, 0xFF, 0x06, 0x00, 0x03, 0x00, 0x80}` en `ADV` (`LE_SET_ADV_DATA`), `"Xbox Wireless Controller"` en `SCAN_RSP` (`LE_SET_SCAN_RSP`) y `last_adv_enable == 0x01`.
2. **Conexión LE y MTU ATT:** `LE Connection Complete` (`0x3E` sub `0x01`, `handle = 0x0010`, dirección aleatoria `addr_type = 1`), seguido de `Exchange MTU Request` (`0x02`, `247`) -> respuesta `0x03` con `247`.
3. **Compuerta de cifrado pre-bonding:** intento de lectura ATT (`0x0A`) del handle `SUF_BLE_HDL_HID_MAP_VAL` (`0x001F`) antes de cifrar -> devuelve `ATT Error Response` (`0x01`) con código `SUF_ATT_ERR_INSUFF_ENCRYPTION` (`0x0F`).
4. **Emparejamiento SMP *Just-Works*:** intercambio completo `PAIRING_REQ` (`0x01`) -> `PAIRING_RSP` (`0x02`) -> `PAIRING_CONFIRM` (`0x03` validado con `suf_smp_c1`) -> `PAIRING_RANDOM` (`0x04`) -> cálculo de `STK` con `suf_smp_s1` -> `LE LTK Request` (`0x3E` sub `0x05`) respondido con `SUF_HCI_OP_LE_LTK_RPLY` (`0x201A`) y el `STK` exacto.
5. **Distribución de LTK y persistencia en slot:** tras `Encryption Change(true)` (`0x08`), el dispositivo transmite `ENCRYPTION_INFO` (`0x06`, 17 B) y `MASTER_IDENT` (`0x07`, 11 B) y guarda el LTK en `slots[0]` (`valid=1`, `addr_type=1`).
6. **Descubrimiento y suscripción:** lectura completa de `Report Map` mediante `Read_Blob` (`0x0C`/`0x0D`) hasta coincidir con `suf_ble_hogp_report_map(SUF_PROFILE_XINPUT)`, activación de `HID_IN_CCCD` (`0x0022`) y `BAS_LEVEL_CCCD` (`0x0016`) -> `rt.state == SUF_BT_STATE_CONNECTED`.
7. **Notificaciones, rumble y reconexión rápida:**
   - Notificación HID `0x1B` verificada byte a byte contra `k_ref_xbox_ntf` (19 B: `1B 21 00 | FF FF FF FF 00 80 00 80 FF 03 00 00 01 01 08 00`).
   - Notificación de batería `73%` en handle `0x0015`.
   - Comando de rumble `ATT Write_Cmd` (`0x52`) en handle `0x0025` con `80%` izquierda / `20%` derecha -> `hap.raw_left == 52428` y `hap.raw_right == 13107`.
   - Desconexión (`0x05`) -> retorno a `READY`, háptica detenida, publicidad reactivada (`0x01`), y reconexión rápida donde `LE LTK Request` responde automáticamente con el `LTK` guardado en `slots[0]`.

---

## 4. Pruebas de 4 slots, sueño/reanudación, fallo UART y falta de HCD

- **Degradación sin HCD (`test_missing_hcd_safe_degradation`):** tanto con `get_hcd() == false` como con `hcd_size == 0`, `suf_bt_runtime_start()` retorna `false` en `SUF_BT_STATE_NO_HCD`; 50 ticks consecutivos mantienen `0` llamadas a `uart_init`, `reset_radio`, `uart_rx`, `uart_tx` y `power_off_radio`.
- **Cambio de 4 slots (`test_slots_sleep_and_fault_recovery`):** con slots `0..2` válidos y slot `3` vacío (`valid_mask = 0x07`), el cambio a slot `3` es rechazado (`active_slot` permanece en `0`); el cambio de slot `0` a slot `1` mientras hay enlace activo emite `HCI_Disconnect` y al completarse la desconexión dispara `HCI_Create_Connection` (`0x0405`) hacia la dirección del slot `1`.
- **Sueño y reanudación:** `suf_bt_runtime_prepare_sleep()` transiciona a `SUF_BT_STATE_SUSPENDED` conservando `valid_mask == 0x07`; `suf_bt_runtime_resume()` restaura `SUF_BT_STATE_READY`. `clear_slot(1)` deja `0x05` y `clear_all_slots()` deja `0x00`.
- **Fallo UART RX:** al inyectar error en `uart_rx` (`-1`), `rt.state` pasa a `SUF_BT_STATE_FAULT` con `last_error == SUF_BT_ERR_UART_RX` y `fault_count == 1`; durante 20 ticks posteriores `fault_count` permanece en `1` y `reset_radio_calls` no se incrementa (cero bucles de reinicio).
