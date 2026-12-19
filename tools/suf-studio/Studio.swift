// SPDX-License-Identifier: MIT
import AppKit
import WebKit

@main
@MainActor
final class Studio: NSObject, NSApplicationDelegate, WKNavigationDelegate {
    private let child = Process()
    private let pipe = Pipe()
    private var window: NSWindow!
    private var web: WKWebView!
    private var port: Int?
    private var closing = false
    private let check = CommandLine.arguments.contains("--smoke")
    private var checkOK = false

    static func main() {
        let delegate = Studio()
        let app = NSApplication.shared
        app.delegate = delegate
        app.setActivationPolicy(delegate.check ? .accessory : .regular)
        withExtendedLifetime(delegate) { app.run() }
    }

    func applicationDidFinishLaunching(_ note: Notification) {
        let bar = NSMenu()
        let main = NSMenu()
        main.addItem(withTitle: "Salir de SUF Studio", action: #selector(NSApplication.terminate(_:)), keyEquivalent: "q")
        bar.addItem(withTitle: "SUF Studio", action: nil, keyEquivalent: "").submenu = main
        let edit = NSMenu(title: "Editar")
        edit.addItem(withTitle: "Copiar", action: #selector(NSText.copy(_:)), keyEquivalent: "c")
        edit.addItem(withTitle: "Pegar", action: #selector(NSText.paste(_:)), keyEquivalent: "v")
        edit.addItem(withTitle: "Seleccionar todo", action: #selector(NSText.selectAll(_:)), keyEquivalent: "a")
        bar.addItem(withTitle: "Editar", action: nil, keyEquivalent: "").submenu = edit
        NSApp.mainMenu = bar
        if !check { NSApp.activate(ignoringOtherApps: true) }
        var mock = check || CommandLine.arguments.contains("--mock")
        if !mock && !CommandLine.arguments.contains("--diagnose") {
            let choose = NSAlert()
            choose.messageText = "SUF Studio"
            choose.informativeText = "Puedes probar los controles sin conectar el mando. El diagnóstico solo permite consultar dispositivos. La instalación está desactivada."
            choose.addButton(withTitle: "Simular sin mando")
            choose.addButton(withTitle: "Diagnóstico USB")
            choose.addButton(withTitle: "Salir")
            switch choose.runModal() {
            case .alertFirstButtonReturn: mock = true
            case .alertSecondButtonReturn: break
            default: NSApp.terminate(nil); return
            }
        }

        let config = WKWebViewConfiguration()
        config.websiteDataStore = .nonPersistent()
        web = WKWebView(frame: NSRect(x: 0, y: 0, width: 1180, height: 760), configuration: config)
        web.navigationDelegate = self
        window = NSWindow(contentRect: web.frame, styleMask: [.titled,.closable,.miniaturizable,.resizable],
                          backing: .buffered, defer: false)
        window.title = mock ? "SUF Studio · Simulación" : "SUF Studio · Diagnóstico USB"
        window.isReleasedWhenClosed = false
        window.contentView = web
        window.center()
        if !check { window.makeKeyAndOrderFront(nil) }

        child.executableURL = Bundle.main.resourceURL!.appendingPathComponent("engine/SUF Studio")
        child.arguments = ["--desktop", "--no-browser"] + (mock ? ["--mock"] : [])
        child.standardOutput = pipe
        child.terminationHandler = { _ in
            DispatchQueue.main.async { self.fail("El servicio local de Studio se ha detenido.") }
        }
        do { try child.run() } catch { fail(error.localizedDescription); return }
        let reader = pipe.fileHandleForReading
        DispatchQueue.global().async {
            let line = reader.availableData
            let value = String(data: line, encoding: .utf8)?.trimmingCharacters(in: .whitespacesAndNewlines)
            DispatchQueue.main.async {
                guard !self.closing, self.child.isRunning, let port = Int(value ?? ""), (1...65535).contains(port)
                    else { self.fail("No se pudo iniciar el servicio local."); return }
                self.port = port
                self.web.load(URLRequest(url: URL(string: "http://127.0.0.1:\(port)/")!))
            }
        }
        DispatchQueue.main.asyncAfter(deadline: .now()+25) {
            if self.port == nil || self.check { self.fail("Se agotó el tiempo de inicio.") }
        }
    }

    func webView(_ view: WKWebView, decidePolicyFor action: WKNavigationAction,
                 decisionHandler: @escaping (WKNavigationActionPolicy) -> Void) {
        let url = action.request.url
        decisionHandler(url?.scheme == "http" && url?.host == "127.0.0.1" && url?.port == port ? .allow : .cancel)
    }

    func webView(_ view: WKWebView, didFailProvisionalNavigation navigation: WKNavigation!, withError error: Error) {
        fail(error.localizedDescription)
    }

    func webView(_ view: WKWebView, didFinish navigation: WKNavigation!) {
        if check { checkPage() }
    }

    private func checkPage() {
        let probe = """
            document.getElementById('mock-toggle')?.checked &&
            document.getElementById('env-badge')?.textContent.includes('0.5.0-alpha') &&
            document.getElementById('tel-fw')?.textContent === '0.5.0' &&
            document.getElementById('panel-inputs')?.classList.contains('active') &&
            !document.getElementById('input-toggle')?.disabled &&
            (() => {
                const b = document.getElementById('usb-test')
                if (!b || b.disabled) return false
                if (!b.dataset.tested) { b.dataset.tested='1'; b.click(); document.getElementById('mac-test').click(); return false }
                return document.getElementById('mac-result').textContent.includes('48000 Hz') &&
                  document.getElementById('usb-status').textContent.includes('[SIM]') &&
                  document.querySelectorAll('#usb-summary li').length === 8 &&
                  document.getElementById('usb-summary').textContent.includes('0 – 255')
            })()
            """
        web.evaluateJavaScript(probe) { result, _ in
            if result as? Bool == true {
                self.checkOK = true
                print("WKWebView simulation, loopback, audio and direct HID fixtures and firmware telemetry OK")
                NSApp.terminate(nil)
            } else {
                DispatchQueue.main.asyncAfter(deadline: .now()+0.2) { self.checkPage() }
            }
        }
    }

    private func fail(_ message: String) {
        guard !closing else { return }
        closing = true
        if check { print("FAIL: \(message)") }
        else {
            let alert = NSAlert()
            alert.messageText = message
            alert.runModal()
        }
        NSApp.terminate(nil)
    }

    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool { true }
    func applicationWillTerminate(_ note: Notification) {
        closing = true
        if child.isRunning { child.terminate(); child.waitUntilExit() }
        if check && !checkOK { exit(1) }
    }
}
