// L'attente du Village, de la Maison des marées, du Renard et du Marteau : le but et les commandes se lisent pendant que le décor arrive, puis la partie s'ouvre. Sans fenêtre et sans son.
// Depuis un dossier où playwright-core est installé :   node clarte.mjs <dossier du site>      CHROME=<chemin> ; LENT=1 passe le rendu au processeur.
import { createRequire } from "node:module"; import http from "node:http"; import fs from "node:fs"; import path from "node:path";
const { chromium } = createRequire(path.join(process.cwd(), "x.js"))("playwright-core"), site = path.resolve(process.argv[2]), lent = !!process.env.LENT, LONG = 150000;
const TYPES = { ".html": "text/html; charset=utf-8", ".js": "text/javascript", ".mjs": "text/javascript", ".css": "text/css", ".json": "application/json", ".wasm": "application/wasm", ".webp": "image/webp", ".jpg": "image/jpeg", ".png": "image/png" };
let coupe = false, lacher, retenue;
const serveur = http.createServer(async (q, r) => {
  const n = decodeURIComponent(new URL(q.url, "http://x").pathname), f = path.join(site, n.slice(10));
  if (!n.startsWith("/ricochet/") || !f.startsWith(site + path.sep) || !fs.existsSync(f) || fs.statSync(f).isDirectory()) return r.writeHead(404).end();
  if (fs.statSync(f).size > 1e6 && !/\.m?js$/.test(f)) { await retenue; if (coupe) return r.destroy(); } // Le décor attend que l'écran ait été lu.
  r.writeHead(200, { "Content-Type": TYPES[path.extname(f)] ?? "application/octet-stream" }); fs.createReadStream(f).pipe(r);
}).listen(0, "127.0.0.1");
await new Promise(f => serveur.once("listening", f));
const nav = await chromium.launch({ headless: true, ...(process.env.CHROME ? { executablePath: process.env.CHROME } : { channel: "chrome" }), args: ["--mute-audio", "--ignore-gpu-blocklist", ...(lent ? ["--use-angle=swiftshader", "--enable-unsafe-swiftshader"] : [])] });
let fautes = 0; const dire = (quoi, bon, vu) => { if (!bon) fautes++; console.log(`${bon ? "bon   " : "RATÉ  "} ${quoi} : ${vu}`); };
const lu = p => p.evaluate(() => [...document.querySelectorAll("#attente #promesse,#attente #mains,#attente .but,#attente .geste")].filter(e => e.checkVisibility() && e.textContent.trim()).map(e => e.textContent.trim()));
const PAGES = [["Le village", "village/visite.html"], ["La Maison des marées", "village/marees.html?lieu=marees"], ["Le renard", "renard/visite.html"], ["Le marteau", "marteau/marteau.html"]].filter(([n]) => !process.env.SEUL || n === process.env.SEUL);
for (const [nom, adresse] of PAGES) for (const langue of ["fr", "en", "coupure"]) {
  if (langue === "coupure" && nom === "Le marteau") continue;
  const c = await nav.newContext({ viewport: { width: 640, height: 400 }, locale: langue === "en" ? "en-US" : "fr-FR" }), p = await c.newPage(); p.setDefaultTimeout(LONG); const debut = Date.now();
  coupe = langue === "coupure"; retenue = new Promise(f => { lacher = f; });
  try {
    await p.goto(`http://127.0.0.1:${serveur.address().port}/ricochet/${adresse}${adresse.includes("?") ? "&" : "?"}lang=${langue === "en" ? "en" : "fr"}`, { waitUntil: "commit" });
    await p.waitForFunction(() => [...document.querySelectorAll("#attente #mains,#attente .geste")].some(e => e.checkVisibility() && e.textContent.trim())); const mots = await lu(p);
    if (process.env.IMAGES) await p.screenshot({ path: path.join(process.env.IMAGES, `attente-${adresse.split("/")[0]}-${adresse.split(/[/.?]/)[1]}-${langue}.jpg`), type: "jpeg" });
    lacher();
    if (coupe) { await p.waitForFunction(() => document.querySelector("#attente a")?.checkVisibility()); const reste = await lu(p); dire(`${nom}, décor coupé`, mots.length > 0 && !reste.length, `« ${await p.textContent("#attente strong")} », but et touches retirés`); }
    else { await p.waitForFunction(() => { const a = document.querySelector("#attente"); return !a || !a.checkVisibility({ opacityProperty: true }); }); dire(`${nom}, ${langue}`, mots.length === 2, `« ${mots.join(" / ")} », ouvert en ${((Date.now() - debut) / 1000).toFixed(0)} s`); }
  } catch (e) { lacher(); dire(`${nom}, ${langue}`, false, e.message.split("\n")[0]); }
  await c.close();
}
await Promise.race([nav.close(), new Promise(f => setTimeout(f, 8000))]); serveur.close(); process.exit(fautes ? 1 : 0);
