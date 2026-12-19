# Pruebas de Integración de Audio (`AUDIO_INTEGRATION_TESTS.md`)

> **Alcance de verificación:** Suite simulada determinista en [`tests/firmware/test_audio_integration.c`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/tests/firmware/test_audio_integration.c) compilada con `cc -std=c11 -Wall -Wextra -Werror -DSUF_HOST_TEST=1 -fsanitize=address,undefined -fno-sanitize-recover=all`. No valida hardware real (`installation_allowed=false`, `hardware_certified=false`).

---

## 1. Salida observada bajo ASan / UBSan (`make -C firmware audit-test`)

```text
build/test_audio_integration
PASS: 14/14 audio integration tests | sizeof(suf_sai_edma_t)=672 | sizeof(suf_audio_runtime_t)=2400
```

También se verificó el flujo conjunto USB HID + Audio + BLE/Classic + 10,000 ticks cooperativos en `tests/firmware/test_runtime_integration.c` (`Scenario D`, `Scenario G` y `Soak`).

---

## 2. Catálogo de los 14 escenarios de señal y fallo (`test_01` .. `test_14`)

| # | Función de prueba | Qué valida exactamente | Resultados y valores verificados |
|---|---|---|---|
| **1** | `test_01_unverified_safety_gate` | Barrera de seguridad con `hw_verified = false`. | `rt_state == SUF_AUDIO_STATE_DISABLED_UNVERIFIED`, `mic_muted == true`, `!usb_uac_enabled`, rechazo de `poll`, `set_alt`, `set_mic_muted(false)`, `sai_edma_start`, `usb_out == 0`, `usb_in == 0`, y `0` llamadas I2C/DMA. |
| **2** | `test_02_deterministic_pattern_roundtrip` | Ida y vuelta PCM determinista estéreo TX (`48` frames, `192 B`) + mono RX (`48` frames, `96 B`). | Coincidencia bit a bit en `last_tx` y `in_pkt`; `completed_tx_frames` avanza únicamente en `on_dma_tx_done` (`0 -> 48`), nunca al enviar (`submit`); `cache_cleans == 1`, `cache_invalidations == 1`. |
| **3** | `test_03_sine_1khz` | Onda senoidal de `1 kHz` (`48` muestras/período a `48 kHz`). | Valores pico exactos `wave[0]=0`, `wave[12]=20000`, `wave[24]=0`, `wave[36]=-20000`; verificación bit a bit en salida TX (`L=+s, R=-s`) y entrada RX (`96 B`). |
| **4** | `test_04_dirac_impulse` | Propagación de impulso de Dirac estéreo. | `L[0] = +32767`, `R[17] = -32767` y exactamente `0` en el resto de muestras de `last_tx`. |
| **5** | `test_05_ramp_waveform` | Rampa completa de rango `int16_t` (`-32768 .. +32767`). | `ramp[0].left == -32768`, `ramp[47].left == 32767` y rampa inversa en canal derecho transmitidas sin distorsión ni truncamiento. |
| **6** | `test_06_underrun_silence_vs_unauth_zero_bytes` | Comportamiento asimétrico entre *underrun* de reproducción y captura no autorizada. | En reproducción vacía: `underrun_events == 1`, `playback_missing == 48` y relleno de `0` en los `96` `int16_t` DMA TX. En captura sin autorización: `usb_in == 0` y buffer del llamador (`0xA5`) intacto (cero fabricación de silencio). |
| **7** | `test_07_stereo_lr_separation` | Separación de canales estéreo L/R. | `L = +10000`, `R = -10000` preservados en `last_tx[2*i]` y `last_tx[2*i+1]` sin diafonía. |
| **8** | `test_08_consent_gate_all_four_conditions` | Compuerta de consentimiento de micrófono en sus 4 condiciones. | Rechaza `set_mic_muted(false)` y devuelve `0 B` en `usb_in` sin jack, con jack de 3 polos (`PLAYBACK_READY`) y con jack de 4 polos sin `capture_alt=1`. Con las 4 condiciones activas pasa a `CAPTURE_AUTHORIZED`, arma los 2 slots ping-pong (`submit_rx_calls == 2`), re-arma tras `on_dma_rx_done` (`3`) y emite `96 B`. |
| **9** | `test_09_saturation_clamping` | Saturación en extremos `INT16_MAX` / `INT16_MIN`. | Alternancia `INT16_MAX`/`INT16_MIN` entre canales preservada sin desbordamiento de signo. |
| **10** | `test_10_unplug_mid_capture_and_stale_rx` | Desconexión en vivo del jack durante captura y descarte por token DMA RX obsoleto. | Al retirar el jack: `jack_changed_pending == true`, estado `IDLE_NO_JACK`, `!user_capture_consent`, `mic_muted == true`, `pcm.capture_count == 0`, `!dma.rx_running`. La finalización tardía del slot 1 es descartada (`stale_rx_discarded == 1`) sin incrementar `completed_rx_frames`. Además verifica rechazo de `token == 0` y descarte/puesta a cero por discordancia directa de token (`42` vs `43`). |
| **11** | `test_11_volume_and_mute_control` | Control de volumen (`0..63`) y mute de auriculares `WM8904`. | `set_volume(100)` satura a `63`; `step_volume(-32)` -> `31`; `step_volume(-100)` -> `0` (salida DMA `0`). A volumen `32`, escala a `(20000 * 32) / 63`. `suf_wm8904_set_hp_mute(true)` fuerza salida `0`. |
| **12** | `test_12_adaptive_48_49_packets` | Paquetes adaptativos de `48` vs `49` frames bajo deriva de reloj USB. | `usb_out` acepta `192 B` (`48` frames) y `196 B` (`49` frames), rechaza `200 B` (`50` frames). Con captura acelerada (`+6250 ppm`, `128*48 + 38` frames en `128` SOF), `usb_in` alterna emisiones de `96 B` (`48` frames) y `98 B` (`49` frames). |
| **13** | `test_13_overrun_accounting` | Contabilidad de *overrun* en anillos de reproducción y captura (`SUF_PCM_CAPACITY = 256`). | Reproducción: 5 paquetes de `48` frames (`240`) aceptados; el 6.º es rechazado (`0 B`) con `playback_dropped == 48`. Captura: 6 bloques de `48` (`288`) en anillo de `256` -> `capture_dropped == 32`. |
| **14** | `test_14_recovery_drift_feedback_and_i2c_fault` | Recuperación de pérdida USB, convergencia de feedback `±500 ppm` y aislamiento de fallo I2C. | Tras underrun (`underrun_events == 1`), el siguiente paquete `usb_out` recupera muestras `±4321` sin nuevos underruns; `usb_disconnect` limpia `alt`, `feedback` y `mic_muted`. Invariante DMA: enviar sin completar mantiene `playback_clock.valid == false`. Con **+500 ppm** (`6147` frames / `128` SOF): `Q16.16 = 0x00300600`, `UAC2 = 0x00300600`, `UAC1 = 0x000C0180`. Con **-500 ppm** (`6141` frames / `128` SOF): `Q16.16 = 0x002FFA00`, `UAC2 = 0x002FFA00`, `UAC1 = 0x000BFE80`. Fallo de probe `WM8904` en init fija `SUF_AUDIO_STATE_FAULT`, `fault_count == 1`, `mic_muted == true`, `!usb_uac_enabled` y `0` inicios DMA. |
