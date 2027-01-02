// Joue les trois livraisons de La route aux pastèques depuis sa carte, avec de vraies touches et les vraies règles, met en pause, reprend et revient sur la carte. Sans fenêtre et sans son.
// Depuis un dossier où playwright-core est installé :   node pasteques.mjs <dossier du site> [dossier des images]
// CHROME=<chemin> choisit le navigateur ; LENT=1 passe le rendu au processeur ; LANGUE=en ; LIMITE=<secondes> borne la partie.
// Sans carte graphique, une image prend plusieurs secondes : le jeu avance au pas de ses règles et ne dessine que les images regardées. La fluidité n'est pas mesurée ici.
import { createRequire } from "node:module"; import http from "node:http"; import fs from "node:fs"; import path from "node:path";
const { chromium } = createRequire(path.join(process.cwd(), "x.js"))("playwright-core");
const [site, photos] = process.argv.slice(2).map(d => path.resolve(d)), en = process.env.LANGUE === "en", langue = en ? "en" : "fr", lent = !!process.env.LENT, limite = +(process.env.LIMITE || 500);
if (photos) fs.mkdirSync(photos, { recursive: true });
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
const ID = "pasteques", depart = Date.now(), contexte = await nav.newContext({ viewport: lent ? { width: 480, height: 300 } : { width: 1280, height: 800 }, locale: en ? "en-US" : "fr-FR" }), p = await contexte.newPage(), plaintes = []; p.setDefaultTimeout(limite * 1000); let etape = "galerie", minuterie, refus = 0;
p.on("pageerror", e => plaintes.push(e.message)); p.on("response", r => { if (r.status() >= 400) plaintes.push(r.status() + " " + new URL(r.url()).pathname); });
p.on("request", r => { const u = r.url(); if (!u.startsWith(origine) && !/^(data|blob):/.test(u)) plaintes.push("demande au dehors " + new URL(u).host); });
const peinte = async n => { await p.evaluate(() => { if (!__pasteques.fini) __pasteques.vue(0); __pasteques.peindre(); }); const i = await p.screenshot({ type: "png", timeout: 120000 }); if (photos) await p.screenshot({ path: path.join(photos, `${ID}-${langue}-${n}.jpg`), type: "jpeg", quality: 82, timeout: 120000 }); return i; };
const garder = async n => { if (photos) await p.screenshot({ path: path.join(photos, `${ID}-${langue}-${n}.jpg`), type: "jpeg", quality: 82, timeout: 120000 }); };
const ouvert = () => p.evaluate(() => window.ricochetEntrees.ouvert), attendre = o => p.waitForFunction(o => window.ricochetEntrees.ouvert === o, o, { polling: 100 });
// Le pilote lit la route comme un joueur la voit et dit quelles touches tenir. Le temps avance au pas du jeu jusqu'à ce qu'une touche doive changer. À l'arrivée, le frein reste tenu jusqu'au bout.
const rouler = (tenues, jusque) => p.evaluate(([tenues, jusque]) => {
  const P = __pasteques, Z = [[-20, -4], [-150, -148], [-131, -129], [-62, -46], [58, 69], [149, 163]], V = 12;
  for (let n = 0; n < 6000; n++) {
    const e = P.monde.etat, v = P.bord.v; if (P.fini || e[4] > jusque) return { fini: P.fini, x: e[4], v, duree: P.duree, touches: tenues };
    const A = 7 + .6 * Math.max(0, v), X = e[4] + A; let d = Math.atan2(P.routeZ(X) - e[6], A) - P.cap(); d = Math.atan2(Math.sin(d), Math.cos(d));
    const zone = Z.some(([a, b]) => e[4] > a - (v * v - 42) / 6 - 3 && e[4] < b), voulu = zone ? 6.5 : V, l = []; if (188 - e[4] < 12) l.push("KeyS"); else if (v < voulu) l.push("KeyW"); else if (v > voulu + .7) l.push("KeyS");
    const c = d * 2.2 - P.bord.volant * .8; if (c > .06) l.push("KeyD"); else if (c < -.06) l.push("KeyA"); if (l.sort().join() !== tenues.join()) return { touches: l, x: e[4], v, duree: P.duree }; P.pas(1 / 60); P.pas(1 / 60);
  }
  throw Error("le camion n'arrive pas, à " + P.monde.etat[4].toFixed(0) + " m");
}, [tenues, jusque]);
const tenues = new Set, tenir = async l => { for (const c of [...tenues]) if (!l.includes(c)) { await p.keyboard.up(c); tenues.delete(c); } for (const c of l) if (!tenues.has(c)) { await p.keyboard.down(c); tenues.add(c); } };
const conduire = async jusque => { for (let n = 0; n < 4000; n++) { const r = await rouler([...tenues].sort(), jusque); if (r.fini || r.x > jusque) return r; await tenir(r.touches); } throw Error("trop de gestes"); };
const conseil = () => p.locator("#conseil").textContent();
// Qui arrive trop vite dépasse les étals : le jeu dit de reculer, et la livraison se gagne encore.
const depasser = async () => {
  const pas = (test, quoi) => p.evaluate(([test, quoi]) => { const P = __pasteques, vu = (0, eval)("(" + test + ")"); for (let n = 0; n < 900; n++) { if (vu(P.monde.etat[4], P.bord.v, P.fini)) return P.fini; P.pas(1 / 60); } throw Error(quoi + " : x " + P.monde.etat[4].toFixed(1) + ", v " + P.bord.v.toFixed(2)); }, [test.toString(), quoi]);
  await conduire(174); await tenir(["KeyW"]); await pas(x => x > 203, "ne dépasse pas"); await tenir(["KeyS"]); await pas((x, v) => Math.abs(v) < .2, "ne s'arrête pas"); await pas((() => { let n = 0; return () => ++n > 60; }).toString().replace(/^/, "(").concat(")()"), "attente"); vrai(!await p.evaluate(() => __pasteques.fini), "livrée hors du marché"); const mot = await conseil(); vrai(mot === (en ? "Back up to the stalls" : "Recule jusqu’aux étals"), "conseil après les étals : " + mot);
  await tenir([]); await pas((() => { let n = 0; return () => ++n > 6; }).toString().replace(/^/, "(").concat(")()"), "attente"); await tenir(["KeyS"]); await pas(x => x < 196, "ne recule pas"); await tenir(["KeyW"]); await pas((x, v) => v > -.5, "ne freine pas en reculant"); await tenir(["Space"]); const fini = await pas((x, v, f) => !!f, "livraison jamais finie"); return { fini };
};
const jouer = async () => {
  await p.goto(`${origine}/ricochet/?lang=${langue}`); const carte = p.locator("#" + ID); vrai((await carte.locator("h3").textContent()) === (en ? "Melon Run" : "La route aux pastèques"), "le nom de la carte est faux");
  // « essai » donne seulement la main sur le temps. Le lien reste celui de la carte.
  await carte.evaluate(e => { const u = new URL(e.href); u.searchParams.set("essai", ""); e.href = u; }); await carte.click(); etape = "ouverture"; await p.waitForFunction(() => window.__pasteques?.pret || window.__erreur, null, { polling: 200 });
  vrai(!await p.evaluate(() => window.__erreur), "le jeu dit qu'il ne s'ouvre pas"); const pret = (Date.now() - depart) / 1000; await garder("ouverture"); await p.evaluate(() => __pasteques.geler(true));
  const livrees = []; await p.locator("#livraisons li:first-child button").click();
  for (const k of [1, 2, 3]) {
    etape = `livraison ${k}`; const avant = k === 1 ? await peinte("depart") : null; if (k === 1) { await conduire(-150); const part = await ecart(avant, await peinte("route")); vrai(part >= .05, `la route ne change presque rien à l'image (${(part * 100).toFixed(1)} %)`); }
    if (k === 2) { await conduire(0); await tenir([]); for (let tour = 1; tour <= 3; tour++) {
      etape = `pause ${tour}`; await p.keyboard.press("Escape"); await attendre(true); const t = await p.evaluate(() => { __pasteques.geler(false); return __pasteques.duree; }); await p.waitForTimeout(700); if (tour === 1) await garder("pause"); vrai(await p.evaluate(() => __pasteques.duree) === t, "le temps avance pendant la pause"); await p.evaluate(() => __pasteques.geler(true));
      etape = `reprise ${tour}`; await p.keyboard.press("Escape"); await attendre(false); await p.waitForTimeout(500); vrai(!await ouvert(), "la pause se rouvre toute seule"); } etape = "livraison 2 après la pause"; }
    const { fini } = k === 1 ? await depasser() : await conduire(Infinity); await tenir([]); vrai(fini?.bien, "livraison perdue : " + await p.locator("#resultat .detail").textContent()); const mot = await p.locator("#resultat h2").textContent(); vrai(mot === `${fini.n} ${en ? "melons delivered" : "pastèques livrées"}`, "résultat affiché : " + mot);
    livrees.push(`${fini.n} en ${fini.duree.toFixed(1)} s`); if (k === 1) await peinte("marche"); await p.locator("#apres").click();
  }
  etape = "étoiles"; const notes = await p.locator("#livraisons small").allTextContents(); vrai(notes.length === 3 && notes.every(n => n.startsWith("★")), "étoiles non gardées : " + notes.join()); await garder("etoiles");
  etape = "retour"; await p.locator("#livraisons li:first-child button").click(); await p.keyboard.press("Escape"); await attendre(true); await p.getByRole("button", { name: en ? "Back to games" : "Retour à la galerie" }).click();
  await p.waitForURL(u => /\/ricochet\/(index\.html)?$/.test(u.pathname)); const u = new URL(p.url()); vrai(u.hash === "#" + ID && u.searchParams.get("lang") === langue, "retour sur " + u.search + u.hash);
  vrai(await p.locator("#" + ID).evaluate(async e => { await new Promise(f => setTimeout(f, 400)); const b = e.getBoundingClientRect(); return b.top >= 0 && b.top < innerHeight; }), "la carte quittée n'est pas à l'écran"); vrai(!plaintes.length, plaintes.slice(0, 3).join(" ; "));
  console.log(`bon    ${ID}, ${langue} : ouvert en ${pret.toFixed(1)} s, trois livraisons gagnées au clavier, la première après avoir dépassé le marché et reculé, frein tenu à l'arrivée des deux autres (${livrees.join(", ")}), étoiles ${notes.join(" ")}, trois pauses et reprises, retour sur sa carte, ${((Date.now() - depart) / 1000).toFixed(0)} s en tout.`);
};
try { await Promise.race([jouer(), new Promise((_, non) => { minuterie = setTimeout(() => non(Error("limite de " + limite + " s atteinte")), limite * 1000); })]); }
catch (e) { refus++; console.log(`RATÉ   ${ID}, ${langue}, ${etape} : ${e.message.split("\n")[0]} ${plaintes.slice(0, 3).join(" ; ")}`); await garder("arret").catch(() => {}); }
finally { clearTimeout(minuterie); await contexte.close().catch(() => {}); }
await Promise.race([nav.close(), new Promise(f => setTimeout(f, 8000))]); serveur.close(); process.exit(refus ? 1 : 0);
