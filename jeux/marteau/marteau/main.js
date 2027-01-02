import { Vue } from "./vue.js";
import { Regard } from "./regard.js";
import { Carnet, COMMANDES } from "./carnet.js";
const EN = window.ricochetEntrees.anglais, d = (f, e) => EN ? e : f, $ = s => document.querySelector(s), toile = $("#vue"), param = new URLSearchParams(location.search);
const LEGER = param.has("leger"), TEXTE = {
  prendre: d("<kbd>Clic</kbd> pour prendre le marteau", "<kbd>Click</kbd> to pick up the hammer"), frapper: d("Maintiens le clic pour lever, relâche pour frapper", "Hold the button to raise, release to strike"),
  lacher: d("<kbd>Espace</kbd> pour lâcher le marteau", "<kbd>Space</kbd> to let go of the hammer"), clou: d("Prends un clou couché sur l’établi", "Pick up a nail lying on the bench"), planter: d("Clique sur la planche pour le dresser", "Click on the board to stand it up"), marteau: d("Reprends le marteau et frappe doucement", "Take the hammer again and tap gently"),
  griffe: d("<kbd>F</kbd> pour passer à la griffe", "<kbd>F</kbd> to switch to the claw"), levier: d("Vise la tête du clou et maintiens pour faire levier", "Aim at the nail head and hold to lever"), face: d("<kbd>F</kbd> pour revenir à la face du marteau", "<kbd>F</kbd> to go back to the hammer face"), fort: d("Plus fort : maintiens jusqu’en haut", "Harder: hold until it is right up"),
};
const BRAVO = [d("À ras. Joli.", "Flush. Nice."), d("Il tient.", "It holds."), d("Arraché.", "Out it comes."), d("Plate comme une crêpe.", "Flat as a pancake."), d("En morceaux.", "In pieces."), d("Oups.", "Oops.")];
const vue = new Vue(toile, LEGER ? 10 : 24), ouvrier = new Worker("./ouvrier.js", { type: "module" }); let carnet = new Carnet, regard, pret = false, arret = false, gele = false, libre = false;
let e = new Float32Array(15), verbe = "", pointeur = [.5, .5], appui = false, appuis = [], bits = 0, dx = 0, dy = 0, approche = 0, droit = false, orbite = null, touches = new Set, enVol = false, du = 0, dernier = 0, net = null, vise = [0, 0, 0], bravo = 0, secousse = 0, leveMax = 0, temps = 0, debut = 0, appuiArme = false, son = null, muet = false, echelle = LEGER ? .5 : 1, lentes = 0, vites = 0;
const tient = () => e[5] > 0, place = id => { const p = vue.apres; if (p) for (let i = 0; i < p.length; i += 10) if (p[i] === id) return p[i + 2] ? [p[i + 3], p[i + 4], p[i + 5]] : null; return null; };
const taille = id => vue.pieces.size ? vue.pieces.get(id)?.geometry.boundingSphere.radius ?? 0 : 1;
// MARK: le son ne part qu'après un premier geste, comme le veut le navigateur
async function sonner() {
  if (son || muet) { son?.resume(); return; }
  try { son = new AudioContext({ sampleRate: 48000, latencyHint: "interactive" }); await son.audioWorklet.addModule("./voie.js"); const n = new AudioWorkletNode(son, "etabli", { numberOfInputs: 0, outputChannelCount: [2] }), g = son.createGain(), c = new MessageChannel; g.gain.value = 1.6; n.connect(g).connect(son.destination); son.gain = g; n.port.postMessage(c.port1, [c.port1]); ouvrier.postMessage({ voie: c.port2 }, [c.port2]); } catch { son = null; muet = true; }
}
// MARK: ce qu'on voit du carnet
function ecrire() {
  const c = carnet.ici, k = $("#carnet"); k.hidden = libre && !c || !pret; if (!c) return;
  $("#rang").textContent = d("Commande ", "Job ") + (carnet.rang + 1) + d(" sur ", " of ") + COMMANDES.length; $("#titre").textContent = c.titre; $("#detail").textContent = c.detail; compter();
  $("#points").replaceChildren(...COMMANDES.map((_, i) => { const l = document.createElement("li"); l.className = i < carnet.rang ? "fait" : i === carnet.rang ? "ici" : ""; return l; }));
}
function compter() { const c = carnet.ici; if (c) $("#coups").textContent = carnet.coups + d(carnet.coups > 1 ? " coups" : " coup", carnet.coups === 1 ? " blow" : " blows") + d(", trois étoiles jusqu’à ", ", three stars up to ") + c.par; }
function conseil() {
  if (bravo > temps || !pret) return; const c = carnet.rang, a = $("#aide"); let t = "";
  if (!carnet.ici) t = ""; else if (tient() && e[6] === 4) t = c === 1 ? (debout() ? (carnet.coups ? "" : TEXTE.frapper) : TEXTE.lacher) : c === 2 ? (e[9] ? TEXTE.levier : TEXTE.griffe) : e[9] ? TEXTE.face : carnet.coups === 0 ? (c ? "" : TEXTE.frapper) : leveMax < .5 && carnet.coups > 1 && carnet.part < .9 ? TEXTE.fort : "";
  else if (tient()) t = c === 1 ? TEXTE.planter : TEXTE.lacher; else t = c === 1 ? (debout() ? TEXTE.marteau : TEXTE.clou) : TEXTE.prendre;
  a.className = ""; if (a.innerHTML !== t) a.innerHTML = t; a.hidden = !t;
}
// Un clou debout sur la planche, qu'il soit tenu entre deux doigts ou déjà planté.
const debout = () => [8, 9, 10, 26, 27].some(i => { const p = place(i); return p && p[1] > .07 && !(tient() && e[6] === i); });
function feliciter(i) { bravo = temps + 2.2; const a = $("#aide"); a.hidden = false; a.className = "bravo"; a.textContent = BRAVO[i] + "  " + "★".repeat(carnet.notes[i].etoiles); $("#carnet").classList.add("tourne"); setTimeout(() => { $("#carnet").classList.remove("tourne"); ecrire(); if (!carnet.ici) finir(); }, 900); }
function finir() {
  libre = true; const f = $("#fin"), n = carnet.notes.reduce((s, x) => s + x.etoiles, 0), t = Math.round(temps - debut), total = COMMANDES.length * 3; $("#carnet").hidden = true; setTimeout(() => {
    f.querySelector("h2").textContent = d("Journée finie", "Day’s work done"); f.querySelector(".note").textContent = n + d(" étoiles sur ", " stars out of ") + total + d(", en ", ", in ") + (t / 60 | 0) + " min " + String(t % 60).padStart(2, "0") + " s";
    f.querySelector("dl").replaceChildren(...carnet.notes.map(x => { const l = document.createElement("div"), a = document.createElement("dt"), b = document.createElement("dd"); a.textContent = x.titre; b.textContent = "★".repeat(x.etoiles) + "☆".repeat(3 - x.etoiles); l.append(a, b); return l; }));
    $("#libre").textContent = d("Rester à l’établi", "Stay at the bench"); $("#encore").textContent = d("Recommencer", "Play again"); f.hidden = false; bravo = 0; $("#aide").hidden = true; $("#libre").focus(); }, 1500);
}
$("#libre").onclick = () => { $("#fin").hidden = true; }; $("#encore").onclick = () => { $("#fin").hidden = true; recommencer(); };
function recommencer() { carnet = new Carnet; libre = false; debut = temps; bits = 0; appuis = []; appui = false; ouvrier.postMessage({ recommencer: true }); regard.recentrer(); ecrire(); }
// MARK: la simulation répond
ouvrier.onmessage = ({ data: k }) => {
  if (k.erreur) { $("#attente .etat").textContent = d("L’établi n’a pas pu s’ouvrir. Recharge la page. ", "The bench could not open. Reload the page. ") + k.erreur; return; }
  if (k.recu !== undefined) { arriver("simulation", k.recu); return; }
  if (k.neuf) { vue.neuf(); return; }
  enVol = false; if (k.pret) { premier = k; commencer(); return; }
  e = k.etat; verbe = k.verbe; vue.recevoir(k); if (e[0]) net = [e[2], e[3], e[4]]; if (tient()) leveMax = appui ? Math.max(leveMax, e[7]) : leveMax;
  for (let i = 0; i < k.faits.length; i += 13) { const g = k.faits[i]; if (g === 0 || g === 2 || g === 3 || g === 5) secousse = Math.max(secousse, Math.min(1, k.faits[i + 10] / 6)); }
  const i = carnet.rang; if (!libre && carnet.lire(k.faits, place, taille)) feliciter(i); document.body.classList.toggle("tient", tient()); document.body.classList.toggle("prenable", !tient() && !!verbe);
};
ouvrier.onerror = x => ouvrier.onmessage({ data: { erreur: x.message || "ouvrier" } });
let premier = null, images = false;
// La barre suit les octets reçus. Chaque morceau compte pour son poids, en Mo.
const POIDS = { simulation: 8.8, maillages: 4.7, ciel: 1.3, images: 4.4 }, recus = {};
function arriver(quoi, part) { recus[quoi] = Math.max(recus[quoi] ?? 0, part); let s = 0, n = 0; for (const k in POIDS) { n += POIDS[k]; s += POIDS[k] * (recus[k] ?? 0); } $("#attente progress").value = s / n; }
function commencer() {
  if (!premier || !images || pret) return; const o = vue.monde.oeil; regard = new Regard(o.p, o.vers, o.focale); vue.cam.fov = Math.atan(regard.tan) * 360 / Math.PI; vue.recevoir(premier); e = premier.etat; tailler(); pret = true; ecrire(); $("#attente").classList.add("parti"); dernier = performance.now(); requestAnimationFrame(boucle); setTimeout(() => vue.completer(), 600);
}
vue.ouvrir(arriver).then(() => { images = true; commencer(); }).catch(x => { $("#attente .etat").textContent = d("Les images de l’établi manquent. Recharge la page. ", "The bench pictures are missing. Reload the page. ") + x.message; });
// Le but et le geste se lisent pendant que les ressources arrivent.
$("#attente .but").textContent = d("Six commandes dans le carnet du menuisier : un clou à enfoncer, une boîte à aplatir, une brique à casser… Moins tu donnes de coups, plus tu as d’étoiles.", "Six jobs in the carpenter’s notebook: a nail to drive, a tin to flatten, a brick to break… The fewer blows, the more stars.");
$("#attente .geste").innerHTML = d("<kbd>Clic</kbd> pour prendre le marteau. Maintiens pour le lever, relâche pour frapper.", "<kbd>Click</kbd> to pick up the hammer. Hold to raise it, release to strike.");
$("#attente .etat").textContent = d("On range l’établi.", "Setting up the bench."); if (EN) $("#attente h1").textContent = "The Hammer";
function tailler() { const q = Math.min(devicePixelRatio || 1, 2), l = Math.max(1, toile.clientWidth), h = Math.max(1, toile.clientHeight), part = Math.min(q, Math.sqrt(3.4e6 / (l * h))) * echelle; vue.taille(l, h, part); }
addEventListener("resize", () => pret && tailler());
// MARK: l'image
function boucle(t) {
  requestAnimationFrame(boucle); const dt = Math.max(0, Math.min(.1, (t - dernier) / 1000)); dernier = t; if (arret || gele) return;
  // L'image s'allège si l'ordinateur peine, et reprend sa finesse quand il respire. Avant le dessin : changer la taille l'efface.
  if (!LEGER && dt > 0) { if (dt > .024) { if (++lentes > 30 && echelle > .5) { echelle *= .85; lentes = vites = 0; tailler(); } } else { lentes = Math.max(0, lentes - .5); if (dt < .0175 && ++vites > 900 && echelle < 1) { echelle = Math.min(1, echelle / .85); vites = 0; tailler(); } } }
  avancer(dt);
}
function avancer(dt) {
  temps += dt;
  const r = toile.clientWidth / toile.clientHeight, v = regard.vue(), ray = regard.rayon(pointeur[0], pointeur[1], r); vise = e[0] ? [e[2], e[3], e[4]] : regard.surEtabli(ray);
  const k = dt * .55; let clavier = false; for (const [n, x, y] of [["ArrowLeft", -1, 0], ["ArrowRight", 1, 0], ["ArrowUp", 0, -1], ["ArrowDown", 0, 1]]) if (touches.has(n)) { clavier = true; if (tient()) { dx += x * k; dy += y * k; } else regard.tourner(x * k, y * k); }
  for (const [n, z] of [["+", 1], ["=", 1], ["-", -1]]) if (touches.has(n)) tient() ? approche += z * dt : regard.approcher(z * dt * 1.4, vise);
  du += dt;
  if (!enVol) {
    if (appuis.length) appui = appuis.shift(); const c = new Float32Array([...v.oeil, ...ray, ...v.droite, ...v.haut, dx, dy, approche]);
    ouvrier.postMessage({ dt: Math.min(du, .05), c, b: (appui ? 1 : 0) | (tient() && (droit || clavier) ? 2 : 0) | bits }); enVol = true; du = 0; dx = dy = approche = 0; bits = 0;
  }
  regard.avancer(dt, tient() ? [e[11], e[12], e[13]] : null, tient() ? vise : net); secousse *= Math.exp(-dt * 16); const w = regard.vue(); if (secousse > .01) { const a = secousse * .0011; w.oeil = w.oeil.map((x, i) => x + a * Math.sin(temps * (71 + 23 * i) + i)); }
  const f = $("#force"); f.hidden = !(tient() && appui && e[7] > .02); if (!f.hidden) { f.style.left = pointeur[0] * innerWidth - 29 + "px"; f.style.top = Math.min(innerHeight - 20, pointeur[1] * innerHeight + 34) + "px"; f.firstChild.style.width = e[7] * 100 + "%"; f.firstChild.className = e[7] > .9 ? "fort" : ""; }
  conseil(); vue.dessiner(w, regard.point, temps * 60);
}
// MARK: les gestes
const lire = x => { pointeur = [x.clientX / innerWidth, x.clientY / innerHeight]; }, appuyer = oui => { const a = appuis.length ? appuis.at(-1) : appui; if (oui === a) return; appuis.push(oui); if (oui) { appuiArme = tient() && e[6] === 4; leveMax = 0; } else if (appuiArme && tient()) { appuiArme = false; if (!libre) { carnet.coup(); compter(); } } };
const doigts = new Map; let ecart = 0;
toile.addEventListener("pointerdown", x => {
  sonner(); if (!pret) return; toile.setPointerCapture(x.pointerId); doigts.set(x.pointerId, [x.clientX, x.clientY]); if (doigts.size === 2) { appuyer(false); orbite = null; const [a, b] = [...doigts.values()]; ecart = Math.hypot(a[0] - b[0], a[1] - b[1]); return; }
  lire(x); if (x.button === 2) { droit = true; return; } if (x.button) return; if (!tient() && !verbe) orbite = [x.clientX, x.clientY]; else appuyer(true);
});
toile.addEventListener("pointermove", x => {
  const a = doigts.get(x.pointerId); if (a) { const X = (x.clientX - a[0]) / innerHeight, Y = (x.clientY - a[1]) / innerHeight; doigts.set(x.pointerId, [x.clientX, x.clientY]); if (doigts.size === 2) { const [p, q] = [...doigts.values()], n = Math.hypot(p[0] - q[0], p[1] - q[1]); regard?.approcher(Math.log(n / Math.max(1, ecart)), vise); regard?.tourner(X / 2, Y / 2); ecart = n; return; } if (droit && tient()) { dx += X; dy += Y; } else if (orbite || droit) regard?.tourner(X, Y); } lire(x);
});
for (const n of ["pointerup", "pointercancel"]) toile.addEventListener(n, x => { doigts.delete(x.pointerId); if (x.button === 2) droit = false; else { orbite = null; appuyer(false); } });
toile.addEventListener("contextmenu", x => x.preventDefault()); toile.addEventListener("dblclick", () => { if (pret && !tient() && !verbe) regard.recentrer(); });
toile.addEventListener("wheel", x => { x.preventDefault(); if (!pret) return; const z = -x.deltaY * (x.deltaMode ? .05 : x.ctrlKey ? .012 : .0022); tient() && !x.ctrlKey ? approche += z : regard.approcher(z, vise); }, { passive: false });
addEventListener("keydown", x => {
  if (x.ctrlKey || x.metaKey || x.altKey || !pret || arret) return; const c = x.key.length === 1 ? x.key.toLowerCase() : x.key; sonner(); if (!$("#fin").hidden) return; if (/^Arrow|^ $|^Backspace$/.test(x.key)) x.preventDefault();
  if (x.key === "Enter") { if (!x.repeat) appuyer(true); return; } touches.add(c); if (x.repeat) return;
  if (c === "f") bits |= 4; if (c === " ") bits |= 8; if (c === "Backspace") { bits |= 16; appuis = []; appui = false; appuiArme = false; } if (c === "q") bits |= 32; if (c === "c") regard.recentrer(); if (c === "r") recommencer(); if (c === "m" && son) { muet = !muet; son.gain.gain.value = muet ? 0 : 1.6; }
});
addEventListener("keyup", x => { touches.delete(x.key.length === 1 ? x.key.toLowerCase() : x.key); if (x.key === "Enter") appuyer(false); });
function relacher() { touches.clear(); if (appui || appuis.length) bits |= 16; appuis = []; appui = false; appuiArme = false; droit = false; orbite = null; doigts.clear(); }
addEventListener("blur", relacher); addEventListener("ricochet-menu", x => { arret = x.detail; relacher(); arret ? son?.suspend() : son?.resume(); });
document.addEventListener("visibilitychange", () => { if (document.hidden) { relacher(); son?.suspend(); } else if (!arret) son?.resume(); });
window.__scene = { aller(i) { carnet.rang = i; while (carnet.notes.length < i) carnet.notes.push({ titre: COMMANDES[carnet.notes.length].titre, coups: 1, etoiles: 3 }); carnet.zero(); ecrire(); }, geler(x) { gele = x; }, avancer, pointer(x, y) { pointeur = [x, y]; }, get pret() { return pret; }, get etat() { return { e: [...e], verbe, rang: carnet.rang, coups: carnet.coups, part: carnet.part, notes: carnet.notes, echelle, temps, aide: $("#aide").hidden ? "" : $("#aide").textContent, enVol }; }, place, regard: () => regard, vue,
  ecran(p) { const v = regard.vue(), q = p.map((x, i) => x - v.oeil[i]), s = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2], z = s(q, v.avant); return [(s(q, v.droite) / z / regard.tan / (toile.clientWidth / toile.clientHeight) + 1) / 2 * innerWidth, (1 - s(q, v.haut) / z / regard.tan) / 2 * innerHeight]; } };
