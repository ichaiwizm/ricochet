// Ouvre les pages du site dans Edge (ou Chrome) avec le moteur de dessin normal de la machine, jamais imposé.
// node ouvrir.mjs <site assemblé> <dossier des images> <page> [page…]
// Échoue si une page ne dessine rien, perd son dessin, montre une erreur ou voit un de ses programmes de dessin refusé.
// Les images passent aussi au journal si IMAGES=1. Aucune adresse extérieure n’est ouverte.
import { chromium } from "playwright-core";
import { spawn } from "node:child_process";
import { createServer } from "node:http";
import { existsSync, mkdirSync, mkdtempSync, writeFileSync } from "node:fs";
import { readFile } from "node:fs/promises";
import { tmpdir } from "node:os";
import { extname, join, resolve, sep } from "node:path";
const [site, images, ...pages] = process.argv.slice(2), racine = resolve(site);
if (!pages.length) throw Error("Donner au moins une page.");
mkdirSync(images, { recursive: true });
const types = { ".html": "text/html; charset=utf-8", ".js": "text/javascript", ".mjs": "text/javascript", ".css": "text/css", ".json": "application/json", ".wasm": "application/wasm", ".jpg": "image/jpeg", ".png": "image/png", ".webp": "image/webp", ".flac": "audio/flac", ".wav": "audio/wav", ".mp4": "video/mp4", ".txt": "text/plain; charset=utf-8" };
const serveur = createServer(async (q, r) => {
  const u = decodeURIComponent(new URL(q.url, "http://local").pathname).replace(/^\/ricochet/, ""), f = resolve(join(racine, u.endsWith("/") ? u + "index.html" : u));
  if (!f.startsWith(racine + sep)) return r.writeHead(404).end();
  try { const b = await readFile(f); r.writeHead(200, { "content-type": types[extname(f)] ?? "application/octet-stream", "content-length": b.length }).end(b); } catch { r.writeHead(404).end(); }
}).listen(0, "127.0.0.1");
await new Promise((f) => serveur.once("listening", f));
const origine = `http://127.0.0.1:${serveur.address().port}`, attendre = (ms) => new Promise((f) => setTimeout(f, ms));
const debut = performance.now(), dire = (...m) => console.log(((performance.now() - debut) / 1000).toFixed(1).padStart(6), ...m);

// Dans la page : compter les dessins, entendre une perte et lire la réponse du moteur pour chaque programme.
function relever() {
  const r = (window.__dessin = { dessins: 0, images: 0, perdu: false, refus: [], moteur: "" });
  addEventListener("webglcontextlost", () => { r.perdu = true; }, true);
  const natifs = [window.WebGL2RenderingContext, window.WebGLRenderingContext].filter(Boolean);
  for (const { prototype: P } of natifs) {
    for (const n of ["drawArrays", "drawElements", "drawArraysInstanced", "drawElementsInstanced"]) { const f = P[n]; if (f) P[n] = function (...a) { r.dessins++; if (!r.moteur || r.moteur === "dessin plat") { const d = this.getExtension("WEBGL_debug_renderer_info"); r.moteur = String(this.getParameter(d ? d.UNMASKED_RENDERER_WEBGL : this.RENDERER)); } return f.apply(this, a); }; }
    const lier = P.linkProgram; P.linkProgram = function (p) { lier.call(this, p); setTimeout(() => { if (!this.isContextLost() && this.isProgram(p) && !this.getProgramParameter(p, this.LINK_STATUS)) r.refus.push(String(this.getProgramInfoLog(p)).slice(0, 300)); }, 3000); };
  }
  // Les petits jeux plats dessinent sans carte graphique.
  const Plat = CanvasRenderingContext2D.prototype; for (const n of ["fill", "stroke", "fillRect", "drawImage"]) { const f = Plat[n]; Plat[n] = function (...a) { if (this.canvas.isConnected) { r.dessins++; r.moteur ||= "dessin plat"; } return f.apply(this, a); }; }
  const suite = requestAnimationFrame.bind(window); let avant = 0;
  const compter = () => { if (r.dessins > avant) { r.images++; avant = r.dessins; } suite(compter); }; suite(compter);
}
const navigateur = process.env.NAVIGATEUR ?? ["C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe", "C:/Program Files/Microsoft/Edge/Application/msedge.exe"].find(existsSync);
const port = 20000 + (process.pid % 20000);
// Lancé directement : les réglages habituels de Playwright changeraient le choix du moteur de dessin.
const enfant = spawn(navigateur, [`--remote-debugging-port=${port}`, `--user-data-dir=${mkdtempSync(join(tmpdir(), "dessin-"))}`, "--no-first-run", "--no-default-browser-check", "--mute-audio", "--window-size=1000,720", ...(process.env.PLUS?.split(" ") ?? []), "about:blank"], { stdio: "ignore" });
let nav, rates = 0;
try {
  for (let i = 0; i < 60 && !nav; i++) nav = await chromium.connectOverCDP(`http://127.0.0.1:${port}`, { timeout: 5000 }).catch(() => attendre(500));
  if (!nav) throw Error("Le navigateur ne répond pas");
  dire("Navigateur", nav.version());
  for (const nom of pages) {
    const page = await nav.contexts()[0].newPage(), erreurs = [], lus = [];
    page.on("pageerror", (e) => erreurs.push("page : " + e.message.slice(0, 300)));
    page.on("crash", () => erreurs.push("page arrêtée"));
    // Direct3D donne aussi de simples avertissements (« warning X3595 ») : ils ne sont pas des pannes.
    page.on("console", (m) => { const t = m.text(); if (m.type() === "error" || /error X\d{4}|Shader Error|CONTEXT_LOST|context lost/i.test(t)) erreurs.push(m.type() + " : " + t.slice(0, 400)); });
    await page.route("**/*", (x) => { const u = new URL(x.request().url()); return u.origin === origine || ["data:", "blob:"].includes(u.protocol) ? x.continue() : x.abort(); });
    await page.addInitScript(relever);
    const t0 = performance.now(), lire = () => Promise.race([attendre(20000), page.evaluate(() => ({ ...window.__dessin, attente: !!document.querySelector("#attente")?.checkVisibility?.({ opacityProperty: true, visibilityProperty: true }) })).catch(() => {})]);
    // Certains jeux attendent un bouton avant de dessiner leur monde : il est pressé dès qu’il est prêt.
    const bouton = () => page.evaluate(() => { const b = [...document.querySelectorAll("#commencer, #partir")].find((x) => x.checkVisibility()); if (b && !b.disabled) b.click(); return b ? (b.disabled ? "attend" : "cliqué") : ""; }).catch(() => "attend");
    let etat, premier = 0, entrer = false;
    await page.goto(origine + "/ricochet/" + nom, { waitUntil: "commit", timeout: 60000 }).catch((e) => erreurs.push(e.message.split("\n")[0]));
    // Prêt : le chargement n’est plus à l’écran et le jeu dessine. Puis TENIR secondes de plus.
    while (performance.now() - t0 < 120000 && !etat?.perdu) { etat = await lire() ?? etat; const b = premier ? "" : await bouton(); if (b === "cliqué") entrer = true; if (!premier && !b && etat?.images && !etat.attente) premier = performance.now(); if (premier && performance.now() - premier > (process.env.TENIR ?? 15) * 1000) break; await attendre(500); }
    const fichier = join(images, nom.replace(/\W+/g, "-") + ".jpg");
    const vue = await page.screenshot({ type: "jpeg", quality: 45, timeout: 120000 }).catch(() => dire("image refusée"));
    if (vue) writeFileSync(fichier, vue); else erreurs.push("aucune image de la page");
    if (!premier) erreurs.push("le jeu n’a pas fini de s’ouvrir"); if (etat?.perdu) erreurs.push("dessin perdu"); for (const x of etat?.refus ?? []) erreurs.push("programme refusé : " + x);
    if (erreurs.length) rates++;
    dire(erreurs.length ? "RATÉ" : "BON", nom, `| ouvert en ${premier ? ((premier - t0) / 1000).toFixed(1) + " s" : "jamais"}, ${etat?.images ?? 0} images dessinées${entrer ? ", partie lancée" : ""} | ${etat?.moteur || "moteur inconnu"}`); for (const e of new Set(erreurs)) console.log("       ", e);
    if (vue && process.env.IMAGES) { console.log("image> début " + nom); console.log(vue.toString("base64").match(/.{1,900}/g).map((l) => "image> " + l).join("\n")); console.log("image> fin"); }
    await Promise.race([page.close().catch(() => {}), attendre(10000)]);
  }
} catch (e) { rates++; dire("ÉCHEC", e.message); } finally { await Promise.race([nav?.close().catch(() => {}), attendre(5000)]); enfant.kill(); serveur.close(); }
dire(rates ? `${rates} page(s) à corriger.` : `${pages.length} page(s) dessinées sans erreur.`); process.exit(rates ? 1 : 0);
