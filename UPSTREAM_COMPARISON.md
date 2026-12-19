# Comparación de fuentes externas

Se consultaron 65 referencias, incluidas Linux, MCUXpresso y proyectos complementarios. GitHub devolvió 47 revisiones. El campo SPDX es metadato del repositorio. La ausencia de una licencia identificada excluye la copia. La tabla distingue lectura de fuentes, descarga del README y metadatos. No se validaron individualmente todos los forks ni el contenido de cada rama. Los títulos de PR y ramas son pistas para revisión posterior.

## Contraste con la placa documentada

[stadia-ram-hello](https://github.com/gomezluisj/stadia-controller-re/tree/94a19710032d820ab80d636a974c0f32e98e25d9/firmware/stadia-ram-hello) y sus [capturas](https://github.com/gomezluisj/stadia-controller-re/tree/94a19710032d820ab80d636a974c0f32e98e25d9/evidence) están bajo MIT según la licencia raíz de Luis Gomez Arraga. Las medidas corresponden a su montaje. Los extractos de consola no equivalen a capturas completas del bus.

| Subsistema | Evidencia ajena | Diferencia en SUF |
|---|---|---|
| Arranque y clocks | Programa RAM con CDC y linker propio | TinyUSB y dos enlaces. SysTick presupone 528 MHz. No se hereda certificación XIP |
| Botones, gatillos y sticks | cdc_l2r2_gpio2_10.log y main.c documentan alimentación Hall activa baja, 17 GPIO y seis canales | Orden y pines contrastados. Sin mediciones de extremos por unidad |
| UART y radio | main.c configura mux, CTS, RXRTSE y FIFO, reinicia HCI, envía FC2E separado y espera respuesta | SUF enviaba a ciegas y confundía el comando con la firma. Se retira el envío y se reconoce Write_RAM con BRCMcfgS en 0x220000. Se exige una única firma, datos y Launch_RAM final. El hash identifica los bytes extraídos, sin autenticar su origen |
| Classic y Switch | cdc_bt_sdp_hid.log y cdc_switch2_bt_hid.log documentan sesiones de macOS y Switch 2 | Fragmentos SDP y datos de anuncio insuficientes para una sesión. Sin L2CAP, bonding persistente ni HOGP operativo |
| Vibración y energía | cdc_haptics_battery_linkkey.log y cdc_suspend_power.log muestran PWM, reconexión en RAM y STOP | No habilitar por analogía. Se necesitan protecciones, wake y medición local |
| Audio, LED y batería | cdc_i2c_scan.log identifica en bus 1 WM8904 1A, TS3A227E 3B, BQ2742X 55, BQ25601 6B y en bus 2 LP5562 30 | Identificación I2C externa insuficiente para validar enrutado analógico, captura interna o alimentación de otra placa |

[MCUXpresso](https://github.com/nxp-mcuxpresso/mcux-sdk/blob/8a289764d763ad06e0c3a05c885644ed98b970af/devices/MIMXRT1061/MIMXRT1061.h) confirma USB1 402E0000 IRQ 113, GPIO2 401BC000, ADC1 400C4000, LPUART3 4018C000, SAI1 40384000, PWM4 403E8000 y LPI2C1 403F0000 en hexadecimal. El [driver Linux](https://github.com/torvalds/linux/blob/01501348095533e86c662735e2b45e32950f77a6/drivers/hid/hid-google-stadiaff.c) exige el informe 5 con dos valores. Se usó como contrato sin incorporar código GPL. TinyUSB está importado como archivos Git con árbol local a0ccb7eaf2a313fd4de25c0f447262b0ca4eff32 y licencia MIT incluida. No se atribuye al HEAD externo.

## Rutas opcionales

StadiaCast describe un servidor local con audio y micrófono. StadiaRemote describe Windows y el firmware 316382. El receptor de erikb-lab documenta Opus bidireccional sobre ESP32. Ninguno demuestra WLAN nativa de SUF. El resultado actual es C, implementación incompleta. Un selector de arranque validado solo alcanzaría B, firmware alternativo. La política Python no inicia una sesión de red. Falta integrar transporte, vinculación local y autenticación de control y medios. Bluetooth 4.2 no acredita LE Audio. A2DP de salida y HFP/HSP de voz exigirían roles compatibles en el host, gestión simultánea de HID y pruebas de latencia.

stadiatool aporta una referencia de formatos. Los proyectos de flasheo, parches y herramientas externas no se han incorporado ni se ha probado su interoperabilidad. No hay prueba de que una unidad cerrada pueda ejecutar el BIN RAM de SUF. No se han importado herramientas de modificación de fusibles.

## Inventario

| Proyecto | Commit consultado | SPDX informado | Alcance |
|---|---|---|---|
| [4c304af/StadiaToolBox](https://github.com/4c304af/StadiaToolBox) | [e512131c20e82842ef5a6a285b0fe34244ebcfc4](https://github.com/4c304af/StadiaToolBox/tree/e512131c20e82842ef5a6a285b0fe34244ebcfc4) | GPL-3.0 | README recuperado |
| [4c304af/stadia-controller-reverse-engineering](https://github.com/4c304af/stadia-controller-reverse-engineering) | [725cad04a75b5e04e8f24ce497eeeec04c3bccfc](https://github.com/4c304af/stadia-controller-reverse-engineering/tree/725cad04a75b5e04e8f24ce497eeeec04c3bccfc) | — | README recuperado |
| [BjornBrorsson/Stadia_Pico_PS5](https://github.com/BjornBrorsson/Stadia_Pico_PS5) | [d7141ed52893884f1ab6eca7d5f8df775b45f5a1](https://github.com/BjornBrorsson/Stadia_Pico_PS5/tree/d7141ed52893884f1ab6eca7d5f8df775b45f5a1) | MIT | README recuperado |
| [ChristopherKlay/stadiacontroller](https://github.com/ChristopherKlay/stadiacontroller) | [6444b61d36f4f1f540de6e9ba07048e52bd29fb5](https://github.com/ChristopherKlay/stadiacontroller/tree/6444b61d36f4f1f540de6e9ba07048e52bd29fb5) | — | README recuperado |
| [Eiza-1/stadia-pad-companion](https://github.com/Eiza-1/stadia-pad-companion) | [02358b42259eb8b35378c7013fdabefd8e9765fb](https://github.com/Eiza-1/stadia-pad-companion/tree/02358b42259eb8b35378c7013fdabefd8e9765fb) | MIT | README recuperado |
| [Espeer5/Esp32StadiaCon](https://github.com/Espeer5/Esp32StadiaCon) | — | — | Conexión sin confirmar tras reintentos |
| [GaryOderNichts/StadiaController](https://github.com/GaryOderNichts/StadiaController) | [1396830b449eee10e4d4de047c8db75d503f4ba3](https://github.com/GaryOderNichts/StadiaController/tree/1396830b449eee10e4d4de047c8db75d503f4ba3) | MIT | README recuperado |
| [JaimeDelgadoNaya/stadia-controller-research](https://github.com/JaimeDelgadoNaya/stadia-controller-research) | [21c8f68f8da7bdf46e5b383a6af0c83f594fccbd](https://github.com/JaimeDelgadoNaya/stadia-controller-research/tree/21c8f68f8da7bdf46e5b383a6af0c83f594fccbd) | MIT | README recuperado |
| [KetsuMonda/Stadia-CFW-Studio](https://github.com/KetsuMonda/Stadia-CFW-Studio) | [0bdaac62247de1890272397453eda7984687f861](https://github.com/KetsuMonda/Stadia-CFW-Studio/tree/0bdaac62247de1890272397453eda7984687f861) | GPL-3.0 | README recuperado |
| [Lodolala/Stadia-Flasher](https://github.com/Lodolala/Stadia-Flasher) | [2861599d7d7a06ad76e6388976d1eff6571bed5c](https://github.com/Lodolala/Stadia-Flasher/tree/2861599d7d7a06ad76e6388976d1eff6571bed5c) | MIT | README recuperado |
| [Lodolala/Stadia-Xbox-Firmware](https://github.com/Lodolala/Stadia-Xbox-Firmware) | [0236312d80837bf0f3c05c6a09b28eb8e8c7bcfd](https://github.com/Lodolala/Stadia-Xbox-Firmware/tree/0236312d80837bf0f3c05c6a09b28eb8e8c7bcfd) | — | README recuperado |
| [OpenStickCommunity/GP2040-CE](https://github.com/OpenStickCommunity/GP2040-CE) | [7ef600296b9a9f67d4519c19716efacc41ae2bc4](https://github.com/OpenStickCommunity/GP2040-CE/tree/7ef600296b9a9f67d4519c19716efacc41ae2bc4) | MIT | README recuperado |
| [Scalee/stadia-dongle](https://github.com/Scalee/stadia-dongle) | [d92ac6d3e2b7bd07d716940a5e160aa1a215d655](https://github.com/Scalee/stadia-dongle/tree/d92ac6d3e2b7bd07d716940a5e160aa1a215d655) | GPL-3.0 | README recuperado |
| [Scyne/stadiaRawBtFw](https://github.com/Scyne/stadiaRawBtFw) | [00159c23a13fee7595c7574cff8c71246f163383](https://github.com/Scyne/stadiaRawBtFw/tree/00159c23a13fee7595c7574cff8c71246f163383) | — | README recuperado |
| [SerjTargarien/stadiacast-esp32-decky](https://github.com/SerjTargarien/stadiacast-esp32-decky) | — | — | Conexión sin confirmar tras reintentos |
| [StadiaMemories/firmware](https://github.com/StadiaMemories/firmware) | — | — | Conexión sin confirmar tras reintentos |
| [TommyLiu06/Stadia-Xbox-Firmware](https://github.com/TommyLiu06/Stadia-Xbox-Firmware) | [a2f78448eebe2e9d77f4689beacbd38fdfa1fba6](https://github.com/TommyLiu06/Stadia-Xbox-Firmware/tree/a2f78448eebe2e9d77f4689beacbd38fdfa1fba6) | — | README recuperado |
| [VipexMA/Stadia_Controller_Firmware](https://github.com/VipexMA/Stadia_Controller_Firmware) | [5e7b7fb6f0fb79604de4d6de0ca5ba86d03682fb](https://github.com/VipexMA/Stadia_Controller_Firmware/tree/5e7b7fb6f0fb79604de4d6de0ca5ba86d03682fb) | — | Metadatos |
| [YUYEYU1412/Stadia-Xbox-Firmware](https://github.com/YUYEYU1412/Stadia-Xbox-Firmware) | [0f37b6b1243df859fba11dc82b1bd3a069a96854](https://github.com/YUYEYU1412/Stadia-Xbox-Firmware/tree/0f37b6b1243df859fba11dc82b1bd3a069a96854) | — | README recuperado |
| [Zacolgame/stadia-pico-wifi-dongle](https://github.com/Zacolgame/stadia-pico-wifi-dongle) | — | — | Conexión sin confirmar tras reintentos |
| [aisk/WinStadia](https://github.com/aisk/WinStadia) | [d01ffe15bee1323e3853420ede04cd62b581e042](https://github.com/aisk/WinStadia/tree/d01ffe15bee1323e3853420ede04cd62b581e042) | GPL-3.0 | README recuperado |
| [cappsyco/stadia-controller-reconnect](https://github.com/cappsyco/stadia-controller-reconnect) | — | — | Conexión sin confirmar tras reintentos |
| [ccdyx-001/stadia-hub](https://github.com/ccdyx-001/stadia-hub) | [56e148cb2aa256e7fcb9aaed0ab7822156fbd26a](https://github.com/ccdyx-001/stadia-hub/tree/56e148cb2aa256e7fcb9aaed0ab7822156fbd26a) | — | README recuperado |
| [danzig666/stadia-controller-guide](https://github.com/danzig666/stadia-controller-guide) | — | — | Conexión sin confirmar tras reintentos |
| [danzig666/stadia-dongle-esp](https://github.com/danzig666/stadia-dongle-esp) | [d8392de8f838e12cf16c985b9beb8080c7acd970](https://github.com/danzig666/stadia-dongle-esp/tree/d8392de8f838e12cf16c985b9beb8080c7acd970) | GPL-3.0 | README recuperado |
| [dinoyoshi/stadiacast-dongle](https://github.com/dinoyoshi/stadiacast-dongle) | — | — | Conexión sin confirmar tras reintentos |
| [erikb-lab/stadiacast-esp32](https://github.com/erikb-lab/stadiacast-esp32) | [3e2cd8f6877968a5753e27ec452c3c422e026b36](https://github.com/erikb-lab/stadiacast-esp32/tree/3e2cd8f6877968a5753e27ec452c3c422e026b36) | — | README recuperado |
| [gabrielbauman/stadia-firmware](https://github.com/gabrielbauman/stadia-firmware) | — | — | Repositorio sin rama predeterminada |
| [gomezluisj/stadia-controller-re](https://github.com/gomezluisj/stadia-controller-re) | [94a19710032d820ab80d636a974c0f32e98e25d9](https://github.com/gomezluisj/stadia-controller-re/tree/94a19710032d820ab80d636a974c0f32e98e25d9) | MIT | Código contrastado |
| [hathach/tinyusb](https://github.com/hathach/tinyusb) | [1c8e25c758ff5d1402c7cddf540168cc6bffe945](https://github.com/hathach/tinyusb/tree/1c8e25c758ff5d1402c7cddf540168cc6bffe945) | MIT | README recuperado |
| [hazrpg/stadia-flasher](https://github.com/hazrpg/stadia-flasher) | [2ae4d259a2b59f8b618fc82355847c99d7363a4c](https://github.com/hazrpg/stadia-flasher/tree/2ae4d259a2b59f8b618fc82355847c99d7363a4c) | — | README recuperado |
| [iamlotp/stadia-controller-bridge](https://github.com/iamlotp/stadia-controller-bridge) | [681d82544d7a890c067ac4499b91c264c1976945](https://github.com/iamlotp/stadia-controller-bridge/tree/681d82544d7a890c067ac4499b91c264c1976945) | NOASSERTION | README recuperado |
| [imcmurray/stadiaController](https://github.com/imcmurray/stadiaController) | [60596fe02c336080b07a108b9c1c11588acf7ed2](https://github.com/imcmurray/stadiaController/tree/60596fe02c336080b07a108b9c1c11588acf7ed2) | MIT | Metadatos |
| [jazz-zzzz/stadia-dongle-esp](https://github.com/jazz-zzzz/stadia-dongle-esp) | [26be03ae68f5c1c2f75f8f24d4f2d5bd9b1ebf6e](https://github.com/jazz-zzzz/stadia-dongle-esp/tree/26be03ae68f5c1c2f75f8f24d4f2d5bd9b1ebf6e) | GPL-3.0 | README recuperado |
| [jfedor2/blue-wire-bridge](https://github.com/jfedor2/blue-wire-bridge) | [a684b7c4ac95e726d53a349e87f36d29f42429cc](https://github.com/jfedor2/blue-wire-bridge/tree/a684b7c4ac95e726d53a349e87f36d29f42429cc) | MIT | README recuperado |
| [jfedor2/portable-gamepad-firmware](https://github.com/jfedor2/portable-gamepad-firmware) | [9526b674703f40a6e7651a2a0581ee51862ac990](https://github.com/jfedor2/portable-gamepad-firmware/tree/9526b674703f40a6e7651a2a0581ee51862ac990) | MIT | README recuperado |
| [jkfran/stadiacast](https://github.com/jkfran/stadiacast) | [8bca563f90cd72161b38940e329474ed4eceba7c](https://github.com/jkfran/stadiacast/tree/8bca563f90cd72161b38940e329474ed4eceba7c) | MIT | README recuperado |
| [joypad-ai/joypad-os](https://github.com/joypad-ai/joypad-os) | [e9e5c87aec2fcd318524013426d11a3a757ec3e4](https://github.com/joypad-ai/joypad-os/tree/e9e5c87aec2fcd318524013426d11a3a757ec3e4) | Apache-2.0 | README recuperado |
| [kleinerluki/stadia-xbox-v4-mod](https://github.com/kleinerluki/stadia-xbox-v4-mod) | [349487269329c929a63a19ae023c8a79ff5301d7](https://github.com/kleinerluki/stadia-xbox-v4-mod/tree/349487269329c929a63a19ae023c8a79ff5301d7) | MIT | README recuperado |
| [larsenglund/stadia-s3-bridge](https://github.com/larsenglund/stadia-s3-bridge) | [cc5796b3032f7c895e31d9ef95486fbc76a291fa](https://github.com/larsenglund/stadia-s3-bridge/tree/cc5796b3032f7c895e31d9ef95486fbc76a291fa) | MIT | README recuperado |
| [linlinvae/pico2w-receiver](https://github.com/linlinvae/pico2w-receiver) | — | — | Conexión sin confirmar tras reintentos |
| [luannanxian/stadia-v23-recovered](https://github.com/luannanxian/stadia-v23-recovered) | [2e5bc4c2010484c6ca3cb490261141413304ff37](https://github.com/luannanxian/stadia-v23-recovered/tree/2e5bc4c2010484c6ca3cb490261141413304ff37) | — | README recuperado |
| [luigimannoni/stadia-controller-flasher](https://github.com/luigimannoni/stadia-controller-flasher) | [b39ef32f1b87f8f6fc7e0f3c5839bf69c5ec649e](https://github.com/luigimannoni/stadia-controller-flasher/tree/b39ef32f1b87f8f6fc7e0f3c5839bf69c5ec649e) | — | README recuperado |
| [merlinschumacher/Stadia-Controller-Bluetooth-Firmware-Bin](https://github.com/merlinschumacher/Stadia-Controller-Bluetooth-Firmware-Bin) | — | — | Conexión sin confirmar tras reintentos |
| [minysito/StadiaLink](https://github.com/minysito/StadiaLink) | [da37dfd2739223aeab4131a8bb77e8640400bbf1](https://github.com/minysito/StadiaLink/tree/da37dfd2739223aeab4131a8bb77e8640400bbf1) | GPL-3.0 | README recuperado |
| [mroberts19vibe/stadia-BT-windows](https://github.com/mroberts19vibe/stadia-BT-windows) | — | — | Conexión sin confirmar tras reintentos |
| [nihong2077/stadia-hab-unlock](https://github.com/nihong2077/stadia-hab-unlock) | [6ebea7f0b89380752510e20ad773c0a3c3b6deb1](https://github.com/nihong2077/stadia-hab-unlock/tree/6ebea7f0b89380752510e20ad773c0a3c3b6deb1) | GPL-3.0 | README recuperado |
| [nileshchakraborty/stadia-bluetooth-vibration](https://github.com/nileshchakraborty/stadia-bluetooth-vibration) | — | — | Conexión sin confirmar tras reintentos |
| [nobodon1956/StadiaRemote](https://github.com/nobodon1956/StadiaRemote) | [962308a7ca48301ae52978b6501dd34dea1577b3](https://github.com/nobodon1956/StadiaRemote/tree/962308a7ca48301ae52978b6501dd34dea1577b3) | MIT | README recuperado |
| [nxp-mcuxpresso/mcux-sdk](https://github.com/nxp-mcuxpresso/mcux-sdk) | [8a289764d763ad06e0c3a05c885644ed98b970af](https://github.com/nxp-mcuxpresso/mcux-sdk/tree/8a289764d763ad06e0c3a05c885644ed98b970af) | NOASSERTION | Código contrastado |
| [offvault/Stadia-X](https://github.com/offvault/Stadia-X) | [be78c916383cdccb28d6095ad1779886d14f3211](https://github.com/offvault/Stadia-X/tree/be78c916383cdccb28d6095ad1779886d14f3211) | NOASSERTION | README recuperado |
| [preciziei/stadia-dongle-esp-atoms3u](https://github.com/preciziei/stadia-dongle-esp-atoms3u) | [e6232d11f6db6e3bc1e9700244fe11200d9fadf4](https://github.com/preciziei/stadia-dongle-esp-atoms3u/tree/e6232d11f6db6e3bc1e9700244fe11200d9fadf4) | GPL-3.0 | README recuperado |
| [r3pwn/stadia-controller-flasher](https://github.com/r3pwn/stadia-controller-flasher) | — | — | Conexión sin confirmar tras reintentos |
| [ricardoquesada/bluepad32](https://github.com/ricardoquesada/bluepad32) | [d49ff7afb30ea29317d913b1fdea4434515cfe6e](https://github.com/ricardoquesada/bluepad32/tree/d49ff7afb30ea29317d913b1fdea4434515cfe6e) | NOASSERTION | README recuperado |
| [ricky8k/Stadia-Controller-Firmware](https://github.com/ricky8k/Stadia-Controller-Firmware) | — | — | Conexión sin confirmar tras reintentos |
| [rinkehorb/stadia-rate-firmware](https://github.com/rinkehorb/stadia-rate-firmware) | [59ee96842eeb34491fbe2d14f5205f8c70cf6441](https://github.com/rinkehorb/stadia-rate-firmware/tree/59ee96842eeb34491fbe2d14f5205f8c70cf6441) | NOASSERTION | README recuperado |
| [szninjacat/StadiaLink-Rev](https://github.com/szninjacat/StadiaLink-Rev) | [e492b446a180aeb296b57e6142de7495d4d62e6f](https://github.com/szninjacat/StadiaLink-Rev/tree/e492b446a180aeb296b57e6142de7495d4d62e6f) | GPL-3.0 | README recuperado |
| [tchebb/nxp-sdp-overrun](https://github.com/tchebb/nxp-sdp-overrun) | — | — | GitHub no resolvió el nombre |
| [tentacle-pro/stadia_wave](https://github.com/tentacle-pro/stadia_wave) | — | — | Conexión sin confirmar tras reintentos |
| [torvalds/linux](https://github.com/torvalds/linux) | [01501348095533e86c662735e2b45e32950f77a6](https://github.com/torvalds/linux/tree/01501348095533e86c662735e2b45e32950f77a6) | NOASSERTION | Código contrastado |
| [vlT-vl/stadia-unlock](https://github.com/vlT-vl/stadia-unlock) | — | — | Conexión sin confirmar tras reintentos |
| [vouiren/StadiaFW](https://github.com/vouiren/StadiaFW) | — | — | Conexión sin confirmar tras reintentos |
| [wxl0055/stadia-fuse-tool](https://github.com/wxl0055/stadia-fuse-tool) | [b85b428b8e8c175f493c4395e257a1e4d2b10d6f](https://github.com/wxl0055/stadia-fuse-tool/tree/b85b428b8e8c175f493c4395e257a1e4d2b10d6f) | GPL-3.0 | README recuperado |
| [wxl0055/stadia-xbox-controller-firmware](https://github.com/wxl0055/stadia-xbox-controller-firmware) | [8730b7604da0ca3e2822189e3e5f4c11dbbd3a05](https://github.com/wxl0055/stadia-xbox-controller-firmware/tree/8730b7604da0ca3e2822189e3e5f4c11dbbd3a05) | NOASSERTION | README recuperado |
| [wxl0055/stadia-xbox-flasher](https://github.com/wxl0055/stadia-xbox-flasher) | [fad5982c222c91546d076383ff71f107a04e2dd5](https://github.com/wxl0055/stadia-xbox-flasher/tree/fad5982c222c91546d076383ff71f107a04e2dd5) | NOASSERTION | README recuperado |

## Ramas y propuestas detectadas en la consulta

- ChristopherKlay/stadiacontroller · Forks ryan-buttery/stadiacontroller, edvernst/stadiacontroller
- Eiza-1/stadia-pad-companion · Ramas build, feat/gemini-overlay
- GaryOderNichts/StadiaController · Forks lewy20041/StadiaController, privatecoder/StadiaController
- JaimeDelgadoNaya/stadia-controller-research · Ramas ci/verify-oem-on-main-42, integration/research-workstreams-oct2026, research/bootloader-update-transaction-phase86 · PR Phases 91–108: Stadia XUSB C firmware, ARM RAM diagnostic and secure-boot research, Stadia fases 91–104: BootROM RT1060 HAB 4.3.7 verificado y límites RT1061
- Lodolala/Stadia-Flasher · Forks aaron2024S/Stadia-Flasher
- OpenStickCommunity/GP2040-CE · Ramas 2026-Update-OpenCore0WASD-Config, 20240115-Haute42-update, 20240117_xboxone_shutoff_fix · PR Add Bluetooth support for Pico W (Nintendo Switch & Generic HID), Allow Xinput and USBHID to have individually unique PID and VID · Forks jay800517/GP2040-CE, SavantEnvs/GP2040-CE
- Scalee/stadia-dongle · Forks danzig666/stadia-dongle-esp, huzhekun/stadia-dongle-passthrough
- Scyne/stadiaRawBtFw · Forks Skylled/stadiaRawBtFw, ChrisBoardoo/stadiaRawBtFw
- TommyLiu06/Stadia-Xbox-Firmware · Forks Lodolala/Stadia-Xbox-Firmware, YUYEYU1412/Stadia-Xbox-Firmware
- aisk/WinStadia · Forks huzhekun/WinStadia-passthrough, kutear/WinStadia
- danzig666/stadia-dongle-esp · PR Fix rumble motors sticking on when updates arrive rapidly · Forks jazz-zzzz/stadia-dongle-esp, preciziei/stadia-dongle-esp-atoms3u
- erikb-lab/stadiacast-esp32 · Ramas audio · PR Update concurrency settings in workflow file, Fix Stadia HID co-op on Linux (one HID interface per player) · Forks rengglian/stadiacast-esp32, SerjTargarien/stadiacast-esp32
- hathach/tinyusb · Ramas agent/fix-dwc2-host-fifo-allocation, audit-0.21.0-fixes, audit-0.21.0-low · PR Initial CH32H41X support, Clean up PVS-Studio static-analysis findings for raspberry_pi_pico · Forks Pius101/tinyusb, Kovojunior/tinyusb
- hazrpg/stadia-flasher · Forks concr/stadia-flasher, ak47king/stadia-flasher
- jazz-zzzz/stadia-dongle-esp · Ramas codex/usb-webhid-config · Forks jwcloverain/stadia-dongle-esp, xuzhenpeng007-lang/stadia-dongle-esp
- jfedor2/portable-gamepad-firmware · Ramas dev, workflow-matrix · Forks WumingMingAi/portable-gamepad-firmware, HSN1730/portable-gamepad-firmware
- jkfran/stadiacast · Ramas dependabot/github_actions/actions/checkout-7 · Forks marciocesar/stadiacast, nobodon1956/stadiacast
- joypad-ai/joypad-os · Ramas RobertDaleSmith/joypad-steam-hal, add-wiimote-psx-ps2kbd, backup/local-main-wip-2026-07-17 · PR WIP USBD multi-pad, fix(bt): bind NSO retro pads (SNES/NES/N64/Genesis) to the Switch driver · Forks steffa98/joypad-os, thiagoimplante/joypad-os
- luigimannoni/stadia-controller-flasher · Ramas 0.x, feature/6_react-framework, task/deobfuscate · Forks jiaw-Zh/stadia-controller-flasher, neworion/stadia-controller-flasher
- minysito/StadiaLink · Ramas feat/installer-language-picker, feat/system-language-obs-overlay, fix/windows-24h2-bluetooth-rumble · Forks butten42/StadiaLink, stefanocutelle/StadiaLink
- nobodon1956/StadiaRemote · Forks michix10/StadiaRemote4, cualquiercosa327/StadiaRemote
- nxp-mcuxpresso/mcux-sdk · Ramas feature/aarch64_support, feature/add-device-MCIMX6X-and-MCIMX7D-and-related-imx-drivers, feature/add-device-MKE1xF16-MKV5xF14 · PR Kconfig: Create Kconfig framework for mcux-sdk, Add device MCIMX6X and MCIMX7D and related i.mx drivers · Forks Melody365/legacy-mcux-sdk, muhdsharif/legacy-mcux-sdk
- offvault/Stadia-X · Forks jkid92/Stadia-XYZ, chrissfoot/Stadia-X
- ricardoquesada/bluepad32 · Ramas develop · PR Skip redundant SDP HID query when descriptor is already available, fix(ble): guard hids_cid, handle stale HOGP connections, scan idempotency · Forks bajnait8-dot/bluepad32, mrzhuyuanheng/bluepad32
- rinkehorb/stadia-rate-firmware · Ramas dz-c-flash-table-ref
- szninjacat/StadiaLink-Rev · Forks tartan01/StadiaLink-Rev, reuben3ym/StadiaLink-Rev
- torvalds/linux · Ramas review/wait-tail-only · Forks velosystem/linux, timothycareyevans/linux
- wxl0055/stadia-fuse-tool · Forks danzig666/stadia-fuse-tool-en
