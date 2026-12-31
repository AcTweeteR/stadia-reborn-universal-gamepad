# Security Policy / Política de Seguridad (`SECURITY.md`)

🌐 **Languages / Idiomas:** **[🇬🇧 English](#english)** · **[🇪🇸 Español](#español)**

---

<a id="english"></a>

## 🇬🇧 Security Policy

User hardware electrical safety, factory NOR flash partition integrity (`FCB`, `BEE Region 1`, `Factory KVS`), and network/privacy isolation across host tooling (`SUF Studio`, `suf-cli`, `pad_bridge.py`, `suf_wifi_guard.py`) are first-class priorities in **Stadia Universal Firmware (SUF)**.

### Active Safeguards in `0.5.0-alpha`

1. **Fail-closed physical hardware protection:** `installation_allowed` remains `false` across release manifests, `suf-cli`, and `SUF Studio` until staged physical validation ([HARDWARE_SAFETY.md](HARDWARE_SAFETY.md)) is completed.
2. **Audio & microphone privacy:** the microphone boots muted by default in both firmware (`audio_runtime.c`) and network policies (`--no-capture` in `suf_wifi_guard.py`), and macOS audio diagnostic tools never open voice capture streams.
3. **Loopback isolation in `SUF Studio`:** the local server refuses non-loopback binds (`127.0.0.1` only), enforces `Content-Security-Policy: default-src 'self'`, and requires the `X-SUF-Studio` anti-CSRF header alongside `Origin`/`Host`/`Sec-Fetch-Site` validation.

See **[SECURITY_AUDIT.md](SECURITY_AUDIT.md)** for the detailed technical audit.

### Reporting a Vulnerability or Hardware Safety Issue

If you discover:
- A bug that could permit out-of-bounds writes into protected NOR flash regions or damage `i.MX RT1061` peripherals.
- A remote execution, CSRF, network exposure, or sensitive data leak (full serial numbers, Bluetooth keys, audio) in `SUF Studio` or `tools/`.
- Any tracked file that violates our licensing or non-redistribution policy ([NOTICE.md](NOTICE.md)).

Please use GitHub's **[Private Vulnerability Reporting / Security Advisories](https://github.com/AcTweeteR/stadia-reborn-universal-gamepad/security/advisories/new)** on this repository (or open an Issue without active exploit payloads or proprietary dumps for general defensive hardening) so we can verify and publish a fix promptly.

---

<a id="español"></a>

## 🇪🇸 Política de Seguridad

La seguridad eléctrica del hardware del usuario, la integridad de las particiones críticas de fábrica de la memoria NOR (`FCB`, `BEE Region 1`, `Factory KVS`) y el aislamiento de red/privacidad en las herramientas de host (`SUF Studio`, `suf-cli`, `pad_bridge.py`, `suf_wifi_guard.py`) son prioridades de primer nivel en **Stadia Universal Firmware (SUF)**.

### Garantías y Barreras Activas en `0.5.0-alpha`

1. **Protección física *fail-closed*:** `installation_allowed` permanece en `false` en manifiestos, `suf-cli` y `SUF Studio` mientras no se complete la validación física escalonada ([HARDWARE_SAFETY.md](HARDWARE_SAFETY.md)).
2. **Privacidad de audio y micrófono:** el micrófono arranca silenciado por defecto tanto en firmware (`audio_runtime.c`) como en políticas de red (`--no-capture` en `suf_wifi_guard.py`), y las herramientas de diagnóstico de macOS no abren flujos de captura de voz.
3. **Aislamiento Loopback en `SUF Studio`:** el servidor local rechaza enlaces fuera de `127.0.0.1`/loopback, aplica `Content-Security-Policy: default-src 'self'` y exige cabecera anti-CSRF `X-SUF-Studio` y validación de `Origin`/`Host`/`Sec-Fetch-Site`.

Consulta la auditoría técnica detallada en **[SECURITY_AUDIT.md](SECURITY_AUDIT.md)**.

### Cómo Reportar una Vulnerabilidad o Riesgo de Hardware

Si descubres:
- Un fallo que pudiera permitir escrituras fuera de rango sobre regiones protegidas de flash NOR o dañar periféricos del `i.MX RT1061`.
- Una vulnerabilidad de ejecución remota, CSRF, exposición de red o fuga de datos sensibles (seriales completos, claves Bluetooth, audio) en `SUF Studio` o `tools/`.
- Un archivo rastreado que vulnere la política de licencias o no redistribución ([NOTICE.md](NOTICE.md)).

Por favor, utiliza la función **[Private Vulnerability Reporting / Security Advisories](https://github.com/AcTweeteR/stadia-reborn-universal-gamepad/security/advisories/new)** del repositorio en GitHub (o abre un Issue sin incluir exploits activos ni volcados propietarios si se trata de un endurecimiento defensivo general) para que podamos corregirlo y publicar un parche verificado con rapidez.
