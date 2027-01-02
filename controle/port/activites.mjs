// Joue Catastrophes et ouvre Chut depuis le site assemblé, dans le Chrome de la machine, sans fenêtre et sans son.
// Depuis le dépôt, playwright-core installé et le site assemblé :   node <chemin>/site.mjs [dossier du site, « site » par défaut] [dossier des images]
// Code 0 si tout passe. CHROME=<chemin> choisit un autre navigateur ; LENT=1 passe le rendu au processeur. ACTIVITE=catastrophes ou ACTIVITE=chut n'en joue qu'une.
// Une image de Catastrophes n'avance le jeu que de 0,05 s au plus : à une image par seconde, une chute de dix secondes en prendrait deux cents.
// Entre deux images, le banc appelle donc le pas du jeu lui-même (1/60 s). Le tir, le choix du défi, la pause et la sortie restent de vrais gestes de souris et de clavier.
// NORMAL=1 laisse le jeu à sa vitesse, sans pas ajouté : pour une machine avec carte graphique.
// LANGUE=en joue en anglais.
// LIMITE=<secondes> borne chaque activité (540 par défaut) ; au-delà, le banc dit où il en était et s'arrête.
import { createRequire } from "node:module"; import http from "node:http"; import fs from "node:fs"; import path from "node:path";
const { chromium } = createRequire(path.join(process.cwd(), "x.js"))("playwright-core");
const SITE = path.resolve(process.argv[2] ?? "site"), IMAGES = process.argv[3] && path.resolve(process.argv[3]), ACTIVITE = process.env.ACTIVITE ?? "", LIMITE = +(process.env.LIMITE || 540); if (ACTIVITE && !["catastrophes", "chut"].includes(ACTIVITE)) throw Error("ACTIVITE : catastrophes ou chut."); if (IMAGES) fs.mkdirSync(IMAGES, { recursive: true });
const TYPES = { ".html": "text/html; charset=utf-8", ".js": "text/javascript", ".mjs": "text/javascript", ".css": "text/css", ".json": "application/json", ".wasm": "application/wasm", ".webp": "image/webp", ".jpg": "image/jpeg", ".png": "image/png", ".svg": "image/svg+xml" };
// Le site vit sous /ricochet/, comme en ligne : c'est là que Quitter ramène à la galerie.
const serveur = http.createServer((q, r) => { let f = decodeURIComponent(new URL(q.url, "http://x").pathname); if (!f.startsWith("/ricochet/")) return r.writeHead(404).end(); f = path.join(SITE, f.slice(10)); if (f !== SITE && !f.startsWith(SITE + path.sep) && f !== SITE + path.sep) return r.writeHead(403).end(); if (fs.existsSync(f) && fs.statSync(f).isDirectory()) f = path.join(f, "index.html"); if (!fs.existsSync(f)) return r.writeHead(404).end(); r.writeHead(200, { "Content-Type": TYPES[path.extname(f)] ?? "application/octet-stream" }); fs.createReadStream(f).pipe(r); }).listen(0, "127.0.0.1");
await new Promise(f => serveur.once("listening", f)); const BASE = `http://127.0.0.1:${serveur.address().port}/ricochet/`;
const nav = await chromium.launch({ headless: true, ...(process.env.CHROME ? { executablePath: process.env.CHROME } : { channel: "chrome" }), args: ["--mute-audio", ...(process.env.LENT ? ["--use-angle=swiftshader", "--enable-unsafe-swiftshader", "--ignore-gpu-blocklist"] : [])] });
const p = await (await nav.newContext({ viewport: { width: 640, height: 360 }, locale: process.env.LANGUE === "en" ? "en-US" : "fr-FR" })).newPage(); p.setDefaultTimeout(60000);
let rates = 0; const erreurs = []; p.on("pageerror", e => erreurs.push(e.message));
let depart = Date.now(), etape = "";
const temps = () => ((Date.now() - depart) / 1000).toFixed(0).padStart(4) + " s  ";
const dire = (bon, quoi, detail = "") => { if (!bon) rates++; console.log(temps() + (bon ? "bon    " : "RATÉ   ") + quoi + (detail ? " : " + detail : "")); };
const noter = quoi => console.log(temps() + "       " + (etape = quoi));
const cadence = () => p.evaluate(async () => { const t = performance.now(); let n = 0; do { await new Promise(requestAnimationFrame); n++; } while (performance.now() - t < 1000); return (n * 1000 / (performance.now() - t)).toFixed(1).replace(".", ","); });
const image = async n => { if (IMAGES) await p.screenshot({ path: path.join(IMAGES, n + ".jpg"), type: "jpeg", quality: 82, timeout: 240000 }); };
const pause_ = ms => new Promise(f => setTimeout(f, ms));
const pause = ms => p.waitForTimeout(ms);
/** Un vrai clic de souris au milieu de l'élément, après avoir vérifié que rien ne le couvre. Le clic de Playwright attend en plus plusieurs images immobiles, une minute sans carte graphique. */
const cliquer = async (choix, rang = 0) => {
  for (const fin = Date.now() + 30000; ;) {
    const ou = await p.evaluate(([c, n]) => { const l = [...document.querySelectorAll(c)], e = l.at(n); if (!e) return null; e.scrollIntoView({ block: "center" }); const b = e.getBoundingClientRect(), x = b.x + b.width / 2, y = b.y + b.height / 2, d = document.elementFromPoint(x, y); return b.width && !e.disabled && d && (e.contains(d) || d.contains(e)) ? [x, y] : null; }, [choix, rang]);
    if (ou) { await p.mouse.click(...ou); return; } if (Date.now() > fin) throw Error(`rien à cliquer : ${choix}`); await pause(300);
  }
};
const menu = () => p.evaluate(() => { for (const e of document.querySelectorAll("body > *")) { const d = e.shadowRoot?.querySelector("dialog"); if (d?.open) return [...d.querySelectorAll("footer button, button")].map(b => b.textContent); } return null; });
const entrer = async (jeu, suite = "") => { await p.goto(BASE); const carte = p.locator("#" + jeu).first(); await carte.waitFor(); if (suite) await carte.evaluate((e, s) => { const u = new URL(e.href); u.searchParams.set(s, ""); e.href = u; }, suite); await carte.evaluate(e => e.click()); await p.waitForURL(u => u.pathname.length > 12, { waitUntil: "load" }); };
const pauseEtRetour = async nom => {
  await p.keyboard.press("Escape"); await pause(600); const b = await menu(); dire(!!b, nom + ", Échap met en pause", b?.join(" | ")); await image(nom + "-pause");
  await p.keyboard.press("Escape"); await pause(600); dire(!(await menu()), nom + ", Échap reprend");
  await p.keyboard.press("Escape"); await pause(600); await p.getByRole("button", { name: /^(Quitter|Retour à la galerie|Quit|Back to games)$/ }).last().click(); await p.waitForURL(u => u.pathname === "/ricochet/"); dire(true, nom + ", retour à la galerie");
};
/** Laisse vivre la ville : le jeu dessine, et son pas se répète entre deux images. S'arrête sur la fin du défi, sur `calme`, ou au bout de `jeu` secondes de jeu ou `reel` secondes réelles. */
const vivre = (jeu, reel, calme = "non") => p.evaluate(async ([jeu, reel, calme, normal]) => {
  const J = window.__jeu, debut = performance.now(), fini = { non: () => false, deplie: () => !J.pli.actif, coup: n => J.regles.coups > n }, avant = J.regles.coups; let t = 0, images = 0, hier = debut;
  for (;;) {
    await new Promise(requestAnimationFrame); const ici = performance.now(), part = normal ? 0 : Math.min(20000, Math.max(250, 2 * (ici - hier))); t += Math.min(.05, (ici - hier) / 1000); images++;
    const pas = () => !!J.regles.fin || fini[calme](avant) || t >= jeu || performance.now() - debut > reel * 1000;
    for (const d = performance.now(); !pas() && performance.now() - d < part;) { J.avancer(1 / 60); t += 1 / 60; }
    hier = performance.now();
    if (pas()) { const s = (performance.now() - debut) / 1000; return { jeu: t, reel: s, images: images / s, coups: J.regles.coups, fin: J.regles.fin && { gagne: J.regles.fin.gagne, etoiles: J.regles.fin.etoiles }, but: Math.round(Math.min(...J.regles.enCours?.but.map(f => J.regles.avance(f)) ?? [0]) * 100) }; }
  }
}, [jeu, reel, calme, !!process.env.NORMAL]);
const n1 = x => x.toFixed(1).replace(".", ",");
const nomDefi = () => p.evaluate(() => __jeu.regles.defis.indexOf(__jeu.regles.enCours) + 1);
const bilan = v => `coups ${v.coups}, but à ${v.but} %, fin ${v.fin ? (v.fin.gagne ? "gagnée" : "perdue") : "non"}, ${n1(v.jeu)} s de jeu en ${n1(v.reel)} s, ${n1(v.images)} images par seconde`;
async function catastrophes() {
  etape = "ouverture de Catastrophes"; await entrer("catastrophes"); await p.waitForFunction(() => window.__pret && document.querySelector("#attente").hidden, null, { polling: 300 }); await image("catastrophes-accueil"); dire(true, "Catastrophes s’ouvre", (await cadence()) + " images par seconde");
  // La carte de la galerie lance tout de suite le premier défi. Une ouverture sans défi passe par le bouton Défis de l'accueil.
  let lance = await p.evaluate(() => __jeu.regles.mode === "defi" && __jeu.regles.defis.indexOf(__jeu.regles.enCours) === 0); noter(lance ? "la carte a lancé le défi 1" : "accueil affiché"); if (!lance) { await cliquer("#jeu .accueil button", -1); await pause(700); }
  // Une partie entière : choisir le défi, frapper la cible jusqu'à la planche de fin. Un défi a 240 s réelles au plus.
  const defi = async (rang, cible, charge, doitGagner) => {
    const fin = Date.now() + 240000; noter(`défi ${rang}, la ville se déplie`); if (lance) lance = false; else await cliquer(".carte", rang - 1); await pause(300); await vivre(20, 60, "deplie"); let v = await vivre(1.5, 10), perdus = 0; if (await nomDefi() !== rang) throw Error(`défi ${rang} demandé, défi ${await nomDefi()} ouvert`);
    for (let coup = 1; coup <= 8 && !v.fin; coup++) {
      if (Date.now() > fin) throw Error(`défi ${rang} arrêté à 240 s, ${bilan(v)}`);
      const [x, y] = await p.evaluate(c => { const k = __jeu.contexte.camera, v = k.position.clone().set(...c).project(k); return [(v.x + 1) / 2 * innerWidth, (1 - v.y) / 2 * innerHeight]; }, cible), avant = v.coups;
      await p.mouse.move(x, y); await p.mouse.down(); await vivre(charge / 1000, 40); await p.mouse.up();
      v = await vivre(13, 100); noter(`défi ${rang}, tir ${coup} : ${bilan(v)}`); if (coup === 1) await image(`catastrophes-defi${rang}-coup`);
      if (v.coups === avant && !v.fin) { const reste = await p.evaluate(() => __jeu.regles.reste); if (reste > 0 && ++perdus > 1) throw Error(`défi ${rang}, deux tirs de suite ne partent pas`); }
    }
    await p.waitForSelector(".planche", { timeout: 15000 }); await pause(500); const nom = await p.evaluate(() => [...document.querySelectorAll(".planche [aria-label]")].map(e => e.getAttribute("aria-label")).slice(0, 2).join(", "));
    dire(!!v.fin && (v.fin.gagne || !doitGagner), `Catastrophes, défi ${rang} joué jusqu’à sa fin`, nom); await image(`catastrophes-defi${rang}-fin`); await cliquer(".planche .rang button"); await pause(700);
  };
  await defi(1, [12.4, 6, 5.5], 1900, true); await defi(3, [-18, 2.5, -6], 1300, false);
  etape = "pause et retour de Catastrophes"; await cliquer(".planche .rang button"); await pause(1500); await pauseEtRetour("Catastrophes");
}
async function chut() {
  // « essai » fait seulement lire la position du joueur à la page ; les touches passent par le clavier.
  etape = "ouverture de Chut"; await entrer("chut", "essai"); await p.waitForFunction(() => window.__chut?.pret && !document.querySelector("#commencer").disabled, null, { polling: 300 }); await image("chut-ouverture"); dire(true, "Chut s’ouvre", await p.locator("#commencer").innerText());
  await p.locator("#commencer").click(); await pause(2500); noter("Chut, " + (await cadence()) + " images par seconde"); const ou = () => p.evaluate(() => __chut.vue().slice(0, 3)); const loin = (a, b) => Math.hypot(...a.map((x, i) => x - b[i]));
  // Une image n'avance le jeu que de 0,05 s : sans carte graphique, le pas du jeu se répète ici aussi entre deux images. Le personnage est d'abord tenu par l'ouverture (septième valeur de la vue).
  const passer = (jeu, tenu) => p.evaluate(([jeu, tenu, normal]) => { const v = () => __chut.vue(), a = v().slice(0, 3); let t = 0; if (!normal) for (; t < jeu && (tenu ? v()[6] > .5 : Math.hypot(...a.map((x, i) => x - v()[i])) < .4); t += 1 / 60) __chut.avancer(1 / 60); return { t, libre: v()[6] <= .5 }; }, [jeu, tenu, !!process.env.NORMAL]);
  let libre = false, jeu = 0; for (const fin = Date.now() + 90000; Date.now() < fin && !libre;) { const r = await passer(5, true); libre = r.libre; jeu += r.t; await pause(200); } noter(`Chut, ouverture passée en ${n1(jeu)} s de jeu ajoutées, le joueur ${libre ? "est libre" : "est encore tenu"}`);
  let fait = 0; for (const touche of ["KeyW", "KeyD", "KeyS", "KeyA"]) { const avant = await ou(); await p.keyboard.down(touche); for (const fin = Date.now() + 15000; Date.now() < fin && fait < .4;) { await passer(1, false); await pause(250); fait = Math.max(fait, loin(avant, await ou())); } await p.keyboard.up(touche); noter(`Chut, touche ${touche} : ${fait.toFixed(2)} m`); if (fait >= .4) break; }
  dire(fait >= .4, "Chut, le joueur marche au clavier", fait.toFixed(2) + " m"); await image("chut-marche"); await pauseEtRetour("Chut");
}
for (const f of [catastrophes, chut].filter(f => !ACTIVITE || f.name === ACTIVITE)) try {
  depart = Date.now(); let minuterie; await Promise.race([f(), new Promise((_, non) => { minuterie = setTimeout(() => non(Error(`limite de ${LIMITE} s atteinte, dernière étape : ${etape}`)), LIMITE * 1000); })]).finally(() => clearTimeout(minuterie));
} catch (e) { dire(false, f.name, e.message.split("\n")[0]); await image(f.name + "-arret").catch(() => {}); }
dire(!erreurs.length, "aucune erreur dans les pages", erreurs.slice(0, 3).join(" ; ")); await Promise.race([nav.close(), pause_(8000)]); serveur.close(); process.exit(rates ? 1 : 0);
