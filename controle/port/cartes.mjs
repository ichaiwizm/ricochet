// Ouvre des jeux depuis leur carte, entre en jeu, bouge, met trois fois en pause, reprend et revient sur la carte. Sans fenêtre et sans son.
// Depuis un dossier où playwright-core est installé :   node cartes.mjs <dossier du site> [dossier des images]
// CHROME=<chemin> choisit le navigateur ; LENT=1 passe le rendu au processeur ; JEUX=village,ruelle en choisit ; LANGUE=en ; LIMITE=<secondes> borne chaque jeu.
// Aucun mode d'essai : la page est celle du public, les gestes sont de vraies touches, l'image seule dit si le jeu avance.
import { createRequire } from "node:module"; import http from "node:http"; import fs from "node:fs"; import path from "node:path";
const { chromium } = createRequire(path.join(process.cwd(), "x.js"))("playwright-core");
const [site, photos] = process.argv.slice(2).map(d => path.resolve(d)), en = process.env.LANGUE === "en", langue = en ? "en" : "fr", lent = !!process.env.LENT, limite = +(process.env.LIMITE || 240);
if (photos) fs.mkdirSync(photos, { recursive: true });
const JEUX = {
  village: { noms: ["Le Village des marées", "The Tidal Village"], pret: () => { const b = document.querySelector("#barre"); return !!b && !b.hidden; }, panne: "#attente a:not([hidden])", touche: "KeyW" },
  ruelle: { noms: ["La ruelle du port", "The Harbour Lane"], pret: () => { const b = document.querySelector("#barre"); return !!b && !b.hidden; }, panne: "#attente a:not([hidden])", touche: "KeyW" },
  renard: { noms: ["Le renard qui boude", "The Sulking Fox"], pret: () => { const b = document.querySelector("#barre"); return !!b && !b.hidden; }, panne: "#attente a:not([hidden])", touche: "KeyW" },
  chut: { noms: ["Chut", "Hush"], pret: () => { const b = document.querySelector("#commencer"); return !!b && !b.disabled; }, bouton: "#commencer", touche: "KeyW" },
  // Un trait de haut en bas coupe la pastèque : le premier défi doit se gagner, puis le deuxième s'ouvre.
  atelier: { noms: ["L’atelier", "The Workshop"], pret: () => { const b = document.querySelector("#commencer"); return !!b && !b.disabled; }, bouton: "#commencer", touche: "ArrowLeft", avant: async (p, garder, lent) => {
    const { width: l, height: h } = p.viewportSize(), x = l * .504; await p.mouse.move(x, h * .22); await p.mouse.down(); await p.mouse.move(x, h * .6, { steps: lent ? 6 : 16 }); await p.waitForTimeout(lent ? 600 : 60); await p.mouse.up();
    await p.waitForFunction(() => { const r = document.querySelector("#resultat"); return r && !r.hidden; }, null, { polling: 200 }); await garder("defi1");
    const mot = await p.locator("#resultat h2").textContent(); if (!/^(Parfait|Réussi|Perfect|Done)/.test(mot)) throw Error("premier défi : " + mot);
    await p.locator("#apres").click(); await p.waitForTimeout(lent ? 4000 : 1500); } },
  // Le bandeau de l'accueil : la descente du jour s'ouvre dans la même page que La descente aux lanternes.
  jour: { retour: "lanternes", pret: () => document.body.classList.contains("pret"), bouton: "#partir", touche: "KeyW" },
  lanternes: { noms: ["La descente aux lanternes", "Lantern Run"], pret: () => document.body.classList.contains("pret"), bouton: "#partir", touche: "KeyW" },
};
const choix = (process.env.JEUX || Object.keys(JEUX).join()).split(","); if (choix.some(c => !JEUX[c])) throw Error("Jeu inconnu.");
const TYPES = { ".html": "text/html; charset=utf-8", ".js": "text/javascript", ".mjs": "text/javascript", ".css": "text/css", ".json": "application/json", ".wasm": "application/wasm", ".webp": "image/webp", ".jpg": "image/jpeg", ".png": "image/png", ".wav": "audio/wav" };
const serveur = http.createServer((q, r) => {
  const n = decodeURIComponent(new URL(q.url, "http://x").pathname), f = path.join(site, n.slice(10) || "index.html");
  if (!n.startsWith("/ricochet/") || !f.startsWith(site + path.sep) || !fs.existsSync(f) || fs.statSync(f).isDirectory()) return r.writeHead(404).end();
  r.writeHead(200, { "Content-Type": TYPES[path.extname(f)] ?? "application/octet-stream" }); fs.createReadStream(f).pipe(r);
}).listen(0, "127.0.0.1");
await new Promise(f => serveur.once("listening", f));
const origine = `http://127.0.0.1:${serveur.address().port}`, vrai = (x, quoi) => { if (!x) throw Error(quoi); };
const nav = await chromium.launch({ headless: true, ...(process.env.CHROME ? { executablePath: process.env.CHROME } : { channel: "chrome" }), args: ["--mute-audio", "--ignore-gpu-blocklist", ...(lent ? ["--use-angle=swiftshader", "--enable-unsafe-swiftshader"] : [])] });
const balance = await (await nav.newContext()).newPage();
/** Part des points qui changent nettement entre deux images. */
const ecart = (a, b) => balance.evaluate(async ([a, b]) => {
  const lire = async d => { const i = await createImageBitmap(await (await fetch("data:image/png;base64," + d)).blob()), c = new OffscreenCanvas(160, 100), x = c.getContext("2d"); x.drawImage(i, 0, 0, 160, 100); return x.getImageData(0, 0, 160, 100).data; };
  const [p, q] = [await lire(a), await lire(b)]; let n = 0; for (let i = 0; i < p.length; i += 4) if (Math.abs(p[i] - q[i]) + Math.abs(p[i + 1] - q[i + 1]) + Math.abs(p[i + 2] - q[i + 2]) > 24) n++; return n / (p.length / 4);
}, [a.toString("base64"), b.toString("base64")]);
let refus = 0;
for (const id of choix) {
  const jeu = JEUX[id], depart = Date.now(), contexte = await nav.newContext({ viewport: lent ? { width: 480, height: 300 } : { width: 1280, height: 800 }, locale: en ? "en-US" : "fr-FR" }), p = await contexte.newPage(), plaintes = [];
  p.setDefaultTimeout(limite * 1000); let etape = "galerie", minuterie;
  p.on("pageerror", e => plaintes.push(e.message)); p.on("response", r => { if (r.status() >= 400) plaintes.push(r.status() + " " + new URL(r.url()).pathname); });
  p.on("request", r => { const u = r.url(); if (!u.startsWith(origine) && !/^(data|blob):/.test(u)) plaintes.push("demande au dehors " + new URL(u).host); });
  const vue = () => p.screenshot({ type: "png", timeout: 120000 }), garder = async n => { if (photos) await p.screenshot({ path: path.join(photos, `${id}-${langue}-${n}.jpg`), type: "jpeg", quality: 82, timeout: 120000 }); };
  const ouvert = () => p.evaluate(() => window.ricochetEntrees.ouvert), attendre = o => p.waitForFunction(o => window.ricochetEntrees.ouvert === o, o, { polling: 100 });
  const jouer = async () => {
    await p.goto(`${origine}/ricochet/?lang=${langue}`);
    const carte = p.locator("#" + id); vrai(!jeu.noms || (await carte.locator("h3").textContent()) === jeu.noms[en ? 1 : 0], "le nom de la carte est faux"); await carte.click();
    etape = "ouverture"; await p.waitForURL(u => !/\/ricochet\/(index\.html)?$/.test(u.pathname));
    await p.waitForFunction(([pret, panne]) => (0, eval)("(" + pret + ")")() || panne && document.querySelector(panne), [jeu.pret.toString(), jeu.panne ?? null], { polling: 200 });
    vrai(!jeu.panne || !await p.locator(jeu.panne).count(), "le jeu dit qu'il ne s'ouvre pas"); const pret = (Date.now() - depart) / 1000; await garder("ouverture");
    etape = "entrée en jeu"; if (jeu.bouton) await p.locator(jeu.bouton).click(); await p.waitForTimeout(lent ? 4000 : 1500); if (await ouvert()) throw Error("la pause s'ouvre seule à l'entrée");
    if (jeu.avant) { etape = "premier défi"; await jeu.avant(p, garder, lent); }
    etape = "geste"; const a = await vue(); await p.keyboard.down(jeu.touche); let bouge = 0; for (const fin = Date.now() + (lent ? 60000 : 12000); bouge < .05 && Date.now() < fin;) { await p.waitForTimeout(400); bouge = await ecart(a, await vue()); } await p.keyboard.up(jeu.touche); vrai(bouge >= .05, `la touche ne change presque rien à l'image (${(bouge * 100).toFixed(1)} %)`); await garder("jeu");
    for (let tour = 1; tour <= 3; tour++) {
      etape = `pause ${tour}`; await p.keyboard.press("Escape"); await attendre(true); await p.waitForTimeout(lent ? 2500 : 700);
      if (tour === 1) { const x = await vue(); await garder("pause"); await p.waitForTimeout(1200); const fige = await ecart(x, await vue()); vrai(fige < .004, `l'image bouge encore pendant la pause (${(fige * 100).toFixed(1)} %)`); }
      etape = `reprise ${tour}`; await p.keyboard.press("Escape"); await attendre(false); await p.waitForTimeout(lent ? 4000 : 1800); vrai(!await ouvert(), "la pause se rouvre toute seule");
    }
    etape = "retour"; await p.keyboard.press("Escape"); await attendre(true); await p.getByRole("button", { name: en ? "Back to games" : "Retour à la galerie" }).evaluate(e => e.click());
    await p.waitForURL(u => /\/ricochet\/(index\.html)?$/.test(u.pathname)); const u = new URL(p.url()); vrai(u.hash === "#" + (jeu.retour ?? id) && u.searchParams.get("lang") === langue, "retour sur " + u.search + u.hash);
    vrai(await p.locator("#" + (jeu.retour ?? id)).evaluate(async e => { await new Promise(f => setTimeout(f, 400)); const b = e.getBoundingClientRect(); return b.top >= 0 && b.top < innerHeight; }), "la carte quittée n'est pas à l'écran");
    vrai(!plaintes.length, plaintes.slice(0, 3).join(" ; "));
    console.log(`bon    ${id}, ${langue} : ouvert en ${pret.toFixed(1)} s, geste vu à l'image (${(bouge * 100).toFixed(0)} %), trois pauses et reprises, retour sur sa carte, ${((Date.now() - depart) / 1000).toFixed(0)} s en tout.`);
  };
  try { await Promise.race([jouer(), new Promise((_, non) => { minuterie = setTimeout(() => non(Error("limite de " + limite + " s atteinte")), limite * 1000); })]); }
  catch (e) { refus++; console.log(`RATÉ   ${id}, ${langue}, ${etape} : ${e.message.split("\n")[0]} ${plaintes.slice(0, 3).join(" ; ")}`); await garder("arret").catch(() => {}); }
  finally { clearTimeout(minuterie); await contexte.close().catch(() => {}); }
}
await Promise.race([nav.close(), new Promise(f => setTimeout(f, 8000))]); serveur.close(); process.exit(refus ? 1 : 0);
