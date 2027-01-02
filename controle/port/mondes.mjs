// Ouvre les petits mondes depuis leur carte, joue leur partie écrite, met en pause, reprend et revient sur la même carte. Sans fenêtre et sans son.
// Depuis un dossier où playwright-core est installé :   node mondes.mjs <dossier du site> <dossier jeux/petits-mondes> [dossier des images]
// CHROME=<chemin> choisit le navigateur ; LENT=1 passe le rendu au processeur ; MONDES=comete,phare en choisit ; LANGUE=en ; LIMITE=<secondes> borne chaque monde. COURT=1 ouvre la carte, met en pause et revient, sans jouer la partie.
import { createRequire } from "node:module"; import http from "node:http"; import fs from "node:fs"; import path from "node:path";
const { chromium } = createRequire(path.join(process.cwd(), "x.js"))("playwright-core");
const [site, jeu, photos] = process.argv.slice(2).map(d => path.resolve(d)), langue = process.env.LANGUE === "en" ? "en" : "fr", limite = +(process.env.LIMITE || 180);
if (photos) fs.mkdirSync(photos, { recursive: true });
const lire = f => fs.readFileSync(path.join(jeu, f), "utf8"), mondes = JSON.parse(lire("scene/mondes.json")).mondes, choix = (process.env.MONDES || mondes.map(m => m.id).join()).split(",");
if (choix.some(c => !mondes.some(m => m.id === c))) throw Error("Monde inconnu.");
const TYPES = { ".html": "text/html; charset=utf-8", ".js": "text/javascript", ".mjs": "text/javascript", ".css": "text/css", ".json": "application/json", ".wasm": "application/wasm", ".webp": "image/webp", ".jpg": "image/jpeg", ".png": "image/png", ".wav": "audio/wav" };
const serveur = http.createServer((q, r) => {
  const n = decodeURIComponent(new URL(q.url, "http://x").pathname), f = path.join(site, n.slice(10) || "index.html");
  if (!n.startsWith("/ricochet/") || !f.startsWith(site + path.sep) || !fs.existsSync(f) || fs.statSync(f).isDirectory()) return r.writeHead(404).end();
  r.writeHead(200, { "Content-Type": TYPES[path.extname(f)] ?? "application/octet-stream" }); fs.createReadStream(f).pipe(r);
}).listen(0, "127.0.0.1");
await new Promise(f => serveur.once("listening", f));
const origine = `http://127.0.0.1:${serveur.address().port}`;
const nav = await chromium.launch({ headless: true, ...(process.env.CHROME ? { executablePath: process.env.CHROME } : { channel: "chrome" }), args: ["--mute-audio", "--ignore-gpu-blocklist", ...(process.env.LENT ? ["--use-angle=swiftshader", "--enable-unsafe-swiftshader"] : [])] });
const vrai = (x, quoi) => { if (!x) throw Error(quoi); };
let refus = 0;
for (const { id, noms } of mondes.filter(m => choix.includes(m.id))) {
  const contexte = await nav.newContext({ viewport: process.env.LENT ? { width: 640, height: 400 } : { width: 1280, height: 800 }, locale: langue === "en" ? "en-US" : "fr-FR" }), page = await contexte.newPage(), plaintes = [], depart = Date.now();
  page.setDefaultTimeout(limite * 1000); let etape = "galerie", minuterie;
  page.on("pageerror", e => plaintes.push(e.message)); page.on("response", r => { if (r.status() >= 400) plaintes.push(r.status() + " " + r.url()); });
  page.on("request", r => { const u = r.url(); if (!u.startsWith(origine) && !/^(data|blob):/.test(u)) plaintes.push("demande au dehors " + u); });
  const image = async n => { if (photos) await page.screenshot({ path: path.join(photos, `${id}-${n}.jpg`), type: "jpeg", quality: 82, timeout: 90000 }); };
  const jouer = async () => {
    await page.goto(`${origine}/ricochet/?lang=${langue}`);
    const carte = page.locator("#" + id); vrai((await carte.locator("h3").textContent()) === noms[langue === "en" ? 1 : 0], "le nom de la carte n'est pas celui du monde");
    // « essai » donne seulement la main sur le temps. Le lien reste celui de la carte.
    await carte.evaluate(e => { const u = new URL(e.href); u.searchParams.set("essai", ""); e.href = u; }); await carte.click(); etape = "ouverture";
    await page.waitForFunction(() => window.ricochetEssai || document.querySelector("#attente a:not([hidden])"));
    vrai(await page.evaluate(() => !!window.ricochetEssai), "le monde ne s'ouvre pas"); vrai((await page.title()).startsWith(noms[langue === "en" ? 1 : 0]), "titre de page faux");
    const ouvert = (Date.now() - depart) / 1000;
    await page.exposeFunction("ricochetPhoto", n => image(n)); await page.exposeFunction("ricochetNote", () => {});
    await page.evaluate(lire("essais/page.js")); await page.evaluate("(()=>{" + lire("essais/partie.js").replace("export ", "") + "\nwindow.ricochetPartie=partie;})()");
    if (!photos) await page.evaluate(() => { window.ricochetHote.photo = async () => {}; });
    etape = "partie";
    // Les parties écrites lisent les consignes françaises. En anglais, l'ouverture, la pause et le retour sont vérifiés.
    const r = langue === "fr" && !process.env.COURT ? await page.evaluate(t => window.ricochetPartie(window.ricochetEssai.m, t, window.ricochetHote), lire(`essais/parties/${id}.txt`)) : null;
    etape = "pause"; await page.evaluate(() => window.ricochetEssai.figer(false)); await page.locator("#vue").focus();
    await page.keyboard.press("Escape"); await page.waitForFunction(() => window.ricochetEntrees.ouvert); await image("pause");
    await page.keyboard.press("Escape"); await page.waitForFunction(() => !window.ricochetEntrees.ouvert);
    etape = "retour";
    // Avec le rendu au processeur, une image peut prendre plusieurs secondes. Le dessin s'arrête, le menu et son bouton restent ceux du jeu.
    if (process.env.LENT) await page.evaluate(() => window.ricochetEssai.figer(true));
    await page.keyboard.press("Escape"); await page.waitForFunction(() => window.ricochetEntrees.ouvert);
    await page.getByRole("button", { name: langue === "en" ? "Back to games" : "Retour à la galerie" }).click();
    await page.waitForURL(u => u.pathname === "/ricochet/"); const u = new URL(page.url());
    vrai(u.hash === "#" + id && u.searchParams.get("lang") === langue, "retour sur " + u.search + u.hash);
    vrai(await page.locator("#" + id).evaluate(e => { const b = e.getBoundingClientRect(); return b.top >= 0 && b.top < innerHeight; }), "la carte quittée n'est pas à l'écran");
    await page.waitForTimeout(400); await image("retour");
    vrai(!plaintes.length, plaintes.slice(0, 3).join(" ; "));
    console.log(`bon    ${id} : ouvert en ${ouvert.toFixed(1)} s, ${r ? `partie jouée en ${r.etapes} gestes, ` : ""}pause, reprise et retour sur sa carte, ${((Date.now() - depart) / 1000).toFixed(0)} s en tout.${r ? " " + r.titre : ""}`);
  };
  try { await Promise.race([jouer(), new Promise((_, non) => { minuterie = setTimeout(() => non(Error("limite de " + limite + " s atteinte")), limite * 1000); })]); }
  catch (e) { refus++; console.log(`RATÉ   ${id}, ${etape} : ${e.message.split("\n")[0]} ${plaintes.slice(0, 3).join(" ; ")}`); await image("arret").catch(() => {}); }
  finally { clearTimeout(minuterie); await contexte.close().catch(() => {}); }
}
await Promise.race([nav.close(), new Promise(f => setTimeout(f, 8000))]); serveur.close(); process.exit(refus ? 1 : 0);
