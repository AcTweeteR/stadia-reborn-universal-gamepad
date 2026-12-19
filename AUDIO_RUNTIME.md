# Arquitectura del Runtime de Audio USB UAC2 y SAI/eDMA (`v0.3.0-alpha`)

> **Estado de seguridad física:** `audio_hw_verified=false` · `usb_audio_enable=0` · `mic_default_muted=1` · `CFG_TUD_AUDIO=0` en compilaciones `default` y `minimal`. No existe validación en placa física (`installation_allowed=false`).

---

## 1. Cadena completa de reproducción y captura

En las compilaciones de integración (`-DSUF_BUILD_INTEGRATION=1` sin `SUF_BUILD_MINIMAL_USB`), la ruta completa de audio bidireccional Full-Speed a **48 kHz / 16 bits S16LE** (estéreo OUT, mono IN) conecta USB UAC2 con el códec `WM8904` y el detector `TS3A227E`:

```text
Host USB ◄─► TinyUSB UAC2 (audio_device.c)
                  │  EP 0x02 ISO OUT (196 B max, 48/49 frames estéreo)
                  │  EP 0x82 ISO FB  (4 B explícito Q16.16 LE32)
                  │  EP 0x87 ISO IN  (98 B max, 48/49 frames mono; ERR050101)
                  ▼
            usb_audio.c  (callbacks tud_audio_*, SOF 11-bit -> 32-bit, Feature Units)
                  │
                  ▼
          audio_runtime.c (máquina de estados, consentimiento 4 condiciones, volumen 0..63)
             ├──► uac_bridge.c  ◄──► pcm_stream.c (anillos 256 frames, sin DMA directo)
             │      (tokens monotónicos, medición SOF/frames cada 128..256 SOF)
             └──► sai_edma.c    ◄──► hal_rt1061.c (SAI1 + DMAMUX + eDMA, ping-pong 48 frames)
                    │  g_sai_dma_buffers (576 B, 32 B aligned en .ocram_dma @ 0x20200060; suf_sai_edma_t = 48 B ARM)
                    ▼
          LPI2C1: WM8904 (0x1A) + TS3A227E (0x3B, debounce 50 ms)
```

---

## 2. Compuerta de consentimiento de micrófono (4 condiciones) y bloqueo de *unmute* desde host

La captura por micrófono permanece físicamente silenciada e inactiva hasta cumplirse **simultáneamente las 4 condiciones** verificadas en [`capture_authorized_now`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/firmware/audio/audio_runtime.c#L68-L76) y [`suf_audio_runtime_set_mic_muted`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/firmware/audio/audio_runtime.c#L167-L206):

1. **`hw_verified == true`** (y sin estado `SUF_AUDIO_STATE_FAULT` ni `dma.fault`).
2. **Jack de 4 polos detectado:** `TS3A227E` estable en `SUF_JACK_HEADSET_4POLE` tras debounce de `50 ms` (`SUF_JACK_DEBOUNCE_MS`). Un jack desconectado o de 3 polos (`SUF_JACK_HEADPHONES_3POLE`) bloquea la autorización.
3. **Interfaz USB de captura activa y token válido:** el host debe haber seleccionado `Alternate Setting 1` en `SUF_ITF_AUDIO_MIC` (`uac.capture_alt == true`) y existir un `capture_token != 0`.
4. **Consentimiento local explícito del usuario:** `user_capture_consent == true` y `mgr.state.mic_muted == false` (activados únicamente por acción local, p. ej. botón *Assistant* en `runtime.c:71`).

### Bloqueo de desmuting desde el host USB (`usb_audio.c:333-342`)
- Cuando el host envía `SET_CUR` `AUDIO_FU_CTRL_MUTE` sobre `SUF_AUDIO_MIC_FU_ID`:
  - Si `pBuff[0] != 0` (silenciar), sí invoca `suf_audio_runtime_set_mic_muted(g_audio_rt, true)` y revoca la captura.
  - Si `pBuff[0] == 0` (**quitar silencio desde el host**), el firmware **nunca concede consentimiento local ni desmuta el micrófono**; devuelve `true` al control transfer para cumplir USB sin alterar el hardware, y cualquier petición `GET_CUR` posterior sigue reportando el estado real del hardware (`g_audio_rt->mgr.state.mic_muted`).

---

## 3. Descarte de tokens DMA RX obsoletos (*stale token discard*)

Para impedir que bloques de audio capturados antes de una desconexión de jack, un mute o un cambio de `Alt Setting` se filtren tras revocar la captura:

1. `uac_bridge.c` mantiene un `capture_token` monotónico de 32 bits (reservando `0` y fallando cerrado si alcanzara `UINT32_MAX`). Cada llamada a `revoke_capture()` (desconexión USB, `set_alt` de captura, cambio de jack en `poll()`, o `set_mic_muted(true)`) desactiva `pcm.capture_enabled`, purga y pone a cero el anillo de captura (`purge_capture`), e incrementa `capture_token`.
2. Al autorizar captura (`suf_audio_runtime_set_mic_muted(rt, false)`), se detiene primero RX, se obtiene el nuevo token y se arman los dos slots ping-pong (`suf_sai_edma_submit_rx`) etiquetados con `dma.rx_token[0..1] = token`.
3. En [`suf_sai_edma_on_rx_done`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/firmware/hardware/sai_edma.c#L127-L162), tras invalidar la línea D-cache, si `!was_busy || token == 0u || token != active_token`, el controlador **pone a cero `rx_buf[buf_idx]`, incrementa `stale_rx_discarded` y retorna `0`** sin incrementar `completed_rx_frames` ni enviar muestras al anillo PCM.

---

## 4. Evaluación UAC1 (`10.14`) vs UAC2 (`16.16`), nota TinyUSB 0.17.0 y `ERR050101`

### 4.1 UAC2 (`Q16.16`) sobre TinyUSB 0.17.0 vs UAC1 (`Q10.14`)
- **Clase implementada en USB (`usb_audio.c`):** TinyUSB 0.17.0 (`third_party/tinyusb/src/class/audio/audio_device.c`) implementa **UAC2** (`TUD_AUDIO_DESC_STD_AC` con `bInterfaceProtocol = 0x20`, `bcdADC = 0x0200`, entidades Clock Source `SUF_AUDIO_CLK_ID`, Input/Output Terminals y Feature Units para altavoz y micrófono en `241 B` exactos verificados por `_Static_assert`).
- **Feedback asíncrono:** `uac_bridge.c` calcula el ratio real `frames_completados_DMA / elapsed_SOF` en ventanas de `128..256` SOF mediante `suf_pcm_feedback_fs()` en formato **Q16.16** (`4 B` LE32 para UAC2) y también dispone de conversión a **Q10.14** (`3 B` LE24: `(rate + 2u) >> 2u` para UAC1) en `suf_uac_feedback()`. En `usb_audio.c`, se configura `CFG_TUD_AUDIO_ENABLE_FEEDBACK_FORMAT_CORRECTION = 0` y `AUDIO_FEEDBACK_METHOD_DISABLED`, inyectando directamente el valor `Q16.16` en cada `SOF` mediante `tud_audio_n_fb_set(0u, g_audio_rt->last_feedback_q16)`.
- **Nota sobre bug upstream en TinyUSB 0.17.0 (`audio_device.c:2673`):** en [`third_party/tinyusb/src/class/audio/audio_device.c:2673`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/third_party/tinyusb/src/class/audio/audio_device.c#L2660-L2683), la función `audiod_verify_itf_exists()` compara `((tusb_desc_interface_t const *)_audiod_fct[i].p_desc)->bInterfaceNumber == itf` en lugar de usar `p_desc`. Dado que `_audiod_fct[i].p_desc` apunta al IAD inicial (donde el byte 2 es `bFirstInterface = SUF_ITF_AUDIO_CTRL = 2`), la comprobación solo coincide con la interfaz `2` y fallaría para otras interfaces si el compilador/ruta dependiera de esa función; conviene tenerlo presente en pruebas reales con host USB sobre silicio.

### 4.2 Workaround de errata NXP RT1061 `ERR050101`
- Definido en [`firmware/usb/tusb_config.h:62-65`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/firmware/usb/tusb_config.h#L62-L65) y [`usb_audio.c:64-80`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/firmware/usb/usb_audio.c#L64-L80):
  - **`EP 0x02` OUT:** Streaming isócrono de reproducción (48 kHz estéreo, máx. `196 B`).
  - **`EP 0x82` IN:** Feedback explícito de reproducción (`4 B` UAC2 Q16.16).
  - **`EP 0x87` IN:** Streaming isócrono de captura de micrófono (48 kHz mono, máx. `98 B`), desplazado al endpoint alto `0x87` para evitar colisión/errata en los endpoints bajos del controlador USB OTG1 del RT1061.

---

## 5. Compilación condicional segura (`default` vs `integ`)

- En las variantes **`default`** (`suf-ram`, `suf-xip`) y **`minimal`** (`suf-ram-minimal`, `suf-xip-minimal`), [`tusb_config.h:37-55`](file:///Users/alberto/Documents/AI-Projects/Stadia-controller/firmware/usb/tusb_config.h#L37-L55) fija **`CFG_TUD_AUDIO = 0`**:
  - `audio_device.c` queda sin símbolos enlazados (`not_linked` en el informe ARM).
  - `usb_audio.c` compila únicamente stubs vacíos (`suf_usb_audio_append_uac2_desc` retorna `off` sin añadir interfaces).
  - `hal_rt1061.c` deja `.sai_ops = NULL`.
- Únicamente en las variantes **`integ`** (`suf-ram-integ`, `suf-xip-integ`, con `-DSUF_BUILD_INTEGRATION=1`) se habilita **`CFG_TUD_AUDIO = 1`** y se enlaza `audio_device.c` completo, manteniendo aun así `audio_hw_verified = false` y `usb_audio_enable = 0` hasta realizar el bring-up físico controlado.
