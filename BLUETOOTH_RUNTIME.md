# Arquitectura del Runtime Bluetooth (`v0.3.0-alpha`)

> **Estado de hardware:** `installation_allowed=false` · `hardware_certified=false`. Sin blob HCD provisto (`hal_bt_get_hcd_weak() == false`), el runtime en placa entra de forma segura en `SUF_BT_STATE_NO_HCD`. Todas las sesiones completas se validaron mediante simulación host bajo ASan + UBSan.

---

## 1. Pila de módulos y flujo de datos

La pila Bluetooth unificada en [`bt_runtime.c`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/firmware/bluetooth/bt_runtime.c) y [`bt_runtime.h`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/firmware/bluetooth/bt_runtime.h) opera de forma cooperativa en un único contexto de primer plano (*single foreground owner*), soportando modo **Bluetooth Classic (BR/EDR)** y **BLE (HOGP + SMP)** sobre el controlador BCM43458F conectado a `LPUART3`:

```text
                ┌──────────────────────────────────────┐
                │            suf_bt_runtime_t          │
                │  (6824 B, estados DISABLED..FAULT)   │
                └──────┬────────────────────────┬──────┘
                       │                        │
        ┌──────────────▼──────────┐  ┌──────────▼──────────────┐
        │   Modo Boot (HCD)       │  │   Modo Operación HCI    │
        │   hci_boot + hci_h4     │  │   hci_h4 + hci_dispatch │
        └──────────────┬──────────┘  └───────┬──────────┬──────┘
                       │ (handoff rt->h4)    │ Event    │ ACL RX/TX
                       └─────────────────────┘          │
                                          ┌─────────────▼────────────┐
                                          │ hci_acl (RX) / hci_acl_tx│
                                          └──┬────────────────────┬──┘
                                   Classic   │                    │ BLE (CID fijos)
                         ┌───────────────────▼──┐          ┌──────▼─────────────┐
                         │ l2cap_classic        │          │ ble_hogp           │
                         │ CID 0x0001 Signaling │          │ CID 0x0004 ATT     │
                         │ PSM 0x0001 -> sdp    │          │ CID 0x0005 Signal  │
                         │ PSM 0x0011/13 -> hid │          │ CID 0x0006 SMP     │
                         └──────────────────────┘          │  └─► ble_crypto    │
                                                           └────────────────────┘
```

---

## 2. Capas de transporte, arranque y despacho HCI

### 2.1 Tramado H4 (`hci_h4.h` / `hci_h4.c`)
- Analizador incremental byte a byte (`suf_h4_feed`) para paquetes H4: `0x02` (`SUF_H4_ACL`), `0x03` (`SUF_H4_SCO`), `0x04` (`SUF_H4_EVENT`) y `0x05` (`SUF_H4_ISO`), con cuerpo máximo `SUF_H4_MAX_BODY = 1024` bytes.
- Cualquier cabecera desconocida o longitud fuera de rango activa `rx->fault = true` y devuelve `false` para aislar la sesión en `SUF_BT_ERR_H4_FRAME`.

### 2.2 Arranque y descarga PatchRAM (`hci_boot.h` / `hci_boot.c`) + transferencia de cola H4
- Secuencia de estados: `RESET_ROM` (`0x0C03`) -> `MINIDRIVER` (`0xFC2E`) -> `DOWNLOAD` (`Write_RAM 0xFC4C` .. `Launch_RAM 0xFC4E` validados previamente mediante `suf_hcd_iter_next` antes de resetear la radio) -> `SETTLE` (`250 ms`, más `50 ms` tras `MINIDRIVER`) -> `RESET_PATCHED` (`0x0C03`) -> `READY`.
- Temporizadores: `HCI_TIMEOUT_MS = 1000 ms` por comando y `H4_GAP_TIMEOUT_MS = 200 ms` para paquetes H4 parciales.
- **Transferencia de bytes residuales (*trailing-byte handoff*):** al alcanzar `SUF_HCI_BOOT_READY`, [`bt_runtime.c:502`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/firmware/bluetooth/bt_runtime.c#L500-L508) ejecuta `rt->h4 = rt->boot.rx;` sin reiniciar el parser. Así, si el controlador envió la cabecera parcial de un evento posterior en la misma ráfaga UART que el último `Command Complete`, los bytes restantes continúan reensamblándose limpiamente en el runtime principal.

### 2.3 Despachador HCI (`hci_dispatch.h` / `hci_dispatch.c`) y corrección de opcodes
- **Corrección crítica de opcodes HCI (`bt_protocol.h:32-33`):** respecto a la línea base `0433e0a`, se corrigió `SUF_HCI_OP_WRITE_AUTH_ENABLE` de `0x0C24u` a **`0x0C20u`** (Bluetooth Core Spec Vol 4 Part E §7.3.22) y se añadió `SUF_HCI_OP_WRITE_CLASS_OF_DEV` como **`0x0C24u`** (§7.3.26).
- **Configuración inicial determinista:** 12 pasos en Classic (`READ_BD_ADDR`, `READ_BUFFER_SIZE`, `READ_LOCAL_FEATURES`, `SET_EVENT_MASK`, `WRITE_SSP_MODE`, `WRITE_DEF_LINK_POL = 0x0005` para Switch 2, `WRITE_CLASS_OF_DEV = {0x08, 0x25, 0x00}`, `WRITE_LOCAL_NAME`, `WRITE_LE_HOST_SUPP`, `LE_SET_EVENT_MASK`, `LE_READ_BUFFER_SIZE`, `WRITE_SCAN_ENABLE = 0x03`) y 15 pasos en BLE (sustituyendo el paso 11 por `LE_SET_ADV_PARAMS`, `LE_SET_ADV_DATA`, `LE_SET_SCAN_RSP`, `LE_SET_ADV_ENABLE`).
- **Cola y temporización:** cola circular de `SUF_HCI_CMD_QUEUE_DEPTH = 8` entradas (parámetros hasta `48 B`, más envío directo de `WRITE_LOCAL_NAME` de 248 B), timeout `SUF_HCI_DEFAULT_TIMEOUT = 1000 ms`, control por créditos `cmd_credits` y gestión de eventos `0x03`..`0x3E` (incluyendo `0x10` Hardware Error, `0x13` NOCP, `0x17`/`0x18` Link Key Request/Notification, `0x31..0x36` SSP, `0x3E` LE Meta).

### 2.4 Reensamblado ACL RX (`hci_acl.h`) y transmisión ACL por créditos (`hci_acl_tx.h`)
- **`hci_acl`:** filtra por `handle` activo y reensambla SDU L2CAP hasta `SUF_HCI_ACL_SDU_MAX = 700 B`. `suf_hci_acl_link()` reinicia buffers en cada conexión y desconexión, evitando fugas entre sesiones aunque se reutilice el mismo `handle`.
- **`hci_acl_tx`:** cola de `SUF_ACL_TX_QUEUE_DEPTH = 4` SDU completos, fragmentación automática por `controller_mtu` (`PB=2` inicio, `PB=1` continuación), contabilidad de `outstanding` frente a `credit_limit` y reembolso exclusivo sobre el `handle` coincidente al recibir HCI `0x13` (*Number of Completed Packets*). `bt_runtime` drena como máximo `4` fragmentos por tick.

---

## 3. Protocolos Classic BR/EDR (`l2cap_classic`, `sdp_classic`, `hid_classic`)

1. **`l2cap_classic`:**
   - Gestiona señalización `CID 0x0001` tanto **entrante como saliente** (`CONNECT`, `CONNECT_RSP`, `CONFIG`, `CONFIG_RSP`, `DISCONNECT`, `DISCONNECT_RSP`, `ECHO`, `INFO`, `REJECT`) para 3 canales fijos: `SDP` (`PSM 0x0001` -> `CID 0x0040`), `HID Control` (`PSM 0x0011` -> `CID 0x0041`) y `HID Interrupt` (`PSM 0x0013` -> `CID 0x0042`), MTU por defecto `672 B` (mínimo `48 B`), timeout de canal `4000 ms`.
   - **Compuerta de seguridad:** los PSM HID (`0x0011` y `0x0013`) rechazan apertura (`result = 3`, seguridad bloqueada) mientras `suf_classic_set_hid_authorized(true)` no haya sido habilitado por `Authentication Complete` o `Encryption Change`.
2. **`sdp_classic`:**
   - Atiende `ServiceSearchRequest` (`0x02`), `ServiceAttributeRequest` (`0x04`) y `ServiceSearchAttributeRequest` (`0x06`) de forma sin estado (*stateless*).
   - Expone registro HID (`0x00010000`) y PnP (`0x00010001`) para **Switch Pro** (`057E:2009`, descriptor HID BT de `170 B`) y **Universal HID** (`1209:945F`, descriptor de `121 B`).
   - Implementa paginación compatible con macOS (`ContinuationState` de 2 bytes big-endian, límite `SDP_MAX_ATTR_CHUNK = 256 B`).
3. **`hid_classic`:**
   - Implementa HIDP (`GET_REPORT`, `SET_REPORT`, `GET_PROTOCOL`, `SET_PROTOCOL`, `CONTROL`).
   - En Switch Pro emite reportes `0xA1 0x3F` (13 B) por defecto y tras el subcomando `0x03 0x30` pasa a reportes completos `0xA1 0x30` (50 B), respondiendo subcomandos `0x01`, `0x02`, `0x10`, `0x21`, `0x30`, `0x40`, `0x48` con tramas `0xA1 0x21` (50 B) y decodificando rumble HD `0xA2 0x10` hacia `suf_haptics_set_cmd`.
   - Ante `HIDP_CTRL_VIRTUAL_CABLE_UNPLUG` (`0x15`), borra el slot emparejado del par en RAM (`suf_bt_slot_clear`) y envía `HCI_Disconnect`.

---

## 4. Pila BLE (`ble_crypto` + `ble_hogp`)

1. **`ble_crypto` (`ble_crypto.h` / `ble_crypto.c`):**
   - Implementación autónoma FIPS-197 AES-128 (`suf_aes128_encrypt`), función `e` (`suf_smp_e`), función de confirmación `c1` (`suf_smp_c1`, Vol 3 Part H §2.2.3) y derivación `s1` (`suf_smp_s1`, §2.2.4), inversión de octetos wire LSB <-> crypto MSB (`suf_ble_reverse_bytes`), comparación en tiempo constante (`suf_ble_ct_equal`) y borrado seguro sin optimización muerta (`suf_ble_secure_zero`).
2. **`ble_hogp` (`ble_hogp.h` / `ble_hogp.c`):**
   - Multiplexa `CID 0x0004` (ATT, MTU negociable `23..247 B`), `CID 0x0005` (LE L2CAP Signaling, `Connection Parameter Update Request` 7.5–11.25 ms) y `CID 0x0006` (SMP).
   - **Tabla GATT explícita (`0x0001..0x0026`):** GAP (`0x1800`), GATT (`0x1801`), DIS (`0x180A`, `"Microsoft"`/`"1914"` en Xbox), BAS (`0x180F`, nivel de batería con CCCD `0x0016`) y HID (`0x1812`, `Report Map` con soporte `Read_Blob`, `Input` en `0x0021`/CCCD `0x0022`, `Output` en `0x0025`).
   - **Compatibilidad Xbox Series `045E:0B13` y Samsung Tizen:** anuncio BLE de 18 B con `Flags 0x06`, `Appearance 0x03C4`, **Samsung Tizen Microsoft MSD** (`06 FF 06 00 03 00 80`), UUID `0x1812`, Scan Response `"Xbox Wireless Controller"`, y propiedades `Read | WriteNoRsp` (`0x06`) en `0x2A4C` (`HID Control Point`) y `0x2A4E` (`Protocol Mode`).
   - **Compuerta de cifrado y emparejamiento SMP:** lecturas de características protegidas sin cifrado devuelven `SUF_ATT_ERR_INSUFF_ENCRYPTION` (`0x0F`). El emparejamiento *Just-Works* calcula `c1`/`s1`, notifica el STK por `on_stk_ready`, `on_h4_packet` intercepta `LE LTK Request` (`0x3E` sub `0x05`) para responder con `pending_stk` o con el LTK guardado (`suf_ble_hogp_lookup_ltk` con `addr_type == 1`), y tras `Encryption Change(true)` distribuye `ENCRYPTION_INFO` y `MASTER_IDENT` con `EDIV` + `Rand` derivados de forma determinista (`suf_ble_hogp_derive_ediv_rand` vía `suf_smp_e`) guardando el LTK en el slot activo; ante reinicio simulado verifica `EDIV`/`Rand` y responde con rechazo negativo `0x201B` si no coinciden (`test_ble_hogp`, `test_bt_session`, `test_runtime_integration` Escenario C).

---

## 5. Gestor de 4 slots redactado, almacenamiento volátil y degradación sin HCD

- **4 slots (`SUF_BT_SLOT_COUNT = 4`):** `suf_bt_host_slot_t` almacena `valid`, `addr_type` (`0` Classic, `1` BLE), `bd_addr[6]`, `link_key[16]` (Link Key o LTK) y `profile`. El cambio de slot (`Stadia + A/B/X/Y` o Vendor `0xF8` op `0x01`) rechaza slots vacíos, desconecta el enlace actual si la dirección difiere y reconecta/publicita al finalizar la desconexión.
- **Redacción estricta en Vendor `0xF0` / `0xF8`:** `profile_suf_vendor.c:300-308` exporta por slot únicamente `valid`, `addr_type`, `profile` y los 2 últimos octetos de la dirección (`bd_addr[4..5]`). **`link_key` nunca abandona el firmware** (verificado mediante búsqueda exhaustiva de subcadenas de 4 bytes en el Escenario H de `test_runtime_integration.c`).
- **Aviso de almacenamiento volátil:** mientras `nor_ops == NULL` en `hal_rt1061.c`, `persistence_mode = 0` (`volatile_ram`). Los slots y claves sobreviven a `STOP sleep` en DTCM (`PGC_CPU_CTRL = 0`), pero **se pierden al retirar la alimentación**.
- **Degradación segura sin HCD:** cuando `get_hcd()` devuelve `false` o tamaño `0`, `suf_bt_runtime_start()` fija `SUF_BT_STATE_NO_HCD` (`last_error = SUF_BT_ERR_NONE`) y retorna sin inicializar `LPUART3`, sin resetear ni alimentar la radio BCM43458F y sin marcar `SUF_FAULT_BT`.
