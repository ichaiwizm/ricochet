// Ouvre Le convoi depuis sa carte, entre en jeu, regarde, avance, tire, met en pause, reprend et revient à la galerie. Sans fenêtre et sans son.
// Depuis un dossier où playwright-core est installé :   node convoi.mjs <dossier du site> [dossier des images]
// CHROME=<chemin> choisit le navigateur ; LENT=1 passe le rendu au processeur ; LANGUE=en ; LIMITE=<secondes> borne l'essai.
// Les gestes sont de vraies touches et la souris. « essai » laisse seulement lire l'état de la partie.
import { createRequire } from "node:module"; import http from "node:http"; import fs from "node:fs"; import path from "node:path";
const { chromium } = createRequire(path.join(process.cwd(), "x.js"))("playwright-core");
const [site, photos] = process.argv.slice(2).map(d => path.resolve(d)), en = process.env.LANGUE === "en", limite = +(process.env.LIMITE || 300);
if (photos) fs.mkdirSync(photos, { recursive: true });
const TYPES = { ".html": "text/html; charset=utf-8", ".js": "text/javascript", ".mjs": "text/javascript", ".css": "text/css", ".json": "application/json", ".wasm": "application/wasm", ".webp": "image/webp", ".jpg": "image/jpeg", ".png": "image/png" };
const serveur = http.createServer((q, r) => {
  const n = decodeURIComponent(new URL(q.url, "http://x").pathname), f = path.join(site, n.slice(10) || "index.html");
  if (!n.startsWith("/ricochet/") || !f.startsWith(site + path.sep) || !fs.existsSync(f) || fs.statSync(f).isDirectory()) return r.writeHead(404).end();
  r.writeHead(200, { "Content-Type": TYPES[path.extname(f)] ?? "application/octet-stream" }); fs.createReadStream(f).pipe(r);
}).listen(0, "127.0.0.1");
await new Promise(f => serveur.once("listening", f));
const origine = `http://127.0.0.1:${serveur.address().port}`, depart = Date.now(), vrai = (x, quoi) => { if (!x) throw Error(quoi); };
const dire = t => console.log(((Date.now() - depart) / 1000).toFixed(0).padStart(4) + " s  " + t);
const nav = await chromium.launch({ headless: true, ...(process.env.CHROME ? { executablePath: process.env.CHROME } : { channel: "chrome" }), args: ["--mute-audio", "--ignore-gpu-blocklist", ...(process.env.LENT ? ["--use-angle=swiftshader", "--enable-unsafe-swiftshader"] : [])] });
const p = await (await nav.newContext({ viewport: process.env.LENT ? { width: 480, height: 300 } : { width: 1280, height: 720 }, locale: en ? "en-US" : "fr-FR" })).newPage(), plaintes = [];
p.setDefaultTimeout(limite * 1000); let etape = "galerie", code = 0, minuterie;
p.on("pageerror", e => plaintes.push(e.message)); p.on("response", r => { if (r.status() >= 400) plaintes.push(r.status() + " " + new URL(r.url()).pathname); });
p.on("request", r => { const u = r.url(); if (!u.startsWith(origine) && !/^(data|blob):/.test(u)) plaintes.push("demande au dehors " + new URL(u).host); });
const image = async n => { if (photos) await p.screenshot({ path: path.join(photos, (en ? "en-" : "fr-") + n + ".jpg"), type: "jpeg", quality: 82, timeout: 120000 }); };
const lire = () => p.evaluate(() => { const e = __convoi.e; return { oeil: [...e.oeil], vers: [...e.vers], duree: e.duree, balles: e.balles, tirs: e.tirs, phase: e.phase, objet: e.objet }; });
const ecart = (a, b) => Math.hypot(...a.map((x, i) => x - b[i])), menu = () => p.evaluate(() => window.ricochetEntrees.ouvert);
/** Tient une touche jusqu'à ce que l'effet se voie dans la partie. */
const tenir = async (touche, fait, quoi) => { const a = await lire(); await p.keyboard.down(touche); let b; try { for (const fin = Date.now() + 60000; ;) { await p.waitForTimeout(200); b = await lire(); if (fait(a, b)) break; vrai(Date.now() < fin, quoi); } } finally { await p.keyboard.up(touche); } return b; };
const jouer = async () => {
  await p.goto(`${origine}/ricochet/?lang=${en ? "en" : "fr"}`);
  const carte = p.locator("#convoi"); vrai((await carte.locator("h3").textContent()) === (en ? "The Convoy" : "Le convoi"), "le nom de la carte est faux");
  await carte.evaluate(e => { const u = new URL(e.href); u.searchParams.set("essai", ""); e.href = u; }); await carte.evaluate(e => e.click());
  etape = "ouverture"; await p.waitForFunction(() => window.__convoi?.pret || window.__erreur, null, { polling: 300 });
  const faute = await p.evaluate(() => window.__erreur); vrai(!faute, "le jeu ne s'ouvre pas : " + faute);
  vrai((await p.locator("#commencer").textContent()) === (en ? "Start" : "Commencer"), "le bouton n'est pas dans la bonne langue"); await image("ouverture"); dire("Le convoi est ouvert.");
  etape = "entrée en jeu"; await p.locator("#commencer").evaluate(e => e.click()); await p.waitForFunction(() => __convoi.e?.duree > .3, null, { polling: 200 });
  vrai(await p.locator("#ouverture").evaluate(e => e.hidden || getComputedStyle(e).display === "none" || getComputedStyle(e).visibility === "hidden" || +getComputedStyle(e).opacity < .05), "l'écran d'ouverture reste devant le jeu"); await image("en-jeu"); dire("La partie avance.");
  etape = "regard"; await tenir("ArrowRight", (a, b) => ecart(a.vers, b.vers) > .05, "la flèche ne tourne pas le regard"); dire("Le regard tourne.");
  etape = "marche"; await tenir("KeyW", (a, b) => ecart(a.oeil, b.oeil) > .3, "la touche n'avance pas"); dire("Le joueur avance.");
  etape = "tir"; const t = await tenir("KeyE", (a, b) => b.tirs > a.tirs, "le coup ne part pas"); await image("tir"); dire(`Le coup part, ${t.balles} balles restent.`);
  etape = "pause"; await p.keyboard.press("Escape"); await p.waitForFunction(() => window.ricochetEntrees.ouvert); await p.waitForTimeout(600); const a = (await lire()).duree; await image("pause"); await p.waitForTimeout(1500); vrai((await lire()).duree === a, "la pause n'arrête pas la partie");
  await p.keyboard.press("Escape"); await p.waitForFunction(() => !window.ricochetEntrees.ouvert); await p.waitForFunction(d => __convoi.e.duree > d, a, { polling: 200 }); dire("La pause arrête tout, puis la partie reprend.");
  await p.waitForTimeout(1500); vrai(!await menu(), "la pause se rouvre toute seule");
  etape = "retour"; await p.keyboard.press("Escape"); await p.waitForFunction(() => window.ricochetEntrees.ouvert); await p.getByRole("button", { name: en ? "Back to games" : "Retour à la galerie" }).evaluate(e => e.click());
  await p.waitForURL(u => /^\/ricochet\/(index\.html)?$/.test(u.pathname)); vrai(new URL(p.url()).searchParams.get("lang") === (en ? "en" : "fr") || !en, "la galerie ne garde pas l'anglais");
  vrai(await p.locator("#convoi").evaluate(async e => { await new Promise(f => setTimeout(f, 400)); const b = e.getBoundingClientRect(); return b.top >= 0 && b.top < innerHeight; }), "la carte quittée n'est pas à l'écran"); await image("retour");
  vrai(!plaintes.length, plaintes.slice(0, 3).join(" ; ")); dire("bon    Le convoi : ouverture, jeu, pause, reprise et retour sur sa carte.");
};
try { await Promise.race([jouer(), new Promise((_, non) => { minuterie = setTimeout(() => non(Error("limite de " + limite + " s atteinte")), limite * 1000); })]); }
catch (e) { code = 1; dire(`RATÉ   Le convoi, ${etape} : ${e.message.split("\n")[0]} ${plaintes.slice(0, 3).join(" ; ")}`); await image("arret").catch(() => {}); }
clearTimeout(minuterie); await Promise.race([nav.close(), new Promise(f => setTimeout(f, 8000))]); serveur.close(); process.exit(code);
