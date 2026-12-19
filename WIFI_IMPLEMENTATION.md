# Wi-Fi

A, radio nativa en SUF, permanece NOT_IMPLEMENTED. Depende de identificar interfaces de placa, inicializar WLAN, disponer de firmware autorizado para ella e integrar una pila y autenticación.

B, firmware original Gotham más receptor, tiene evidencias de terceros. StadiaCast documenta Windows, macOS Apple Silicon y Linux, soporte de varios mandos y audio de auriculares a partir de ota.282115. StadiaRemote describe otra build, 316382, sin equivalencia demostrada. La política local de SUF controla alcance y privacidad desde audit1. Aún no forma una sesión Wi-Fi. La sustitución de servicios protegidos en el OEM mediante evasión de las verificaciones de confianza queda fuera de esta integración. El modo Slot B sigue desactivado.

C, receptor externo, sigue como alternativa cuando exista un protocolo autorizado de conexión. El proyecto ESP32 documenta salida y entrada Opus, con licencia de código no confirmada en la revisión anterior. No se incorporó el código ni sus materiales de confianza. A2DP Sink y HFP/HSP requerirían roles de host, audio y pruebas de coexistencia. No hay soporte LE Audio demostrado.

[StadiaCast](https://github.com/jkfran/stadiacast) · [StadiaRemote](https://github.com/nobodon1956/StadiaRemote) · [Receptor ESP32](https://github.com/erikb-lab/stadiacast-esp32)
