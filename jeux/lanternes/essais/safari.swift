// Jouer une descente dans le moteur de Safari, sur Mac, sans rien afficher et sans son.
// Dans un terminal : node jouer.mjs --sans-ouvrir
// Dans un autre : swiftc -O essais/safari.swift -o /tmp/safari && /tmp/safari http://127.0.0.1:PORT essais images [2027-01-02]
// Avec une date : le ricochet de ce jour, puis le défi de son lien. Le presse-papiers du Mac n’est jamais touché.
import AppKit
import WebKit

let arguments = CommandLine.arguments
guard arguments.count > 3 else { print("safari <adresse> <dossier essais> <dossier images>"); exit(2) }
let adresse = arguments[1], essais = arguments[2], images = arguments[3], jour = arguments.count > 4 ? arguments[4] : nil
setvbuf(stdout, nil, _IOLBF, 0)
func lire(_ nom: String) -> String { try! String(contentsOfFile: essais + "/" + nom, encoding: .utf8) }
func attendre(_ s: Double) async { try? await Task.sleep(nanoseconds: UInt64(s * 1e9)) }

@MainActor final class Banc: NSObject, WKScriptMessageHandlerWithReply, WKNavigationDelegate {
    let vue: WKWebView, fenetre: NSWindow
    var monde = "", rates = 0, interrompue = false
    override init() {
        let c = WKWebViewConfiguration()
        c.websiteDataStore = .nonPersistent()
        c.mediaTypesRequiringUserActionForPlayback = .all
        fenetre = NSWindow(contentRect: NSRect(x: -9000, y: -9000, width: 1280, height: 800), styleMask: .borderless, backing: .buffered, defer: false)
        vue = WKWebView(frame: NSRect(x: 0, y: 0, width: 1280, height: 800), configuration: c)
        super.init()
        let guet = """
        window.plaintes=[];for(const k of ["error","warn"]){const f=console[k];console[k]=(...x)=>{plaintes.push(x.join(" ").slice(0,400));f(...x)}}
        addEventListener("error",e=>plaintes.push(String(e.message||e.target?.src).slice(0,300)),true);
        addEventListener("unhandledrejection",e=>plaintes.push(String(e.reason).slice(0,300)));
        addEventListener("webglcontextlost",()=>plaintes.push("image perdue"),true);
        window.ricochetPhoto=n=>webkit.messageHandlers.photo.postMessage(n);window.ricochetNote=()=>{};
        window.copies=[];Object.defineProperty(navigator,"clipboard",{value:{writeText:async t=>{copies.push(t)}}});
        """
        c.userContentController.addUserScript(WKUserScript(source: guet, injectionTime: .atDocumentStart, forMainFrameOnly: true))
        c.userContentController.addScriptMessageHandler(self, contentWorld: .page, name: "photo")
        fenetre.contentView = vue
        vue.navigationDelegate = self
        // Une page hors de l’écran s’endort : le moteur de Safari garde ici son horloge d’images.
        let s = NSSelectorFromString("_setWindowOcclusionDetectionEnabled:")
        if vue.responds(to: s), let f = vue.method(for: s) {
            typealias F = @convention(c) (AnyObject, Selector, Bool) -> Void
            unsafeBitCast(f, to: F.self)(vue, s, false)
        }
        fenetre.orderBack(nil)
    }
    func webViewWebContentProcessDidTerminate(_ v: WKWebView) { interrompue = true; print("\(monde) : la page s’est interrompue") }
    func userContentController(_ c: WKUserContentController, didReceive m: WKScriptMessage) async -> (Any?, String?) {
        await photo(m.body as? String ?? "image")
        return (true, nil)
    }
    func photo(_ nom: String) async {
        guard let i = try? await vue.takeSnapshot(configuration: nil), let t = i.tiffRepresentation,
              let d = NSBitmapImageRep(data: t)?.representation(using: .jpeg, properties: [.compressionFactor: 0.8]) else { return }
        let dossier = images
        try? FileManager.default.createDirectory(atPath: dossier, withIntermediateDirectories: true)
        try? d.write(to: URL(fileURLWithPath: dossier + "/" + nom + ".jpg"))
    }
    func js(_ s: String) async throws -> Any? { try await vue.callAsyncJavaScript(s, arguments: [:], in: nil, contentWorld: .page) }
    func jouer() async {
        guard let jour else { _ = await descendre("descente", "/?lang=fr&essai", "{}"); return }
        guard let lien = await descendre("jour", "/?lang=fr&essai&jour=\(jour)", "{soin:.5,nom:'jour-'}"), let trace = lien.components(separatedBy: "#").last, lien.contains("?jour=\(jour)#f=") else { rates += 1; print("Le lien du défi manque"); return }
        print("Lien de \(lien.count) caractères")
        _ = await descendre("défi", "/?lang=en&essai&jour=\(jour)#\(trace)", "{soin:1,nom:'defi-'}")
        let titre = try? await js("return document.getElementById('fin-titre').textContent") as? String
        if titre != "Challenge won" { rates += 1; print("Défi non gagné : \(titre ?? "")") }
    }
    /// Une descente entière ; rend le lien copié par « Défier un ami » quand la piste est celle d’un jour.
    func descendre(_ nom: String, _ chemin: String, _ reglages: String) async -> String? {
        monde = nom; let debut = Date()
        do {
            vue.load(URLRequest(url: URL(string: adresse + chemin)!))
            while true {
                await attendre(0.25)
                if let b = try? await js("return document.body.classList.contains('pret') && !!window.ricochetEssai") as? Bool, b { break }
                if interrompue || Date().timeIntervalSince(debut) > 90 { throw NSError(domain: "le jeu ne s’ouvre pas", code: 1) }
            }
            let ouverture = Date().timeIntervalSince(debut)
            _ = try await js(lire("page.js") + "\nreturn true")
            let r = try await js("return JSON.stringify(await ricochetDescente(\(reglages)))") as? String ?? ""
            let p = try await js("return plaintes.slice(0,5).join(' | ')") as? String ?? ""
            if !p.isEmpty { rates += 1 }
            print("\(nom) : ouvert en \(String(format: "%.1f", ouverture)) s. \(r)\(p.isEmpty ? "" : "\n  la page se plaint : " + p)")
            guard jour != nil else { return nil }
            _ = try await js("document.getElementById('defier').click(); await new Promise(f=>setTimeout(f,400)); return true")
            await photo(nom + "-lien")
            return try await js("return copies.at(-1) ?? null") as? String
        } catch {
            rates += 1
            let p = (try? await js("return plaintes.slice(0,5).join(' | ')+' '+document.querySelector('#attente')?.innerText")) as? String ?? ""
            print("Échec : \(error.localizedDescription) \(p)")
            return nil
        }
    }
}
let app = NSApplication.shared; app.setActivationPolicy(.prohibited)
Task { @MainActor in let b = Banc(); await b.jouer(); exit(b.rates > 0 ? 1 : 0) }
app.run()
