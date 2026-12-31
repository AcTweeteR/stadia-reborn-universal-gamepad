// SPDX-License-Identifier: MIT
"use strict";

const I18N = {
  es: {
    tabWizard: "Asistente Todo-en-Uno",
    wizTag: "TODO-EN-UNO · SIN RIESGO DE FLASH",
    wizTitle: "Asistente Guiado para Mando Stadia",
    wizDesc: "Detecta el estado del mando, arranca SUF en RAM volátil (sin modificar eFuses ni Flash NOR), guarda copia de seguridad original con .hcd Bluetooth y cambia el perfil USB a 1000 Hz.",
    wizSdpTitle: "Entrar en modo NXP SDP (1FC9:0135)",
    wizSdpSteps: "1) Desconecta el cable USB. 2) Mantén pulsado ... (Options) mientras conectas el cable. 3) Pulsa a la vez ... + Assistant + A + Y durante 2 s y pulsa Detectar.",
    wizRamTitle: "Arrancar SUF en RAM (100 % reversible)",
    wizRamDesc: "Aplica desbloqueo temporal ROMC si HAB está cerrado y carga suf-ram-minimal.bin en DTCM. Al desenchufar vuelve a Google.",
    wizRamBtn: "Arrancar SUF en RAM",
    wizBackupTitle: "Backup NOR + Extraer Bluetooth (.hcd)",
    wizBackupDesc: "Lee en solo lectura FCB, Boot IVT, Factory KVS, Bootloader A y Slot A (0xF9) y extrae bcm43458f.hcd localmente.",
    wizBackupBtn: "Crear Backup + .hcd",
    wizProfTitle: "Cambiar Perfil USB en vivo (1000 Hz)",
    wizFlashTitle: "Instalación Persistente (USB + Bluetooth .hcd sin compilador)",
    wizFlashDesc: "Graba suf-xip.bin en Slot A (0x040000) e inyecta automáticamente tu bcm43458f.hcd local en 0x080000 con CRC-32 + SHA-256 + verificación Bootloader A y reinicio autónomo. Slot B y FCB quedan intactos.",
    wizUnlockBtn: "Desbloquear FIELD_RETURN",
    wizFlashBtn: "Flashear Slot A + Bluetooth",
    wizModesTitle: "Cómo activar cada modo (Apple, PC, Android, Switch, DS4/PXPlay)",
    wizModesDesc: "Mantén pulsada la combinación al encender o enchufar el mando (o cámbialo en el Paso 4). Consolas nativas Xbox One/Series y PS5 no están soportadas por autenticación propietaria.",
    wizModesTable: "Stadia + A  → Xbox / XInput (045E:02F0 · BLE \"Xbox Wireless Controller\") → PC, Apple (macOS/iOS/iPad/tvOS), Android/TV, Steam, Cloud\nStadia + B  → Switch Pro    (057E:2009 · BT Classic \"Pro Controller\")   → Nintendo Switch / Switch 2, macOS, PC, Android\nStadia + X  → DualShock 4   (054C:09CC · BT \"Wireless Controller\")      → PXPlay / Remote Play, PC, Steam, Android, macOS\nStadia + Y  → Stadia Orig.  (18D1:9400 · BT \"Stadia Controller\")        → PC, Linux, Steam, Android, ChromeOS\nStadia + L1 → Universal HID (1209:945F · BLE \"SUF Universal Gamepad\")   → Apple, Linux, Android, Raspberry Pi, Emuladores\n─────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────\nEn caliente: Stadia + A/B/X/Y = cambiar ranura BT (0..3) · Mantener Capture = rotar perfil USB\nRecuperación al arrancar: Stadia+Options+Menu = Factory Reset · Stadia+Capture+L1+R1 = volver a Google Slot B · Options+Assistant+A+Y (2s) = SDP",
    tabInputs: "Entradas",
    macTitle: "Audio del mando en macOS", macRun: "Consultar audio", macSim: "Simular audio",
    macNote: "Busca entradas y salidas con nombre Stadia o SUF. Solo consulta los canales. No graba, reproduce ni cambia el dispositivo de sonido.",
    macEmpty: "macOS no muestra audio identificado como Stadia o SUF. Prueba con los auriculares conectados.",
    macOther: "Otros dispositivos de audio USB", macIn: "Entradas", macOut: "Salidas",
    macError: "No se pudo consultar el audio de macOS.", macWait: "Consultando…",
    usbTitle: "Stadia por USB",
    usbNote: "Conecta un único mando por USB de datos en modo normal. Durante la prueba, mueve los sticks y pulsa los botones y gatillos. Solo lectura.",
    usbMockNote: "Muestra cuatro informes de ejemplo. No se consulta el USB del Mac.",
    usbRun: "Probar 8 s", usbSim: "Simular prueba", usbWait: "Mueve el mando y pulsa los botones…",
    usbRead: "Informes", usbInvalid: "Descartados", usbOther: "Otros", usbHat: "Cruceta",
    usb_absent: "No se detecta un Stadia por USB (18D1:9400). Comprueba el cable y el modo normal.",
    usb_multiple: "Conecta solo un mando Stadia y repite la prueba.",
    usb_busy: "Hay otra lectura en curso.", usb_disconnected: "Se interrumpió la conexión USB.",
    usb_unavailable: "No se pudo abrir la interfaz. Cierra otras aplicaciones que usen el mando.",
    usb_empty: "No llegaron datos. Repite la prueba pulsando botones.",
    usb_layout: "El formato recibido no es compatible con esta prueba.",
    inputTitle: "Monitor de entradas",
    inputScope: "Lecturas locales del navegador. La identificación del firmware requiere el diagnóstico USB.",
    inputStart: "Iniciar monitor",
    inputStop: "Detener monitor",
    inputIdle: "Monitor detenido.",
    inputDevice: "Mando del navegador",
    inputButtons: "Botones y gatillos",
    inputAxes: "Ejes",
    inputWaiting: "Conecta un mando y pulsa un botón con esta página visible.",
    inputPick: "Selecciona un mando de la lista.",
    inputUnsupported: "Monitor del navegador no disponible. Usa la prueba USB de arriba.",
    inputLive: "Entradas del navegador · mapeo estándar",
    inputRaw: "Entradas del navegador · índices sin mapear",
    inputSim: "SIMULACIÓN · señal sintética, sin mando físico",
    inputChoose: "Seleccionar…",
    invertAxes: "Invertir ejes",
    mockMode: "Modo Demo",
    modeSim: "Simulación sin mando · Los cambios solo afectan al dispositivo virtual.",
    modeDiag: "Diagnóstico USB · Solo lectura. La instalación y el desbloqueo están desactivados.",
    checking: "Verificando…",
    tabFlasher: "Dispositivo e imágenes",
    tabConfig: "Configurador",
    tabHw: "Audio, Háptica y LED",
    tabDiag: "Diagnóstico",
    step1Tag: "PASO 1",
    step1Title: "Detección y Revisión",
    step1Desc: "Consulta el modo USB y la revisión de placa. La instalación está desactivada.",
    btnScan: "Detectar",
    step2Tag: "PASO 2",
    step2Title: "Simulación de respaldo y desbloqueo",
    backupRegion: "Región de respaldo",
    serialLabel: "Serie (opcional)",
    btnDryRun: "Simular Backup",
    btnBackupRun: "Ejecutar Backup",
    unlockWarnTitle: "Solo simulación",
    unlockWarnText: "La opción permanente sería irreversible en un mando real. En esta versión solo modifica un dispositivo simulado.",
    unlockPerm: "Modo permanente (eFuse)",
    unlockSimOpen: "Simular ya abierto",
    reopenLabel: "Escribe REOPEN para ensayar la confirmación",
    btnUnlockDry: "Simular Unlock",
    btnUnlockRun: "Desbloquear",
    step3Tag: "PASO 3",
    step3Title: "Inspección de Imagen (.bin)",
    localPathLabel: "Ruta local del .bin",
    btnPickFile: "Subir .bin",
    btnInspect: "Inspeccionar",
    step4Tag: "PASO 4",
    step4Title: "Pruebas de imagen y recuperación",
    slotLabel: "Slot destino",
    selfcheckProfile: "Perfil Self-Check",
    btnFlashDry: "Dry-Run Flash",
    btnFlashRun: "Simular instalación",
    btnSelfcheck: "Self-Check",
    btnSlotBDry: "Simular Slot B",
    btnSlotBRun: "Recuperar Slot B",
    btnReload: "Recargar",
    btnApply: "Aplicar",
    btnSaveFlash: "Guardar en Flash",
    btnExport: "Exportar JSON",
    btnImport: "Importar JSON",
    btnReset: "Factory Reset",
    profileRateTitle: "Perfil y Frecuencia USB",
    activeProfile: "Perfil activo",
    pollRate: "Tasa de sondeo USB (Hz)",
    sticksTitle: "Sticks y Gatillos",
    dzMode: "Geometría Deadzone",
    curveMode: "Curva de respuesta",
    dzLeft: "Deadzone Stick I",
    dzRight: "Deadzone Stick D",
    sensLeft: "Sensibilidad I (%)",
    sensRight: "Sensibilidad D (%)",
    precScale: "Modo Precisión (%)",
    tdzLeft: "Deadzone Gatillo L2",
    tdzRight: "Deadzone Gatillo R2",
    specialActionsTitle: "Acciones Assistant / Capture",
    asstShort: "Assistant (corto)",
    asstLong: "Assistant (largo)",
    capShort: "Capture (corto)",
    capLong: "Capture (largo)",
    remapTitle: "Remapeo de Botones (17)",
    audioTitle: "Audio 3.5 mm y Privacidad",
    jackStatus: "Jack 3.5 mm",
    batteryStatus: "Batería",
    fwVersion: "Firmware",
    micMuted: "Micrófono Silenciado",
    micLive: "Micrófono Activo",
    micPrivacyNote: "Por defecto siempre inicia silenciado.",
    btnToggleMic: "Alternar",
    micDefaultMuted: "Iniciar siempre con micro silenciado",
    usbAudioEnable: "Audio USB compuesto (UAC)",
    noBatMode: "Permitir uso sin batería (USB)",
    autoSleep: "Auto-suspensión (min)",
    hapticsTitle: "Háptica y Motores L/R",
    hapIntensity: "Intensidad global (%)",
    hapProfile: "Perfil háptico",
    motorTestTitle: "Prueba independiente L / R",
    motorLeft: "Motor Izq (pesado)",
    motorRight: "Motor Der (ligero)",
    motorDur: "Duración (ms)",
    btnTestL: "Solo Izq",
    btnTestR: "Solo Der",
    btnTestBoth: "Ambos",
    ledTitle: "Anillo LED LP5562",
    ledHwNoteTitle: "Limitación física de hardware",
    ledHwNoteText: "El controlador LP5562 del mando Stadia solo tiene LEDs Blanco, Naranja y Rojo (no es RGB completo).",
    ledModeLabel: "Modo del anillo",
    ledSolid: "Blanco sólido",
    ledReactive: "Reactivo (Háptica/Gatillos)",
    ledNight: "Nocturno tenue",
    ledOff: "Apagado (Stealth)",
    ledBright: "Brillo (%)",
    btnApplyHw: "Aplicar Audio/Háptica/LED",
    rateProbeTitle: "Benchmark RateProbe",
    btnRunProbe: "Ejecutar",
    expectedHz: "Hz esperado",
    probeDur: "Duración (s)",
    wifiAuditTitle: "Auditoría Wi-Fi Companion",
    btnAudit: "Auditar",
    wgMicOn: "Mic ON por defecto",
    wgCaptures: "Capturas en claro",
    historyTitle: "Registro de Operaciones",
    btnRefresh: "Actualizar",
    colTime: "Hora (UTC)",
    colAction: "Acción",
    colStatus: "Estado",
    colDetails: "Detalles",
    noDevices: "No se detectaron mandos compatibles. Activa Modo Demo para probar sin hardware.",
    disabledBtn: "Desactivado (0xFF)",
    savedOk: "Configuración simulada en memoria.",
    appliedOk: "Configuración aplicada.",
    resetOk: "Valores de fábrica restaurados.",
    connOnline: "USB · Solo diagnóstico",
    connMock: "MODO DEMO",
    connErr: "ERROR API",
    auditPass: "POLÍTICA SEGURA (PASS)",
    auditFail: "BLOQUEADO (FAIL)",
    btTitle: "Emparejamiento Bluetooth (4 ranuras)",
    btVolatileNote: "Almacenamiento volátil (RAM)",
    btNorNote: "Almacenamiento NOR verificado",
    btModeLabel: "Modo radio",
    btActiveSlotLabel: "Ranura activa",
    btFaultsLabel: "Fallos BT",
    btReconnect: "Reconectar",
    btDisconnect: "Desconectar",
    btClearAll: "Borrar todas",
    btSwitch: "Activar",
    btClear: "Borrar",
    btEmptySlot: "Vacía",
    audioTelTitle: "Telemetría Audio UAC / PCM",
    audioUnverifiedNotice: "Hardware de audio no verificado / Micrófono silenciado",
    audioRtState: "Estado runtime",
    audioMicState: "Micrófono",
    audioUacState: "UAC USB",
    audUnderruns: "Underruns",
    audPbDrops: "PB Drops",
    audCapDrops: "CAP Drops",
    audFeedback: "Feedback Q16.16",
    wifiFrameTitle: "Validador Wi-Fi StadiaCast (Sobre BLE / WireHeader2)",
    wifiFrameDesc: "Valida localmente JSON de aprovisionamiento BLE (WPA2-PSK/AES + RSA-2048) o trama WireHeader2 en hexadecimal.",
    btnValidate: "Validar",
    wifiJsonLabel: "Sobre BLE JSON (opcional)",
    wifiHexLabel: "Trama WireHeader2 hex (opcional)",
    wifiSniLabel: "SNI TLS Clearcut (opcional)",
  },
  en: {
    tabWizard: "All-in-One Wizard",
    wizTag: "ALL-IN-ONE · ZERO FLASH RISK",
    wizTitle: "Guided Stadia Controller Wizard",
    wizDesc: "Auto-detects controller state, boots SUF in volatile RAM (zero eFuse or NOR writes), backs up original flash with local Bluetooth .hcd extraction, and switches live USB profiles at 1000 Hz.",
    wizSdpTitle: "Enter NXP SDP Mode (1FC9:0135)",
    wizSdpSteps: "1) Unplug USB cable. 2) Hold ... (Options) while plugging USB in. 3) Hold ... + Assistant + A + Y together for 2s, then click Detect.",
    wizRamTitle: "Boot SUF in RAM (100% Reversible)",
    wizRamDesc: "Runs temporary ROMC unlock if HAB is closed and loads suf-ram-minimal.bin into DTCM. Unplugging restores stock Google firmware.",
    wizRamBtn: "Boot SUF in RAM",
    wizBackupTitle: "NOR Backup + Extract Bluetooth (.hcd)",
    wizFlashTitle: "Persistent Install (USB + Bluetooth .hcd, Zero Compiler)",
    wizFlashDesc: "Flashes suf-xip.bin to Slot A (0x040000) and automatically injects your local bcm43458f.hcd at 0x080000 with CRC-32 + SHA-256 + Bootloader A verification & autonomous reboot. Slot B and FCB remain untouched.",
    wizUnlockBtn: "Unlock FIELD_RETURN",
    wizFlashBtn: "Flash Slot A + Bluetooth",
    wizModesTitle: "How to Activate Each Mode (Apple, PC, Android, Switch, DS4/PXPlay)",
    wizModesDesc: "Hold the button combo while powering on / plugging USB (or switch live in Step 4). Native Xbox One/Series & PS5 consoles are not supported due to proprietary auth.",
    wizModesTable: "Stadia + A  → Xbox / XInput (045E:02F0 · BLE \"Xbox Wireless Controller\") → PC, Apple (macOS/iOS/iPad/tvOS), Android/TV, Steam, Cloud\nStadia + B  → Switch Pro    (057E:2009 · BT Classic \"Pro Controller\")   → Nintendo Switch / Switch 2, macOS, PC, Android\nStadia + X  → DualShock 4   (054C:09CC · BT \"Wireless Controller\")      → PXPlay / Remote Play, PC, Steam, Android, macOS\nStadia + Y  → Stadia Orig.  (18D1:9400 · BT \"Stadia Controller\")        → PC, Linux, Steam, Android, ChromeOS\nStadia + L1 → Universal HID (1209:945F · BLE \"SUF Universal Gamepad\")   → Apple, Linux, Android, Raspberry Pi, Emulators\n─────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────\nLive: Stadia + A/B/X/Y = switch BT host slot (0..3) · Long-press Capture = cycle USB profile\nBoot recovery: Stadia+Options+Menu = Factory Reset · Stadia+Capture+L1+R1 = boot Stock Google Slot B · Options+Assistant+A+Y (2s) = SDP",
    wizBackupDesc: "Read-only backup of FCB, Boot IVT, Factory KVS, Bootloader A & Slot A (0xF9) plus local bcm43458f.hcd extraction.",
    wizBackupBtn: "Run Backup + .hcd",
    wizProfTitle: "Switch Live USB Profile (1000 Hz)",
    tabInputs: "Inputs",
    macTitle: "Controller audio on macOS", macRun: "Check audio", macSim: "Simulate audio",
    macNote: "Look for inputs and outputs named Stadia or SUF. This does not record, play or change the audio device.",
    macEmpty: "No audio endpoint named Stadia or SUF was found. Try connecting your headset.",
    macOther: "Other USB audio devices", macIn: "Inputs", macOut: "Outputs",
    macError: "Could not read the macOS audio inventory.", macWait: "Checking…",
    usbTitle: "Stadia over USB",
    usbNote: "Connect one controller in normal mode using a USB data cable. Move the sticks and press buttons and triggers during the test. Read only.",
    usbMockNote: "Four example reports. The computer's USB devices are not accessed.",
    usbRun: "Test for 8 s", usbSim: "Simulate test", usbWait: "Move the sticks and press the buttons…",
    usbRead: "Reports", usbInvalid: "Discarded", usbOther: "Other", usbHat: "D-pad",
    usb_absent: "No Stadia USB gamepad (18D1:9400) detected. Check the data cable and normal mode.",
    usb_multiple: "Connect just one Stadia gamepad and retry.",
    usb_busy: "Another test is running.", usb_disconnected: "The USB connection was interrupted.",
    usb_unavailable: "Could not open HID. Close other apps using the gamepad.",
    usb_empty: "No input received. Try again while pressing buttons.",
    usb_layout: "The report format is not supported by this test.",
    inputTitle: "Input monitor",
    inputScope: "Local browser readings. Use USB diagnostics to identify the firmware.",
    inputStart: "Start monitor",
    inputStop: "Stop monitor",
    inputIdle: "Monitor stopped.",
    inputDevice: "Browser controller",
    inputButtons: "Buttons and triggers",
    inputAxes: "Axes",
    inputWaiting: "Connect a controller and press a button while this page is visible.",
    inputPick: "Select a controller from the list.",
    inputUnsupported: "This browser does not allow access to gamepads. Open Studio in another browser.",
    inputLive: "Browser input · standard mapping",
    inputRaw: "Browser input · unmapped indices",
    inputSim: "SIMULATION · synthetic input, no physical controller",
    inputChoose: "Select…",
    invertAxes: "Invert axes",
    mockMode: "Demo Mode",
    modeSim: "Simulation · Changes only affect the virtual controller.",
    modeDiag: "USB diagnostics · Read only. Installation and unlocking are disabled.",
    checking: "Checking…",
    tabFlasher: "Device & images",
    tabConfig: "Configurator",
    tabHw: "Audio, Haptics & LED",
    tabDiag: "Diagnostics",
    step1Tag: "STEP 1",
    step1Title: "Detection & Revision",
    step1Desc: "Check the USB mode and board revision. Installation is disabled.",
    btnScan: "Scan",
    step2Tag: "STEP 2",
    step2Title: "Backup and unlock simulation",
    backupRegion: "Backup region",
    serialLabel: "Serial (optional)",
    btnDryRun: "Dry-Run Backup",
    btnBackupRun: "Run Backup",
    unlockWarnTitle: "Simulation only",
    unlockWarnText: "A permanent unlock would be irreversible on a real controller. This build only changes a simulated device.",
    unlockPerm: "Permanent mode (eFuse)",
    unlockSimOpen: "Simulate already OPEN",
    reopenLabel: "Type REOPEN to rehearse confirmation",
    btnUnlockDry: "Dry-Run Unlock",
    btnUnlockRun: "Unlock",
    step3Tag: "STEP 3",
    step3Title: "Image Inspection (.bin)",
    localPathLabel: "Local .bin path",
    btnPickFile: "Upload .bin",
    btnInspect: "Inspect",
    step4Tag: "STEP 4",
    step4Title: "Image and recovery checks",
    slotLabel: "Target slot",
    selfcheckProfile: "Self-Check Profile",
    btnFlashDry: "Dry-Run Flash",
    btnFlashRun: "Simulate install",
    btnSelfcheck: "Self-Check",
    btnSlotBDry: "Dry-Run Slot B",
    btnSlotBRun: "Recover Slot B",
    btnReload: "Reload",
    btnApply: "Apply",
    btnSaveFlash: "Save to Flash",
    btnExport: "Export JSON",
    btnImport: "Import JSON",
    btnReset: "Factory Reset",
    profileRateTitle: "Profile & USB Polling Rate",
    activeProfile: "Active profile",
    pollRate: "USB polling rate (Hz)",
    sticksTitle: "Sticks & Triggers",
    dzMode: "Deadzone Geometry",
    curveMode: "Response curve",
    dzLeft: "Left Stick Deadzone",
    dzRight: "Right Stick Deadzone",
    sensLeft: "Left Sensitivity (%)",
    sensRight: "Right Sensitivity (%)",
    precScale: "Precision Mode (%)",
    tdzLeft: "L2 Trigger Deadzone",
    tdzRight: "R2 Trigger Deadzone",
    specialActionsTitle: "Assistant / Capture Actions",
    asstShort: "Assistant (short)",
    asstLong: "Assistant (long)",
    capShort: "Capture (short)",
    capLong: "Capture (long)",
    remapTitle: "Button Remapping (17)",
    audioTitle: "3.5 mm Audio & Privacy",
    jackStatus: "3.5 mm Jack",
    batteryStatus: "Battery",
    fwVersion: "Firmware",
    micMuted: "Microphone Muted",
    micLive: "Microphone Live",
    micPrivacyNote: "Always boots muted by default.",
    btnToggleMic: "Toggle",
    micDefaultMuted: "Always boot with mic muted",
    usbAudioEnable: "Composite USB Audio (UAC)",
    noBatMode: "Allow batteryless USB operation",
    autoSleep: "Auto-sleep (min)",
    hapticsTitle: "Haptics & L/R Motors",
    hapIntensity: "Global intensity (%)",
    hapProfile: "Haptics profile",
    motorTestTitle: "Independent L / R test",
    motorLeft: "Left motor (heavy)",
    motorRight: "Right motor (light)",
    motorDur: "Duration (ms)",
    btnTestL: "Left only",
    btnTestR: "Right only",
    btnTestBoth: "Both",
    ledTitle: "LP5562 Ring LED",
    ledHwNoteTitle: "Physical hardware limit",
    ledHwNoteText: "The Stadia controller LP5562 driver only supports White, Orange, and Red LEDs (no full RGB).",
    ledModeLabel: "Ring mode",
    ledSolid: "Solid White",
    ledReactive: "Reactive (Rumble/Triggers)",
    ledNight: "Night dim",
    ledOff: "Stealth OFF",
    ledBright: "Brightness (%)",
    btnApplyHw: "Apply Audio/Haptics/LED",
    rateProbeTitle: "RateProbe Benchmark",
    btnRunProbe: "Run",
    expectedHz: "Expected Hz",
    probeDur: "Duration (s)",
    wifiAuditTitle: "Wi-Fi Companion Audit",
    btnAudit: "Audit",
    wgMicOn: "Mic ON by default",
    wgCaptures: "Cleartext captures",
    historyTitle: "Operation History",
    btnRefresh: "Refresh",
    colTime: "Time (UTC)",
    colAction: "Action",
    colStatus: "Status",
    colDetails: "Details",
    noDevices: "No supported controllers detected. Enable Demo Mode to test offline.",
    disabledBtn: "Disabled (0xFF)",
    savedOk: "Simulated in-memory configuration.",
    appliedOk: "Configuration applied.",
    resetOk: "Factory defaults restored.",
    connOnline: "USB · Diagnostics only",
    connMock: "DEMO MODE",
    connErr: "API ERROR",
    auditPass: "HARDENED POLICY (PASS)",
    auditFail: "BLOCKED (FAIL)",
    btTitle: "Bluetooth Pairing (4 slots)",
    btVolatileNote: "Volatile storage (RAM)",
    btNorNote: "Verified NOR storage",
    btModeLabel: "Radio mode",
    btActiveSlotLabel: "Active slot",
    btFaultsLabel: "BT faults",
    btReconnect: "Reconnect",
    btDisconnect: "Disconnect",
    btClearAll: "Clear all",
    btSwitch: "Switch",
    btClear: "Clear",
    btEmptySlot: "Empty",
    audioTelTitle: "Audio UAC / PCM Telemetry",
    audioUnverifiedNotice: "Audio hardware unverified / Microphone muted",
    audioRtState: "Runtime state",
    audioMicState: "Microphone",
    audioUacState: "USB UAC",
    audUnderruns: "Underruns",
    audPbDrops: "PB Drops",
    audCapDrops: "CAP Drops",
    audFeedback: "Feedback Q16.16",
    wifiFrameTitle: "Wi-Fi StadiaCast Validator (BLE Envelope / WireHeader2)",
    wifiFrameDesc: "Locally validates BLE provisioning JSON (WPA2-PSK/AES + RSA-2048) or hex WireHeader2 frame.",
    btnValidate: "Validate",
    wifiJsonLabel: "BLE JSON envelope (optional)",
    wifiHexLabel: "WireHeader2 hex frame (optional)",
    wifiSniLabel: "Clearcut TLS SNI (optional)",
  },
};

const BUTTONS = [
  "A", "B", "X", "Y", "L1", "R1", "L3", "R3",
  "DPAD_UP", "DPAD_DOWN", "DPAD_LEFT", "DPAD_RIGHT",
  "MENU", "OPTIONS", "STADIA", "ASSISTANT", "CAPTURE",
];
const SPECIAL_ACTIONS = ["NONE", "MIC_MUTE", "LED_CYCLE", "PROFILE_CYCLE", "VOL_UP", "VOL_DOWN", "PRECISION"];

const AXIS_IDS = ["lx", "ly", "rx", "ry"];
let inputMonitor;

const state = {
  lang: "es",
  mock: false,
  config: null,
  telemetry: null,
  btStatus: null,
  uploadedB64: null,
  uploadedName: null,
};

const $ = (id) => document.getElementById(id);
const t = (k) => (I18N[state.lang] && I18N[state.lang][k]) || I18N.en[k] || k;

let toastTimer = null;
function toast(msg, kind = "ok") {
  if (state.mock) msg = "[SIM] " + msg;
  const el = $("toast");
  el.textContent = msg;
  el.className = `toast ${kind}`;
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => el.classList.add("hidden"), 3200);
}

async function api(url, opts = {}) {
  const res = await fetch(url, {
    ...opts,
    headers: { "X-SUF-Studio": "1", "Content-Type": "application/json", ...(opts.headers || {}) },
  });
  const data = await res.json().catch(() => ({ detail: res.statusText }));
  if (!res.ok) throw new Error(data.detail || data.error || `HTTP ${res.status}`);
  return data;
}

function el(tag, attrs = {}, text = "") {
  const node = document.createElement(tag);
  for (const [k, v] of Object.entries(attrs)) {
    if (k === "class") node.className = v;
    else node.setAttribute(k, v);
  }
  if (text !== "") node.textContent = text;
  return node;
}

function setLang(lang) {
  state.lang = lang;
  document.documentElement.lang = lang;
  document.querySelectorAll(".lang-btn").forEach((b) => b.classList.toggle("active", b.dataset.lang === lang));
  document.querySelectorAll("[data-i18n]").forEach((node) => {
    node.textContent = t(node.dataset.i18n);
  });
  updateMicBadge();
  updateStatusPill();
  inputMonitor?.translate();
  renderMacAudio();
  renderUSB();
  if (state.config) populateConfigUI(state.config);
  if (state.btStatus) renderBtStatus(state.btStatus);
}

function updateStatusPill() {
  const pill = $("conn-pill");
  $("mode-note").textContent = t(state.mock ? "modeSim" : "modeDiag");
  if (state.mock) {
    pill.textContent = t("connMock");
    pill.className = "status-pill mock";
  } else {
    pill.textContent = t("connOnline");
    pill.className = "status-pill ok";
  }
}

function initStaticDropdowns() {
  ["cfg-asst-short", "cfg-asst-long", "cfg-cap-short", "cfg-cap-long"].forEach((id) => {
    const sel = $(id);
    sel.innerHTML = "";
    SPECIAL_ACTIONS.forEach((act) => sel.appendChild(el("option", { value: act }, act)));
  });

  const grid = $("remap-grid");
  grid.innerHTML = "";
  BUTTONS.forEach((btn, idx) => {
    const row = el("label", { class: "remap-row" });
    row.appendChild(el("span", {}, btn));
    const sel = el("select", { id: `remap-${idx}` });
    BUTTONS.forEach((dst, di) => sel.appendChild(el("option", { value: String(di) }, dst)));
    sel.appendChild(el("option", { value: "255" }, t("disabledBtn")));
    row.appendChild(sel);
    grid.appendChild(row);
  });
}

function bindSlider(inputId, outputId, suffix = "") {
  const inp = $(inputId);
  const out = $(outputId);
  const sync = () => { out.textContent = `${inp.value}${suffix}`; };
  inp.addEventListener("input", sync);
  sync();
}

function updateLedPreview() {
  const mode = $("cfg-led-mode").value;
  const pct = Number($("cfg-led-pct").value);
  const ring = $("led-ring");
  ring.className = "led-ring";
  if (mode === "REACTIVE") ring.classList.add("reactive");
  else if (mode === "NIGHT") ring.classList.add("night");
  else if (mode === "OFF") ring.classList.add("off");
  ring.style.opacity = mode === "OFF" ? "1" : String(Math.max(0.18, pct / 100));
  $("led-preview-label").textContent = `${mode} · ${pct}%`;
}

function updateMicBadge() {
  const muted = state.config ? Boolean(state.config.mic_muted) : true;
  $("mic-led-dot").className = muted ? "led-dot amber" : "led-dot live";
  $("mic-state-label").textContent = muted ? t("micMuted") : t("micLive");
}

function populateConfigUI(cfg, tel = state.telemetry) {
  state.config = cfg;
  if (tel) state.telemetry = tel;
  $("cfg-profile").value = cfg.active_profile;
  document.querySelectorAll("#poll-rate-group .seg-btn").forEach((b) => {
    b.classList.toggle("active", Number(b.dataset.rate) === cfg.poll_rate_hz);
  });
  $("cfg-dz-mode").value = cfg.stick_dz_mode;
  $("cfg-curve").value = cfg.stick_curve;
  AXIS_IDS.forEach((axis, i) => {
    $("cfg-invert-" + axis).checked = Boolean((cfg.axis_invert_mask ?? 0) & (1 << i));
  });
  const mapVals = [
    ["cfg-dz-l", "out-dz-l", cfg.stick_dz_left, ""],
    ["cfg-dz-r", "out-dz-r", cfg.stick_dz_right, ""],
    ["cfg-sens-l", "out-sens-l", cfg.stick_sens_left, "%"],
    ["cfg-sens-r", "out-sens-r", cfg.stick_sens_right, "%"],
    ["cfg-prec", "out-prec", cfg.precision_scale_pct, "%"],
    ["cfg-tdz-l", "out-tdz-l", cfg.trig_dz_left, ""],
    ["cfg-tdz-r", "out-tdz-r", cfg.trig_dz_right, ""],
    ["cfg-sleep", "out-sleep", cfg.auto_sleep_min, "m"],
    ["cfg-hap-pct", "out-hap-pct", cfg.haptics_intensity_pct, "%"],
    ["cfg-led-pct", "out-led-pct", cfg.led_brightness_pct, "%"],
  ];
  mapVals.forEach(([iid, oid, val, sfx]) => {
    $(iid).value = String(val);
    $(oid).textContent = `${val}${sfx}`;
  });
  $("cfg-asst-short").value = cfg.assistant_short_action;
  $("cfg-asst-long").value = cfg.assistant_long_action;
  $("cfg-cap-short").value = cfg.capture_short_action;
  $("cfg-cap-long").value = cfg.capture_long_action;
  cfg.remap.forEach((v, i) => {
    const sel = $(`remap-${i}`);
    if (sel) sel.value = String(v);
  });
  $("cfg-mic-default").checked = Boolean(cfg.mic_default_muted);
  $("cfg-usb-audio").checked = Boolean(cfg.usb_audio_enable);
  $("cfg-no-bat").checked = Boolean(cfg.support_no_bat);
  $("cfg-hap-prof").value = cfg.haptics_profile;
  $("cfg-led-mode").value = cfg.led_mode;
  updateMicBadge();
  updateLedPreview();

  if (state.telemetry) {
    $("tel-jack").textContent = state.telemetry.jack;
    $("tel-bat").textContent = `${state.telemetry.battery_pct}% (${state.telemetry.voltage_mv} mV)`;
    $("tel-fw").textContent = `${state.telemetry.fw_major}.${state.telemetry.fw_minor}.${state.telemetry.fw_patch}`;
  }
}

function collectConfigUI() {
  const base = state.config ? { ...state.config } : {};
  const activeRateBtn = document.querySelector("#poll-rate-group .seg-btn.active");
  const remap = BUTTONS.map((_, i) => Number($(`remap-${i}`).value));
  return {
    ...base,
    active_profile: $("cfg-profile").value,
    poll_rate_hz: activeRateBtn ? Number(activeRateBtn.dataset.rate) : 1000,
    stick_dz_left: Number($("cfg-dz-l").value),
    stick_dz_right: Number($("cfg-dz-r").value),
    stick_dz_mode: $("cfg-dz-mode").value,
    stick_curve: $("cfg-curve").value,
    axis_invert_mask: AXIS_IDS.reduce((mask, axis, i) => mask | (Number($("cfg-invert-" + axis).checked) << i), 0),
    stick_sens_left: Number($("cfg-sens-l").value),
    stick_sens_right: Number($("cfg-sens-r").value),
    precision_scale_pct: Number($("cfg-prec").value),
    trig_dz_left: Number($("cfg-tdz-l").value),
    trig_dz_right: Number($("cfg-tdz-r").value),
    remap,
    assistant_short_action: $("cfg-asst-short").value,
    assistant_long_action: $("cfg-asst-long").value,
    capture_short_action: $("cfg-cap-short").value,
    capture_long_action: $("cfg-cap-long").value,
    haptics_intensity_pct: Number($("cfg-hap-pct").value),
    haptics_profile: $("cfg-hap-prof").value,
    led_mode: $("cfg-led-mode").value,
    led_brightness_pct: Number($("cfg-led-pct").value),
    auto_sleep_min: Number($("cfg-sleep").value),
    support_no_bat: $("cfg-no-bat").checked,
    mic_default_muted: $("cfg-mic-default").checked,
    usb_audio_enable: $("cfg-usb-audio").checked,
    mic_muted: state.config ? Boolean(state.config.mic_muted) : true,
  };
}

let macResult = null, macBusy = false;
function renderMacAudio() {
  const button = $("mac-test"), result = $("mac-result");
  button.disabled = !inputMonitor || macBusy;
  button.textContent = t(state.mock ? "macSim" : "macRun");
  if (macBusy || !macResult) {
    result.textContent = macBusy ? t("macWait") : "";
    return;
  }
  if (macResult.error) { result.textContent = t("macError"); return; }
  const lines = macResult.endpoints.map(e => [
    e.usb ? "USB" : "?", t("macIn") + " " + (e.inputs ?? "—"),
    t("macOut") + " " + (e.outputs ?? "—"), e.hz ? e.hz + " Hz" : "—"
  ].join(" · "));
  if (!lines.length) lines.push(t("macEmpty"));
  if (macResult.other_usb) lines.push(t("macOther") + " " + macResult.other_usb);
  result.textContent = (macResult.mock ? "[SIM] " : "") + lines.join("\n");
}

async function testMacAudio() {
  if (macBusy || !inputMonitor) return;
  macBusy = true;
  renderMacAudio();
  try {
    const data = await api(`/api/test/mac-audio?mock=${state.mock}`, {method: "POST", body: "{}"});
    if (data.mock !== state.mock || data.installation_allowed !== false) throw new Error();
    macResult = data;
  } catch {
    macResult = {error: true};
  } finally {
    macBusy = false;
    renderMacAudio();
  }
}

let usbBusy = false, usbResult = null, usbError = null;
function renderUSB() {
  const button = $("usb-test");
  const status = $("usb-status");
  const list = $("usb-summary");
  button.disabled = !inputMonitor || usbBusy;
  button.textContent = t(state.mock ? "usbSim" : "usbRun");
  $("usb-note").textContent = t(state.mock ? "usbMockNote" : "usbNote");
  list.replaceChildren();
  list.hidden = !usbResult;
  status.textContent = usbBusy ? t("usbWait") : usbError ? t(usbError) : "";
  if (!usbResult) return;
  const r = usbResult;
  status.textContent = (r.mock ? "[SIM] " : "[USB] ") +
    [t("usbRead") + " " + r.reports, t("usbInvalid") + " " + r.malformed,
      t("usbOther") + " " + r.other].join(" · ");
  for (const [label, value] of [[t("inputButtons"), r.buttons.join(" · ") || "—"],
      [t("usbHat"), r.dpad.join(" · ") || "—"],
      ...Object.entries(r.ranges).map(([name, range]) => [name, range.join(" – ")])]) {
    const row = el("li");
    row.append(el("span", {}, label), el("strong", {}, value));
    list.append(row);
  }
}

async function testUSB() {
  if (!inputMonitor || usbBusy) return;
  usbBusy = true;
  usbResult = usbError = null;
  renderUSB();
  try {
    const r = await api(`/api/test/stadia-input?mock=${state.mock}`, {method: "POST", body: "{}"});
    if (r.mock !== state.mock || r.installation_allowed !== false) throw new Error("unavailable");
    usbResult = r;
  } catch (e) {
    usbError = Object.hasOwn(I18N.en, "usb_" + e.message) ? "usb_" + e.message : "usb_unavailable";
  } finally {
    usbBusy = false;
    renderUSB();
  }
}

async function loadHealth() {
  try {
    const h = await api("/api/health");
    inputMonitor = createInputMonitor(t, Boolean(h.mock_mode));
    state.mock = Boolean(h.mock_mode);
    $("mac-audio-card").hidden = !state.mock && h.platform !== "Darwin";
    renderMacAudio();
    renderUSB();
    $("mock-toggle").checked = state.mock;
    $("mock-toggle").disabled = true;
    if (state.mock) {
      document.querySelector('[data-tab="inputs"]').click();
    } else {
      $("btn-unlock-run").closest("article").hidden = true;
      document.querySelectorAll('button[id^="btn-"]').forEach(btn => {
        if (!/detect|inspect|selfcheck|history|wifi/.test(btn.id)) btn.disabled = true;
      });
    }
    const arch = h.is_macos_arm64 ? "macOS arm64" : `${h.platform} ${h.machine}`;
    $("env-badge").textContent = `v${h.version} · ${arch} · 127.0.0.1 · OFFLINE`;
    updateStatusPill();
  } catch (e) {
    $("conn-pill").textContent = t("connErr");
    $("conn-pill").className = "status-pill err";
  }
}

async function scanDevices() {
  const list = $("device-list");
  list.innerHTML = "";
  try {
    const data = await api(`/api/devices?mock=${state.mock}`);
    if (!data.devices.length) {
      list.appendChild(el("p", { class: "muted" }, t("noDevices")));
      return;
    }
    data.devices.forEach((d) => {
      const rev = (d.serial_check && d.serial_check.revision) || "UNKNOWN";
      const cls = rev === "PVT" ? "ok" : rev === "EARLY_DVT" ? "bad" : "warn";
      const item = el("div", { class: "dev-item" });
      const left = el("div");
      left.appendChild(el("div", { class: "dev-title" }, d.product || d.vid_pid));
      const meta = [d.vid_pid, `mode=${d.mode}`];
      if (d.fw_build) meta.push(`fw=${d.fw_build}`);
      if (d.battery_pct !== null && d.battery_pct !== undefined) meta.push(`bat=${d.battery_pct}%`);
      if (d.hab_status) meta.push(`HAB=${d.hab_status}`);
      left.appendChild(el("div", { class: "dev-meta" }, meta.join(" · ")));
      item.appendChild(left);
      item.appendChild(el("span", { class: `badge ${cls}` }, rev));
      list.appendChild(item);
    });
  } catch (e) {
    toast(e.message, "err");
  }
}

function showOut(id, obj) {
  const pre = $(id);
  pre.textContent = JSON.stringify(obj, null, 2);
  pre.classList.remove("hidden");
}

async function runBackup(dryRun) {
  try {
    const data = await api("/api/backup", {
      method: "POST",
      body: JSON.stringify({
        region: $("backup-region").value,
        serial: $("backup-serial").value.trim() || null,
        dry_run: dryRun,
        mock: state.mock,
      }),
    });
    showOut("step2-out", data);
    toast(dryRun ? "Backup dry-run OK" : "Backup OK");
    loadHistory();
  } catch (e) {
    toast(e.message, "err");
  }
}

async function runUnlock(dryRun) {
  try {
    const data = await api("/api/unlock", {
      method: "POST",
      body: JSON.stringify({
        permanent: $("unlock-permanent").checked,
        confirm_token: $("unlock-confirm").value.trim() || null,
        dry_run: dryRun,
        mock: state.mock,
        mock_unlocked: $("unlock-mock-open").checked,
      }),
    });
    showOut("step2-out", data);
    toast(`Unlock: ${data.status}`);
    loadHistory();
  } catch (e) {
    toast(e.message, "err");
  }
}

async function inspectImage() {
  const box = $("inspect-result");
  try {
    let data;
    if (state.uploadedB64) {
      data = await api("/api/inspect", {
        method: "POST",
        body: JSON.stringify({ content_b64: state.uploadedB64 }),
      });
    } else {
      throw new Error("Selecciona un archivo / Choose a file");
    }
    const i = data.info;
    box.textContent = JSON.stringify({
      source: state.uploadedName || data.source,
      size: i.size,
      target_slot: i.target_slot,
      size_ok: i.size_ok,
      is_signed: i.is_signed,
      sha256: i.sha256,
      reset_handler: i.reset_handler ? `0x${i.reset_handler.toString(16).toUpperCase()}` : null,
      errors: i.errors,
    }, null, 2);
    box.classList.remove("hidden");
    loadHistory();
  } catch (e) {
    toast(e.message, "err");
  }
}

async function runFlash(dryRun) {
  try {
    const payload = {
      content_b64: state.uploadedB64 || null,
      slot: $("flash-slot").value,
      serial: $("backup-serial").value.trim() || null,
      dry_run: dryRun,
      mock: state.mock,
    };
    const data = await api("/api/flash", { method: "POST", body: JSON.stringify(payload) });
    showOut("step4-out", data);
    toast(`Flash: ${data.status}`);
    loadHistory();
  } catch (e) {
    toast(e.message, "err");
  }
}

async function runSelfCheck() {
  try {
    const data = await api("/api/test/selfcheck", {
      method: "POST",
      body: JSON.stringify({ profile: $("selfcheck-profile").value, mock: state.mock }),
    });
    showOut("step4-out", data);
    toast(data.result.ok ? "Self-Check OK" : "Self-Check FAIL", data.result.ok ? "ok" : "err");
    loadHistory();
  } catch (e) {
    toast(e.message, "err");
  }
}

async function runRecoverSlotB(dryRun) {
  try {
    const data = await api("/api/recover-slot-b", {
      method: "POST",
      body: JSON.stringify({ dry_run: dryRun, mock: state.mock }),
    });
    showOut("step4-out", data);
    toast(`Slot B: ${data.status}`);
    loadHistory();
  } catch (e) {
    toast(e.message, "err");
  }
}

async function loadConfig() {
  try {
    const data = await api(`/api/config?mock=${state.mock}`);
    populateConfigUI(data.config, data.telemetry);
  } catch (e) {
    toast(e.message, "err");
  }
}

async function saveConfig(saveToFlash) {
  try {
    const cfg = collectConfigUI();
    const data = await api("/api/config", {
      method: "PUT",
      body: JSON.stringify({ config: cfg, save: saveToFlash, mock: state.mock }),
    });
    populateConfigUI(data.config, data.telemetry);
    toast(saveToFlash ? t("savedOk") : t("appliedOk"));
    loadHistory();
  } catch (e) {
    toast(e.message, "err");
  }
}

async function exportConfig() {
  try {
    const cfg = collectConfigUI();
    const data = await api("/api/config/export", {
      method: "POST",
      body: JSON.stringify({ name: `suf-${cfg.active_profile.toLowerCase()}`, config: cfg }),
    });
    const blob = new Blob([data.json_text], { type: "application/json" });
    const a = document.createElement("a");
    a.href = URL.createObjectURL(blob);
    a.download = data.filename;
    a.click();
    URL.revokeObjectURL(a.href);
    toast(data.filename);
  } catch (e) {
    toast(e.message, "err");
  }
}

async function importConfigFile(file) {
  try {
    const text = await file.text();
    const data = await api("/api/config/import", {
      method: "POST",
      body: JSON.stringify({ json_text: text, apply: true, save: false, mock: state.mock }),
    });
    populateConfigUI(data.config);
    toast(t("appliedOk"));
    loadHistory();
  } catch (e) {
    toast(e.message, "err");
  }
}

async function resetConfig() {
  try {
    const data = await api("/api/config/reset", {
      method: "POST",
      body: JSON.stringify({ mock: state.mock }),
    });
    populateConfigUI(data.config, data.telemetry);
    toast(t("resetOk"));
    loadHistory();
  } catch (e) {
    toast(e.message, "err");
  }
}

async function testRumble(left, right) {
  try {
    const data = await api("/api/test/rumble", {
      method: "POST",
      body: JSON.stringify({
        left,
        right,
        duration_ms: Number($("test-rumble-ms").value),
        led_pattern: 0,
        mock: state.mock,
      }),
    });
    toast(data.accepted ? `Rumble L=${left} R=${right}` : "Rejected", data.accepted ? "ok" : "err");
    loadHistory();
  } catch (e) {
    toast(e.message, "err");
  }
}

async function runRateProbe() {
  try {
    const data = await api("/api/test/rate-probe", {
      method: "POST",
      body: JSON.stringify({
        expected_hz: Number($("probe-hz").value),
        duration_s: Number($("probe-dur").value),
        mock: state.mock,
      }),
    });
    const s = data.stats;
    const grid = $("probe-kpis");
    grid.innerHTML = "";
    [
      ["Mean Hz", s.mean_hz.toFixed(1)],
      ["Median ms", s.median_ms.toFixed(3)],
      ["p95 ms", s.p95_ms.toFixed(3)],
      ["p99 ms", s.p99_ms.toFixed(3)],
      ["Jitter MAD ms", s.jitter_mad_ms.toFixed(3)],
      ["Drops", String(s.dropped_count)],
    ].forEach(([lbl, val]) => {
      const k = el("div", { class: "kpi" });
      k.appendChild(el("div", { class: "kpi-label" }, lbl));
      k.appendChild(el("div", { class: "kpi-value" }, val));
      grid.appendChild(k);
    });
    loadHistory();
  } catch (e) {
    toast(e.message, "err");
  }
}

async function runWifiAudit() {
  const qs = new URLSearchParams({
    bind_ip: $("wg-bind-ip").value.trim(),
    allowed_cidr: $("wg-cidr").value.trim(),
    control_bind_ip: $("wg-ctrl-ip").value.trim(),
    enforce_dtls_fingerprint: String($("wg-dtls").checked),
    mic_enabled_by_default: String($("wg-mic-on").checked),
    allow_cleartext_captures: String($("wg-captures").checked),
  });
  try {
    const data = await api(`/api/wifi-guard/audit?${qs.toString()}`);
    const box = $("wifi-audit-out");
    box.textContent = JSON.stringify({
      verdict: data.valid ? t("auditPass") : t("auditFail"),
      error: data.error,
      warnings: data.warnings,
      hardened_args: data.hardened_args,
      protected_paths: data.protected_paths,
      config_preview: data.config_preview,
    }, null, 2);
    box.classList.remove("hidden");
  } catch (e) {
    toast(e.message, "err");
  }
}

function renderBtStatus(data) {
  state.btStatus = data;
  const badge = $("bt-state-badge");
  badge.textContent = data.bt_state_name || String(data.bt_state);
  badge.className = `badge ${data.bt_connected ? "ok" : data.bt_state === 8 ? "bad" : "warn"}`;
  $("bt-mode").textContent = data.bt_mode_name || String(data.bt_mode);
  $("bt-active-slot").textContent = `#${data.bt_active_slot}`;
  $("bt-fault-count").textContent = String(data.bt_fault_count);
  $("bt-storage-note").textContent = data.storage_mode === "nor_verified" ? t("btNorNote") : t("btVolatileNote");
  const list = $("bt-slots-list");
  list.innerHTML = "";
  (data.slots || []).forEach((s) => {
    const item = el("div", { class: "dev-item" });
    const left = el("div");
    const title = s.valid ? `Slot ${s.slot} · ${s.addr_suffix} (${s.profile})` : `Slot ${s.slot} · ${t("btEmptySlot")}`;
    left.appendChild(el("div", { class: "dev-title" }, title));
    const kind = s.addr_type ? "BLE" : "Classic";
    const meta = s.valid ? `${kind}${s.slot === data.bt_active_slot ? " · ACTIVE" : ""}` : "—";
    left.appendChild(el("div", { class: "dev-meta" }, meta));
    const actions = el("div", { class: "bt-slot-actions" });
    const btnSw = el("button", { type: "button", class: "btn secondary" }, t("btSwitch"));
    btnSw.disabled = !state.mock;
    btnSw.addEventListener("click", () => switchBtSlot(s.slot));
    const btnClr = el("button", { type: "button", class: "btn danger-soft" }, t("btClear"));
    btnClr.disabled = !state.mock;
    btnClr.addEventListener("click", () => clearBtSlot(s.slot));
    actions.appendChild(btnSw);
    actions.appendChild(btnClr);
    item.appendChild(left);
    item.appendChild(actions);
    list.appendChild(item);
  });
}

async function loadBtStatus() {
  try {
    renderBtStatus(await api(`/api/bt/status?mock=${state.mock}`));
  } catch (e) {
    toast(e.message, "err");
  }
}

async function switchBtSlot(slot) {
  try {
    renderBtStatus(await api("/api/bt/slot/switch", {
      method: "POST",
      body: JSON.stringify({ slot, mock: state.mock }),
    }));
    toast(`BT Slot ${slot}`);
    loadHistory();
  } catch (e) {
    toast(e.message, "err");
  }
}

async function clearBtSlot(slot) {
  try {
    renderBtStatus(await api("/api/bt/slot/clear", {
      method: "POST",
      body: JSON.stringify({ slot, mock: state.mock }),
    }));
    toast(`Cleared BT Slot ${slot}`);
    loadHistory();
  } catch (e) {
    toast(e.message, "err");
  }
}

async function clearAllBtSlots() {
  try {
    renderBtStatus(await api("/api/bt/slot/clear", {
      method: "POST",
      body: JSON.stringify({ all: true, mock: state.mock }),
    }));
    toast("Cleared all BT slots");
    loadHistory();
  } catch (e) {
    toast(e.message, "err");
  }
}

async function setBtLink(action) {
  try {
    renderBtStatus(await api("/api/bt/link", {
      method: "POST",
      body: JSON.stringify({ action, mock: state.mock }),
    }));
    toast(`BT ${action}`);
    loadHistory();
  } catch (e) {
    toast(e.message, "err");
  }
}

async function loadAudioTelemetry() {
  try {
    const data = await api(`/api/audio/telemetry?mock=${state.mock}`);
    $("aud-rt-state").textContent = data.audio_rt_state_name || String(data.audio_rt_state);
    $("aud-mic-muted").textContent = data.mic_muted ? "MUTED" : "LIVE";
    $("aud-uac-enabled").textContent = data.usb_uac_enabled ? "ON" : "OFF";
    $("aud-missing").textContent = String(data.playback_missing);
    $("aud-pb-dropped").textContent = String(data.playback_dropped);
    $("aud-cap-dropped").textContent = String(data.capture_dropped);
    $("aud-feedback").textContent = `0x${Number(data.feedback_q16).toString(16).toUpperCase().padStart(8, "0")}`;
  } catch (e) {
    toast(e.message, "err");
  }
}

async function validateWifiFrame() {
  const jsonText = $("wg-frame-json").value.trim();
  const hexText = $("wg-frame-hex").value.trim();
  const sniText = $("wg-frame-sni").value.trim();
  const body = {};
  if (jsonText) {
    try {
      body.payload = JSON.parse(jsonText);
    } catch (err) {
      toast(`Invalid JSON: ${err.message}`, "err");
      return;
    }
  }
  if (hexText) body.frame_hex = hexText;
  if (sniText) body.sni = sniText;
  try {
    const data = await api("/api/wifi-guard/validate-frame", {
      method: "POST",
      body: JSON.stringify(body),
    });
    const box = $("wifi-frame-out");
    box.textContent = JSON.stringify(data, null, 2);
    box.classList.remove("hidden");
    toast(data.valid ? t("auditPass") : t("auditFail"), data.valid ? "ok" : "err");
    loadHistory();
  } catch (e) {
    toast(e.message, "err");
  }
}

async function loadHistory() {
  try {
    const data = await api("/api/history?limit=40");
    const tbody = $("history-body");
    tbody.innerHTML = "";
    data.entries.forEach((row) => {
      const tr = el("tr");
      tr.appendChild(el("td", { class: "mono" }, (row.timestamp || "").slice(11, 19)));
      tr.appendChild(el("td", { class: "mono" }, row.action || ""));
      tr.appendChild(el("td", {}, row.status || ""));
      tr.appendChild(el("td", { class: "mono" }, JSON.stringify(row.details || {})));
      tbody.appendChild(tr);
    });
  } catch (_) {}
}

function wireEvents() {
  document.querySelectorAll(".tab").forEach((btn) => {
    btn.addEventListener("click", () => {
      document.querySelectorAll(".tab").forEach((b) => {
        b.classList.toggle("active", b === btn);
        b.setAttribute("aria-selected", String(b === btn));
      });
      if (btn.dataset.tab !== "inputs") inputMonitor?.stop();
      document.querySelectorAll(".tab-panel").forEach((p) => {
        p.classList.toggle("active", p.id === `panel-${btn.dataset.tab}`);
      });
    });
  });

  document.querySelectorAll(".lang-btn").forEach((b) => {
    b.addEventListener("click", () => setLang(b.dataset.lang));
  });

  $("mock-toggle").addEventListener("change", (ev) => {
    state.mock = ev.target.checked;
    updateStatusPill();
    scanDevices();
    loadConfig();
  });

  document.querySelectorAll("#poll-rate-group .seg-btn").forEach((b) => {
    b.addEventListener("click", () => {
      document.querySelectorAll("#poll-rate-group .seg-btn").forEach((x) => x.classList.toggle("active", x === b));
    });
  });

  $("mac-test").addEventListener("click", testMacAudio);
  $("usb-test").addEventListener("click", testUSB);
  $("btn-detect").addEventListener("click", scanDevices);
  $("btn-backup-dry").addEventListener("click", () => runBackup(true));
  $("btn-backup-run").addEventListener("click", () => runBackup(false));
  $("btn-unlock-dry").addEventListener("click", () => runUnlock(true));
  $("btn-unlock-run").addEventListener("click", () => runUnlock(false));
  $("btn-inspect").addEventListener("click", inspectImage);
  $("inspect-file").addEventListener("change", async (ev) => {
    const file = ev.target.files[0];
    if (!file) return;
    const bytes = new Uint8Array(await file.arrayBuffer());
    let bin = "";
    for (let i = 0; i < bytes.length; i += 1) bin += String.fromCharCode(bytes[i]);
    state.uploadedB64 = btoa(bin);
    state.uploadedName = file.name;
    $("inspect-path").value = file.name;
    inspectImage();
  });
  $("inspect-path").addEventListener("input", () => {
    state.uploadedB64 = null;
    state.uploadedName = null;
  });

  $("btn-flash-dry").addEventListener("click", () => runFlash(true));
  $("btn-flash-run").addEventListener("click", () => runFlash(false));
  $("btn-selfcheck").addEventListener("click", runSelfCheck);
  $("btn-slot-b-dry").addEventListener("click", () => runRecoverSlotB(true));
  $("btn-slot-b-run").addEventListener("click", () => runRecoverSlotB(false));

  $("btn-cfg-reload").addEventListener("click", loadConfig);
  $("btn-cfg-apply").addEventListener("click", () => saveConfig(false));
  $("btn-cfg-save").addEventListener("click", () => saveConfig(true));
  $("btn-cfg-export").addEventListener("click", exportConfig);
  $("cfg-import-file").addEventListener("change", (ev) => {
    if (ev.target.files[0]) importConfigFile(ev.target.files[0]);
    ev.target.value = "";
  });
  $("btn-cfg-reset").addEventListener("click", resetConfig);
  $("btn-hw-apply").addEventListener("click", () => saveConfig(false));

  $("btn-mic-toggle").addEventListener("click", () => {
    if (!state.config) return;
    state.config.mic_muted = !state.config.mic_muted;
    updateMicBadge();
  });
  $("cfg-led-mode").addEventListener("change", updateLedPreview);
  $("cfg-led-pct").addEventListener("input", updateLedPreview);

  $("btn-test-left").addEventListener("click", () => testRumble(Number($("test-rumble-l").value), 0));
  $("btn-test-right").addEventListener("click", () => testRumble(0, Number($("test-rumble-r").value)));
  $("btn-test-both").addEventListener("click", () => testRumble(Number($("test-rumble-l").value), Number($("test-rumble-r").value)));

  $("btn-rate-probe").addEventListener("click", runRateProbe);
  $("btn-wifi-audit").addEventListener("click", runWifiAudit);
  $("btn-wifi-validate").addEventListener("click", validateWifiFrame);
  $("btn-bt-refresh").addEventListener("click", loadBtStatus);
  $("btn-bt-reconnect").addEventListener("click", () => setBtLink("reconnect"));
  $("btn-bt-disconnect").addEventListener("click", () => setBtLink("disconnect"));
  $("btn-bt-clear-all").addEventListener("click", clearAllBtSlots);
  $("btn-audio-refresh").addEventListener("click", loadAudioTelemetry);
  $("btn-history-refresh").addEventListener("click", loadHistory);

  [
    ["cfg-dz-l", "out-dz-l", ""],
    ["cfg-dz-r", "out-dz-r", ""],
    ["cfg-sens-l", "out-sens-l", "%"],
    ["cfg-sens-r", "out-sens-r", "%"],
    ["cfg-prec", "out-prec", "%"],
    ["cfg-tdz-l", "out-tdz-l", ""],
    ["cfg-tdz-r", "out-tdz-r", ""],
    ["cfg-sleep", "out-sleep", "m"],
    ["cfg-hap-pct", "out-hap-pct", "%"],
    ["cfg-led-pct", "out-led-pct", "%"],
    ["test-rumble-l", "out-rumble-l", ""],
    ["test-rumble-r", "out-rumble-r", ""],
    ["test-rumble-ms", "out-rumble-ms", "ms"],
  ].forEach(([a, b, s]) => bindSlider(a, b, s));
}

async function refreshWizardState() {
  try {
    const data = await api(`/api/wizard/state?mock=${state.mock}`);
    $("wiz-state-box").textContent = JSON.stringify(data, null, 2);
  } catch (e) {
    toast(e.message, "err");
  }
}

async function runWizardRamBoot() {
  const out = $("wiz-out");
  out.classList.remove("hidden");
  out.textContent = "Booting SUF in volatile RAM…";
  try {
    const data = await api(`/api/wizard/ram-boot?mock=${state.mock}`, { method: "POST" });
    out.textContent = JSON.stringify(data, null, 2);
    toast("SUF RAM OK");
    await refreshWizardState();
  } catch (e) {
    out.textContent = e.message;
    toast(e.message, "err");
  }
}

async function runWizardNorBackup() {
  const out = $("wiz-out");
  out.classList.remove("hidden");
  out.textContent = "Reading NOR flash (0xF9) + extracting .hcd…";
  try {
    const data = await api(`/api/wizard/nor-backup?mock=${state.mock}`, { method: "POST" });
    out.textContent = JSON.stringify(data, null, 2);
    toast("Backup + .hcd OK");
    await refreshWizardState();
  } catch (e) {
    out.textContent = e.message;
    toast(e.message, "err");
  }
}

async function runWizardProfile() {
  const out = $("wiz-out");
  out.classList.remove("hidden");
  try {
    const data = await api("/api/wizard/profile", {
      method: "POST",
      body: JSON.stringify({
        profile: $("wiz-profile").value,
        poll_rate_hz: Number($("wiz-rate").value),
        mock: state.mock,
      }),
    });
    out.textContent = JSON.stringify(data, null, 2);
    toast(`${data.profile} @ ${data.poll_rate_hz} Hz`);
    await refreshWizardState();
  } catch (e) {
    out.textContent = e.message;
    toast(e.message, "err");
  }
}

async function runWizardUnlockPerm() {
  const out = $("wiz-out");
  out.classList.remove("hidden");
  out.textContent = "Running external FIELD_RETURN unlock…";
  try {
    const data = await api("/api/wizard/unlock-permanent", {
      method: "POST",
      body: JSON.stringify({
        confirm_token: ($("wiz-unlock-confirm").value || "").trim(),
        mock: state.mock,
      }),
    });
    out.textContent = JSON.stringify(data, null, 2);
    toast(`FIELD_RETURN: ${data.hab_status || data.status}`);
    await refreshWizardState();
  } catch (e) {
    out.textContent = e.message;
    toast(e.message, "err");
  }
}

async function runWizardFlashSlotA() {
  const out = $("wiz-out");
  out.classList.remove("hidden");
  out.textContent = "Flashing suf-xip.bin + local .hcd to Slot A + SHA-256 verify + autonomous reboot…";
  try {
    const data = await api("/api/wizard/flash-slot-a", {
      method: "POST",
      body: JSON.stringify({
        confirm_token: ($("wiz-flash-confirm").value || "").trim(),
        auto_reboot: true,
        mock: state.mock,
      }),
    });
    out.textContent = JSON.stringify(data, null, 2);
    toast(data.hcd_injected ? "Slot A + Bluetooth .hcd OK!" : "Slot A Flash OK (USB)");
    await refreshWizardState();
  } catch (e) {
    out.textContent = e.message;
    toast(e.message, "err");
  }
}

async function boot() {
  initStaticDropdowns();
  wireEvents();
  $("btn-wiz-refresh").addEventListener("click", refreshWizardState);
  $("btn-wiz-ram-boot").addEventListener("click", runWizardRamBoot);
  $("btn-wiz-nor-backup").addEventListener("click", runWizardNorBackup);
  $("btn-wiz-profile").addEventListener("click", runWizardProfile);
  $("btn-wiz-unlock-perm").addEventListener("click", runWizardUnlockPerm);
  $("btn-wiz-flash-slot-a").addEventListener("click", runWizardFlashSlotA);
  await loadHealth();
  await scanDevices();
  await refreshWizardState();
  if (state.mock) {
    await loadConfig();
    await loadBtStatus();
    await loadAudioTelemetry();
  }
  await runWifiAudit();
  await loadHistory();
}

boot();
