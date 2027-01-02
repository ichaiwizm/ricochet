// Joue Catastrophes et ouvre Chut depuis le site assemblé, dans le Chrome de la machine, sans fenêtre et sans son.
// Depuis le dépôt, playwright-core installé et le site assemblé :   node <chemin>/site.mjs [dossier du site, « site » par défaut] [dossier des images]
// Code 0 si tout passe. CHROME=<chemin> choisit un autre navigateur ; LENT=1 allonge les attentes et passe le rendu au processeur.
import { createRequire } from "node:module"; import http from "node:http"; import fs from "node:fs"; import path from "node:path";
const { chromium } = createRequire(path.join(process.cwd(), "x.js"))("playwright-core");
const SITE = path.resolve(process.argv[2] ?? "site"), IMAGES = process.argv[3] && path.resolve(process.argv[3]), LENT = process.env.LENT ? 4 : 1; if (IMAGES) fs.mkdirSync(IMAGES, { recursive: true });
const TYPES = { ".html": "text/html; charset=utf-8", ".js": "text/javascript", ".mjs": "text/javascript", ".css": "text/css", ".json": "application/json", ".wasm": "application/wasm", ".webp": "image/webp", ".jpg": "image/jpeg", ".png": "image/png", ".svg": "image/svg+xml" };
// Le site vit sous /ricochet/, comme en ligne : c'est là que Quitter ramène à la galerie.
const serveur = http.createServer((q, r) => { let f = decodeURIComponent(new URL(q.url, "http://x").pathname); if (!f.startsWith("/ricochet/")) return r.writeHead(404).end(); f = path.join(SITE, f.slice(10)); if (f !== SITE && !f.startsWith(SITE + path.sep) && f !== SITE + path.sep) return r.writeHead(403).end(); if (fs.existsSync(f) && fs.statSync(f).isDirectory()) f = path.join(f, "index.html"); if (!fs.existsSync(f)) return r.writeHead(404).end(); r.writeHead(200, { "Content-Type": TYPES[path.extname(f)] ?? "application/octet-stream" }); fs.createReadStream(f).pipe(r); }).listen(0, "127.0.0.1");
await new Promise(f => serveur.once("listening", f)); const BASE = `http://127.0.0.1:${serveur.address().port}/ricochet/`;
const nav = await chromium.launch({ headless: true, ...(process.env.CHROME ? { executablePath: process.env.CHROME } : { channel: "chrome" }), args: ["--mute-audio", ...(process.env.LENT ? ["--use-angle=swiftshader", "--enable-unsafe-swiftshader", "--ignore-gpu-blocklist"] : [])] });
const p = await (await nav.newContext({ viewport: { width: 1280, height: 720 }, locale: "fr-FR" })).newPage(); p.setDefaultTimeout(120000 * LENT);
let rates = 0; const erreurs = []; p.on("pageerror", e => erreurs.push(e.message));
const dire = (bon, quoi, detail = "") => { if (!bon) rates++; console.log((bon ? "bon    " : "RATÉ   ") + quoi + (detail ? " : " + detail : "")); };
const image = async n => { if (IMAGES) await p.screenshot({ path: path.join(IMAGES, n + ".jpg"), type: "jpeg", quality: 82, timeout: 240000 }); };
const pause = ms => p.waitForTimeout(ms);
const menu = () => p.evaluate(() => { for (const e of document.querySelectorAll("body > *")) { const d = e.shadowRoot?.querySelector("dialog"); if (d?.open) return [...d.querySelectorAll("footer button, button")].map(b => b.textContent); } return null; });
const entrer = async (jeu, suite = "") => { await p.goto(BASE); const carte = p.locator("#" + jeu).first(); await carte.waitFor(); if (suite) await carte.evaluate((e, s) => { const u = new URL(e.href); u.searchParams.set(s, ""); e.href = u; }, suite); await carte.evaluate(e => e.click()); await p.waitForURL(u => u.pathname.length > 12, { waitUntil: "load" }); };
const pauseEtRetour = async nom => {
  await p.keyboard.press("Escape"); await pause(600); const b = await menu(); dire(!!b, nom + ", Échap met en pause", b?.join(" | ")); await image(nom + "-pause");
  await p.keyboard.press("Escape"); await pause(600); dire(!(await menu()), nom + ", Échap reprend");
  await p.keyboard.press("Escape"); await pause(600); await p.getByRole("button", { name: /^(Quitter|Retour à la galerie|Quit|Back to games)$/ }).last().click(); await p.waitForURL(u => u.pathname === "/ricochet/"); dire(true, nom + ", retour à la galerie");
};
async function catastrophes() {
  await entrer("catastrophes"); await p.waitForFunction(() => window.__pret && document.querySelector("#attente").hidden, null, { polling: 300 }); await image("catastrophes-accueil"); dire(true, "Catastrophes s’ouvre");
  await p.locator("#jeu .accueil button").last().click(); await pause(700);
  // Une partie entière : choisir le défi, frapper la cible jusqu'à la planche de fin.
  const defi = async (rang, cible, charge, doitGagner) => {
    await p.locator(".carte").nth(rang - 1).click(); await pause(4500 * LENT);
    for (let coup = 0; coup < 8 && !(await p.evaluate(() => !!__jeu.regles.fin)); coup++) {
      const [x, y] = await p.evaluate(c => { const k = __jeu.contexte.camera, v = k.position.clone().set(...c).project(k); return [(v.x + 1) / 2 * innerWidth, (1 - v.y) / 2 * innerHeight]; }, cible);
      await p.mouse.move(x, y); await p.mouse.down(); await pause(charge); await p.mouse.up();
      await p.waitForFunction(n => !!__jeu.regles.fin || __jeu.regles.coups > n, coup, { polling: 250, timeout: 30000 * LENT }).catch(() => {});
      await p.waitForFunction(() => !!__jeu.regles.fin, null, { polling: 250, timeout: 7000 * LENT }).catch(() => {}); if (!coup) await image(`catastrophes-defi${rang}-coup`);
    }
    await p.waitForSelector(".planche"); await pause(900); const t = (await p.locator(".planche").innerText()).replace(/\s+/g, " "), nom = await p.evaluate(() => [...document.querySelectorAll(".planche [aria-label]")].map(e => e.getAttribute("aria-label")).slice(0, 2).join(", "));
    const gagne = /Réussi/i.test(nom + t); dire(gagne || !doitGagner, `Catastrophes, défi ${rang} joué jusqu’à sa fin`, nom); await image(`catastrophes-defi${rang}-fin`); await p.locator(".planche .rang button").first().click(); await pause(700);
  };
  await defi(1, [12.4, 6, 5.5], 1900, true); await defi(3, [-18, 2.5, -6], 1300, false);
  await p.locator(".planche .rang button").first().click(); await pause(1500); await pauseEtRetour("Catastrophes");
}
async function chut() {
  // « essai » fait seulement lire la position du joueur à la page ; les touches passent par le clavier.
  await entrer("chut", "essai"); await p.waitForFunction(() => window.__chut?.pret && !document.querySelector("#commencer").disabled, null, { polling: 300 }); await image("chut-ouverture"); dire(true, "Chut s’ouvre", await p.locator("#commencer").innerText());
  await p.locator("#commencer").click(); await pause(2500 * LENT); const ou = () => p.evaluate(() => __chut.vue().slice(0, 3)); const loin = (a, b) => Math.hypot(...a.map((x, i) => x - b[i]));
  let fait = 0; for (const touche of ["KeyW", "KeyD", "KeyS", "KeyA"]) { const avant = await ou(); await p.keyboard.down(touche); for (const fin = Date.now() + 4000 * LENT * LENT; Date.now() < fin && fait < .4;) { await pause(250); fait = Math.max(fait, loin(avant, await ou())); } await p.keyboard.up(touche); if (fait >= .4) break; }
  dire(fait >= .4, "Chut, le joueur marche au clavier", fait.toFixed(2) + " m"); await image("chut-marche"); await pauseEtRetour("Chut");
}
for (const f of [catastrophes, chut]) try { await f(); } catch (e) { dire(false, f.name, e.message.split("\n")[0]); await image(f.name + "-arret").catch(() => {}); }
dire(!erreurs.length, "aucune erreur dans les pages", erreurs.slice(0, 3).join(" ; ")); await nav.close(); serveur.close(); process.exit(rates ? 1 : 0);
