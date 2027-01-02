// Les boutons de la descente aux lanternes au clavier : Tab puis Espace ou Entrée les active, Espace sans bouton lance, et fait sauter en course. Sans fenêtre et sans son.
// Depuis un dossier où playwright-core est installé :   node descente.mjs <dossier du site>      CHROME=<chemin> ; LENT=1 passe le rendu au processeur.
import { createRequire } from "node:module"; import http from "node:http"; import fs from "node:fs"; import path from "node:path";
const { chromium } = createRequire(path.join(process.cwd(), "x.js"))("playwright-core"), site = path.resolve(process.argv[2]), lent = !!process.env.LENT, LONG = 120000;
const TYPES = { ".html": "text/html; charset=utf-8", ".js": "text/javascript", ".mjs": "text/javascript", ".css": "text/css", ".json": "application/json", ".webp": "image/webp", ".jpg": "image/jpeg", ".png": "image/png" };
const serveur = http.createServer((q, r) => {
  const n = decodeURIComponent(new URL(q.url, "http://x").pathname), f = path.join(site, n.slice(10));
  if (!n.startsWith("/ricochet/") || !f.startsWith(site + path.sep) || !fs.existsSync(f) || fs.statSync(f).isDirectory()) return r.writeHead(404).end();
  r.writeHead(200, { "Content-Type": TYPES[path.extname(f)] ?? "application/octet-stream" }); fs.createReadStream(f).pipe(r);
}).listen(0, "127.0.0.1");
await new Promise(f => serveur.once("listening", f));
const nav = await chromium.launch({ headless: true, ...(process.env.CHROME ? { executablePath: process.env.CHROME } : { channel: "chrome" }), args: ["--mute-audio", "--ignore-gpu-blocklist", ...(lent ? ["--use-angle=swiftshader", "--enable-unsafe-swiftshader"] : [])] });
const contexte = await nav.newContext({ viewport: { width: 480, height: 300 }, locale: "fr-FR" }), p = await contexte.newPage(); p.setDefaultTimeout(LONG); let fautes = 0, n = 0;
p.on("pageerror", e => { fautes++; console.log("RATÉ   erreur de page : " + e.message); });
const dire = (quoi, bon, vu) => { if (!bon) fautes++; console.log(`${bon ? "bon   " : "RATÉ  "} ${quoi} : ${vu}`); };
const etat = () => p.evaluate(() => window.ricochetEssai?.etat), pret = () => p.waitForFunction(() => window.ricochetEssai?.etat === "accueil");
const ouvrir = async (plus = "") => { await p.goto(`http://127.0.0.1:${serveur.address().port}/ricochet/lanternes/index.html?lang=fr&essai&n=${++n}${plus}`); await pret(); };
const tab = async id => { for (let i = 0; i < 15 && await p.evaluate(() => document.activeElement?.id) !== id; i++) await p.keyboard.press("Tab"); return p.evaluate(i => document.activeElement?.id === i, id); };
try {
  for (const touche of ["Space", "Enter"]) {
    await ouvrir(); const avant = await p.textContent("#autre"), la = await tab("autre"); await p.keyboard.press(touche);
    await p.waitForFunction(m => window.ricochetEssai?.etat === "jeu" || window.ricochetEssai?.etat === "accueil" && document.querySelector("#autre").textContent !== m, avant);
    dire(`${touche} sur « ${avant} »`, la && await etat() === "accueil", `${await etat()}, puis « ${await p.textContent("#autre")} »`);
    await ouvrir("&jour="); // La descente du jour se fait seule, sans dessin, jusqu'à l'arrivée.
    await p.evaluate(() => { const r = window.ricochetEssai; r.manuel = true; const d = r.rendu.render; r.rendu.render = () => {}; r.partir(false); r.piloter(1); for (let i = 0; i < 400 && r.etat === "jeu"; i++) r.passer(1, .05); r.passer(1.5, .05); r.piloter(0); r.rendu.render = d; r.passer(.05, .05); });
    const fin = await etat(), ici = await tab("defier"); await p.keyboard.press(touche); await p.waitForTimeout(600); const mot = await p.textContent("#defier-mot");
    dire(`${touche} sur « Défier un ami »`, fin === "fin" && ici && await etat() === "fin" && mot.length > 0, `${fin} puis ${await etat()}, « ${mot} »`);
  }
  await ouvrir(); await p.keyboard.press("Space"); await p.waitForTimeout(500); dire("Espace sans bouton", await etat() === "jeu", await etat());
  for (const sur of ["rien", "pause"]) {
    await ouvrir(); await p.evaluate(() => { const r = window.ricochetEssai; r.manuel = true; r.rendu.render = () => {}; r.partir(false); r.passer(1.5); }); if (sur === "pause") await p.focus("#pause");
    await p.keyboard.down("Space"); const c = await p.evaluate(() => { const r = window.ricochetEssai; r.passer(.4); return r.s.charge; }); await p.keyboard.up("Space");
    const a = await p.evaluate(() => { const r = window.ricochetEssai; r.passer(.1); return { sol: r.s.sol, etat: r.etat }; });
    dire(`Espace en course, bouton choisi : ${sur}`, c > .5 && !a.sol && a.etat === "jeu", `élan ${c.toFixed(2)}, ${a.sol ? "au sol" : "en l’air"}, ${a.etat}`);
  }
} catch (e) { fautes++; console.log("RATÉ   " + e.message.split("\n")[0]); }
await Promise.race([nav.close(), new Promise(f => setTimeout(f, 8000))]); serveur.close(); process.exit(fautes ? 1 : 0);
