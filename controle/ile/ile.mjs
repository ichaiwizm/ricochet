// Ouvre la page de l’île-cube de l’application dans un vrai navigateur visible et note ce que fait la carte graphique.
// node ile.mjs <telle-quelle | lissage-reduit | sans-minuteur>. Ne conclut pas : il relève.
import { chromium } from "playwright-core";
import { spawn } from "node:child_process";
import { createServer } from "node:http";
import { existsSync, mkdtempSync, readFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { ressources } from "../../jeux/cube/ressources.mjs";
const variante = process.argv[2], DUREE = Number(process.env.DUREE ?? 60) * 1000;
const drapeaux = { "telle-quelle": [], "lissage-reduit": [], "sans-minuteur": ["--disable-gpu-watchdog"] }[variante];
if (!drapeaux) throw Error("Variante inconnue");
const debut = performance.now(), dire = (...m) => console.log(((performance.now() - debut) / 1000).toFixed(2).padStart(7), ...m);
const attendre = (ms) => new Promise((f) => setTimeout(f, ms));
const ici = (n) => new URL("./" + n, import.meta.url), fiche = JSON.parse(readFileSync(ici("fichiers.json")));
const types = { html: "text/html; charset=utf-8", js: "text/javascript; charset=utf-8", json: "application/json", webp: "image/webp" };
const serveur = createServer((q, r) => {
  const nom = new URL(q.url, "http://local").pathname.slice(1);
  if (!fiche.fichiers.includes(nom)) return r.writeHead(404).end();
  r.writeHead(200, { "content-type": types[nom.split(".").pop()] ?? "application/octet-stream" }).end(ressources.get(nom) ?? readFileSync(ici("page/" + nom)));
}).listen(0, "127.0.0.1");
await new Promise((f) => serveur.once("listening", f));
const origine = `http://127.0.0.1:${serveur.address().port}/`;

// Dans la page : durée de chaque programme, puis une balise par passe de dessin, lue sans bloquer.
function relever() {
  const t0 = performance.now(), ecrire = (...m) => console.log("[ile]", ((performance.now() - t0) / 1000).toFixed(2), ...m);
  window.chrome ??= {};
  Object.defineProperty(window.chrome, "webview", { configurable: true, value: Object.assign(new EventTarget(), { postMessage: (m) => ecrire("MESSAGE", typeof m === "string" ? m : JSON.stringify(m)) }) });
  addEventListener("webglcontextlost", (e) => { ecrire("CONTEXTE PERDU", e.statusMessage || "sans motif", "| balises en attente :", file.map((b) => b.nom).slice(0, 4).join(" ; ") || "aucune"); file.length = 0; image = 99; }, true);
  addEventListener("webglcontextrestored", () => ecrire("CONTEXTE RENDU"), true);
  addEventListener("webglcontextcreationerror", (e) => ecrire("CONTEXTE REFUSÉ", e.statusMessage), true);
  const file = []; let gl, image = 0, passe = 0, taille = "", programmes = 0, dessins = 0, lus = 0;
  const P = WebGL2RenderingContext.prototype, entoure = (nom, f) => { const avant = P[nom]; P[nom] = function (...a) { return f.call(this, avant, a); }; };
  const baliser = () => { if (!gl || !dessins || image > 12) return; const s = gl.fenceSync(gl.SYNC_GPU_COMMANDS_COMPLETE, 0); if (s) { gl.flush(); file.push({ s, t: performance.now(), nom: `image ${image} passe ${passe} (${taille}, ${dessins} dessins)` }); } passe++; dessins = 0; };
  entoure("bindFramebuffer", function (f, a) { gl ??= this; if (a[1] !== this.dernier) { baliser(); this.dernier = a[1]; } return f.apply(this, a); });
  entoure("viewport", function (f, a) { taille = a[2] + "x" + a[3]; return f.apply(this, a); });
  for (const n of ["drawArrays", "drawElements", "drawArraysInstanced", "drawElementsInstanced"]) entoure(n, function (f, a) { gl ??= this; dessins++; return f.apply(this, a); });
  const liens = new Map();
  entoure("linkProgram", function (f, a) { liens.set(a[0], [++programmes, performance.now()]); return f.apply(this, a); });
  for (const n of ["getProgramInfoLog", "getProgramParameter"]) entoure(n, function (f, a) { const t = performance.now(), r = f.apply(this, a), l = liens.get(a[0]); if (l) { liens.delete(a[0]); ecrire(`programme ${l[0]} prêt, attente ${(performance.now() - t).toFixed(0)} ms, ${(performance.now() - l[1]).toFixed(0)} ms depuis sa demande`); } return r; });
  entoure("renderbufferStorageMultisample", function (f, a) { ecrire("lissage", a[1], "échantillons", a[3] + "x" + a[4]); return f.apply(this, a); });
  setInterval(() => { while (file.length) { const b = file[0], e = gl.clientWaitSync(b.s, 0, 0); if (e === gl.TIMEOUT_EXPIRED || e === gl.WAIT_FAILED) break; gl.deleteSync(b.s); file.shift(); const d = performance.now() - b.t; if (image <= 3 || d > 1000 || lus++ < 20) ecrire(b.nom, "finie en", d.toFixed(0), "ms"); } }, 40);
  const suite = window.requestAnimationFrame.bind(window);
  window.requestAnimationFrame = (f) => suite((m) => { image++; passe = 0; const t = performance.now(); f(m); baliser(); if (image < 4 || image % 50 === 0) ecrire("image", image, "demandée en", (performance.now() - t).toFixed(0), "ms"); });
}
const donnees = JSON.stringify({ origine, page: "cube", nom: "L’île-cube", jeu: true, nuit: false, aide: "Glisse pour tourner, pince pour approcher et regarde en dessous.", neuf: false });
const commandes = `${readFileSync(ici("Commandes-Windows.js"), "utf8").trim().replace(/;$/, "")}(${donnees},false,false,${readFileSync(ici("commandes-page.js"), "utf8").trim().replace(/;$/, "")});`;

const edge = process.env.NAVIGATEUR ?? ["C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe", "C:/Program Files/Microsoft/Edge/Application/msedge.exe"].find(existsSync);
const port = 20000 + (process.pid % 20000), profil = mkdtempSync(join(tmpdir(), "ile-"));
// Lancé directement : les réglages habituels de Playwright changeraient le choix de la carte graphique.
const enfant = spawn(edge, [`--remote-debugging-port=${port}`, `--user-data-dir=${profil}`, "--no-first-run", "--no-default-browser-check", "--mute-audio", "--window-size=1280,800", ...drapeaux, ...(process.env.PLUS?.split(" ") ?? []), "about:blank"], { stdio: "ignore" });
enfant.on("error", (e) => dire("navigateur", e.message));
let nav, code = 1;
const fin = setTimeout(() => { dire("LIMITE atteinte"); enfant.kill(); process.exit(1); }, DUREE * 2 + 360000);
try {
  for (let i = 0; i < 60 && !nav; i++) nav = await chromium.connectOverCDP(`http://127.0.0.1:${port}`, { timeout: 5000 }).catch(() => attendre(500));
  if (!nav) throw Error("Le navigateur ne répond pas");
  dire(variante, nav.version(), drapeaux.join(" ") || "sans réglage ajouté");
  const contexte = nav.contexts()[0];
  const carte = async (moment) => {
    const g = await contexte.newPage();
    try {
      await g.goto(process.env.NAVIGATEUR ? "chrome://gpu" : "edge://gpu", { timeout: 20000 }); await attendre(4000);
      const texte = await Promise.race([attendre(15000).then(() => "pas de réponse"), g.evaluate(() => { const lire = (n) => n.nodeType === 3 ? n.data : /^(STYLE|SCRIPT|TEMPLATE)$/.test(n.nodeName) ? "" : [...(n.shadowRoot ?? n).childNodes].map(lire).join("") + (/^(DIV|LI|TR|H\d|P|UL|TABLE)$/.test(n.nodeName) ? "\n" : n.nodeName === "TD" ? " " : ""); return lire(document.body); })]);
      const lignes = texte.split("\n").map((l) => l.trim().replace(/\s+/g, " ")).filter(Boolean);
      console.log(`--- carte graphique, ${moment}, ${lignes.length} lignes`); console.log(lignes.map((l) => "gpu| " + l.slice(0, 300)).join("\n")); console.log("---");
    } catch (e) { dire("gpu illisible", e.message.split("\n")[0]); } finally { await g.close().catch(() => {}); }
  };
  await carte("avant");
  let page;
  let perdu = 0, arret = "", premiere = "jamais finie", messages = [];
  const ouvrir = async () => {
  page = await contexte.newPage(); arret = "";
  page.on("console", (m) => { const t = m.text(); if (t.includes("CONTEXTE PERDU")) perdu = performance.now();
    const m1 = /image 1 passe \d+ .*finie en (\d+) ms/.exec(t), m2 = /MESSAGE (.*)/.exec(t); if (m1) premiere = m1[1] + " ms"; if (m2) messages.push(m2[1]); dire(t.startsWith("[ile]") ? "" : m.type(), t.slice(0, 600)); });
  page.on("pageerror", (e) => dire("ERREUR DE PAGE", e.message)); page.on("crash", () => { arret = "page arrêtée"; dire("PAGE ARRÊTÉE"); });
  await page.addInitScript(relever); await page.addInitScript(commandes);
  };
  await ouvrir();
  const suivre = async () => { perdu = 0; premiere = "jamais finie"; messages = []; const t = performance.now(); while (performance.now() - t < DUREE && !perdu && !arret) await attendre(250); await attendre(3000); return (perdu ? `perdu après ${((perdu - t) / 1000).toFixed(1)} s` : arret || `tenu ${DUREE / 1000} s`) + `, première image ${premiere}, messages reçus : ${messages.slice(0, 6).join(", ") || "aucun"}`; };
  const etat = () => Promise.race([attendre(10000).then(() => "page occupée"), page.evaluate(() => { const c = document.createElement("canvas").getContext("webgl2"), d = c?.getExtension("WEBGL_debug_renderer_info"); return { pret: !!window.__pret, mot: document.querySelector("#mot")?.textContent, webgl2: !!c, carte: c && c.getParameter(d ? d.UNMASKED_RENDERER_WEBGL : c.RENDERER) }; })]).catch((e) => e.message.split("\n")[0]);
  const adresse = origine + "index.html?rendu=feerique" + (variante === "lissage-reduit" ? "&ech=0" : "");
  dire("OUVERTURE", adresse); await page.goto(adresse, { waitUntil: "commit" });
  const premier = await suivre(); dire("BILAN premier passage :", premier, JSON.stringify(await etat()));
  let second = "sans objet";
  if (premier.startsWith("perdu")) {
    dire("RECHARGEMENT unique"); if (!(await page.reload({ waitUntil: "commit", timeout: 45000 }).then(() => true, () => false))) {
      dire("La page perdue reste occupée 45 s. Nouvelle page dans le même navigateur."); await page.close().catch(() => {}); await ouvrir(); await page.goto(adresse, { waitUntil: "commit", timeout: 60000 }).catch((e) => dire("nouvelle page refusée", e.message.split("\n")[0]));
    }
    second = await suivre(); dire("BILAN après rechargement :", second, JSON.stringify(await etat()));
  }
  await page.close().catch(() => {});
  await carte("après");
  // Après une perte, le navigateur refuse WebGL : l’image se prend là où le minuteur est éteint.
  if (variante === "sans-minuteur") {
  // L’île achevée, dessinée une seule fois dans une page à part. L’image de la page seule, jamais du bureau, va dans le journal.
  const pose = await contexte.newPage(); pose.on("console", (m) => dire("  pose", m.text().slice(0, 300)));
  await pose.addInitScript(commandes.replace("informer = etat => chrome.webview.postMessage(etat)", "informer = etat => console.log('message', etat)").replace("chrome.webview.addEventListener", "new EventTarget().addEventListener"));
  const t2 = performance.now(); await pose.goto(adresse + "&fige", { waitUntil: "commit" });
  const image = await Promise.race([attendre(100000), (async () => { await pose.waitForFunction(() => window.__pret, null, { timeout: 60000 }); return pose.evaluate(() => { const t = performance.now(); window.__voir({}); const perdu = document.querySelector("#vue").getContext("webgl2").isContextLost(); return { ms: Math.round(performance.now() - t), perdu, jpeg: document.querySelector("#vue").toDataURL("image/jpeg", .6).split(",")[1] }; }); })().catch((e) => dire("pose refusée", e.message.split("\n")[0]))]);
  if (image) { dire("POSE", "île achevée en", image.ms, "ms", image.perdu ? "contexte perdu" : "contexte gardé"); console.log("image> début"); console.log(image.jpeg.match(/.{1,900}/g).map((l) => "image> " + l).join("\n")); console.log("image> fin"); } else dire("aucune image après", ((performance.now() - t2) / 1000).toFixed(0), "s");
  }
  dire("RÉSUMÉ", variante, "| premier passage :", premier, "| après rechargement :", second); code = 0;
} catch (e) { dire("ÉCHEC", e.stack); } finally { clearTimeout(fin); await Promise.race([nav?.close().catch(() => {}), attendre(5000)]); enfant.kill(); serveur.close(); }
process.exit(code);
