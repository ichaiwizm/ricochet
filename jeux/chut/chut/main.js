// La page : entrées, voix, textes, parties gardées. Les règles et la préparation de l'image sont dans chut.wasm.
import chut from "./chut.mjs";
import { gravure } from "./gravure.js";
import { anglais, d, dire, but } from "./textes.js";
import { deplier } from "./pli.js";
const $ = s => document.querySelector(s), E = window.ricochetEntrees, R = E.reglages, GARDE = "ricochet-chut-partie", toile = $("#vue"), essai = new URLSearchParams(location.search).has("essai");
let M, image, pieces = {}, joue = false, pause = false, gele = false, temps = 0, graine = 1, dernier = "", depuis = 0, vu = "", dit = null, conseil = "", conseilT = 0, aTourne = 0, aLampe = false, aMarche = 0;
const S = p => M.UTF8ToString(p), T = s => { const n = M.lengthBytesUTF8(s) + 1, p = M._malloc(n); M.stringToUTF8(s, p, n); return p; };

// MARK: l'ouverture
$("h1").textContent = d("Chut", "Hush"); $(".ou").textContent = d("Au casque, dans le noir", "With headphones, in the dark");
$(".but").textContent = d("Ton grand-père est mort il y a trois semaines. Cette nuit, sa maison t’a appelé. Entre, comprends, et ressors. Ce qui marche là-dedans ne voit rien, mais entend tout.", "Your grandfather died three weeks ago. Tonight, his house called you. Get in, understand, and get out. What walks in there sees nothing, but hears everything.");
function touches() {
  $("#ouverture ul").replaceChildren(...[[E.lettres, d("marcher", "walk"), d("souris", "mouse"), d("regarder", "look")], ["F", d("tenir pour tourner la manivelle : elle éclaire, et elle s’entend", "hold to wind the lamp: it lights, and it can be heard")], ["E", d("ouvrir, prendre, lire", "open, take, read"), d("Espace", "Space"), d("retenir ton souffle", "hold your breath")]].map(l => { const li = document.createElement("li"); l.forEach((t, i) => { if (i % 2) li.append(t + "   "); else { const k = document.createElement("kbd"); k.textContent = t; li.append(k); } }); return li; }));
}
touches(); setTimeout(touches, 400); $(".bas").textContent = d("Jeu d’horreur, bruits soudains. Une demi-heure environ. Échap met en pause.", "A horror game with sudden noises. About half an hour. Esc pauses."); $("#note small").textContent = d("E ou clic pour reposer", "E or click to put it down");
const commencer = $("#commencer"), neuf = $("#neuf"), gardee = () => { try { const g = JSON.parse(localStorage.getItem(GARDE)); return g?.v === 1 && g.etat ? g : null; } catch { return null; } };
function ouvrir() { const g = gardee(); commencer.disabled = !M; commencer.textContent = !M ? d("Chargement…", "Loading…") : g ? d("Reprendre", "Continue") : d("Commencer", "Start"); neuf.hidden = !g || !M; neuf.textContent = d("Repartir du début", "Start over"); neuf.dataset.sur = ""; if (M) commencer.focus(); }
neuf.onclick = () => { if (neuf.dataset.sur) lancer(null); else { neuf.dataset.sur = 1; neuf.textContent = d("Effacer la partie ? Oui", "Erase your game? Yes"); } };
commencer.onclick = () => lancer(gardee());
async function charger() {
  ouvrir(); const noms = ["monde.bin", "rodeur.bin", "tenus.bin", "lieu.json", "recit.json"]; const arrivee = new Map();
  const lire = async nom => { const r = await fetch("maison/" + nom); if (!r.ok) throw Error(nom + " " + r.status); const e = [0, Number(r.headers.get("content-length")) || 1]; arrivee.set(nom, e);
    return deplier(r, { avancer: (part, recu) => { e[0] = Math.min(recu, e[1]); let a = 0, b = 0; for (const [x, y] of arrivee.values()) { a += x; b += y; } const p = arrivee.size < noms.length ? 0 : Math.floor(100 * a / b); commencer.textContent = d("Chargement ", "Loading ") + Math.min(99, p) + " %"; } }); };
  const [m, ...f] = await Promise.all([chut(), ...noms.map(lire)]); M = m; f.forEach((o, i) => { const p = M._ch_place(i, o.length); M.HEAPU8.set(o, p); });
  const e = S(M._ch_ouvrir()); if (e) throw Error(e); for (const p of JSON.parse(new TextDecoder().decode(f[3])).pieces) { const [a, b, c, g] = p.boite; pieces[p.id] = [Math.abs(c - a), Math.abs(g - b), Math.abs(p.z[1] - p.z[0]), p.absorbe ?? .5]; }
  image = gravure(toile, M); entrees = M._malloc(20); ouvrir();
}
let entrees;
charger().catch(e => { console.error(e); M = null; commencer.disabled = true; commencer.textContent = String(e.message) === "webgl2" ? d("Ce navigateur n’affiche pas la 3D (WebGL 2).", "This browser cannot display 3D (WebGL 2).") : d("Le jeu n’a pas pu se charger. Recharge la page.", "The game could not load. Reload the page."); });

// MARK: la partie
function lancer(g) {
  if (!M) return; graine = g?.graine ?? (Math.random() * 4294967295 >>> 0 || 1); const a = T(g?.etat ?? ""), e = S(M._ch_commencer(graine, R.intensite / 2, a)); M._free(a);
  if (e) { if (g) { oublier(); ouvrir(); return; } throw Error(e); }
  temps = 0; depuis = 0; vu = ""; conseil = ""; aTourne = g ? 9 : 0; aMarche = g ? 9 : 0; accroupi = false; agir = passer = false; const v = vue(); cap = v[3]; site = v[4]; douxC = cap; douxS = site;
  $("#ouverture").hidden = true; $("#dedans").hidden = false; document.body.classList.add("joue"); joue = true; pause = false; parler({ taire: true }); sonner(); tenir(); toile.focus(); garder();
}
const oublier = () => { try { localStorage.removeItem(GARDE); } catch {} };
function garder() { depuis = 0; if (!joue) return; const etat = vue()[10] ? "" : S(M._ch_sauver()); if (!etat) { oublier(); return; } if (etat === dernier) return; dernier = etat; try { localStorage.setItem(GARDE, JSON.stringify({ v: 1, graine, etat })); } catch {} }
function finir() { joue = false; oublier(); parler({ taire: true }); son?.suspend(); rendre(); document.body.classList.remove("joue"); $("#dedans").hidden = true; $("#note").hidden = true; $("#ouverture").hidden = false; ouvrir(); }
const vue = () => { const p = M._ch_vue() >> 2; return M.HEAPF32.subarray(p, p + 16); };

// MARK: le son
let son, ouvrier, pretSon = false; const attente = [];
const parler = (m, t) => { if (!ouvrier) return; if (pretSon) ouvrier.postMessage(m, t); else if (m.voie || m.volume !== undefined) attente.push([m, t]); };
async function sonner() {
  if (son) { son.resume(); return; }
  try {
    son = new AudioContext({ sampleRate: 48000, latencyHint: "interactive" }); ouvrier = new Worker("./ouvrier.js", { type: "module" }); ouvrier.onmessage = () => { pretSon = true; for (const [m, t] of attente) ouvrier.postMessage(m, t ?? []); };
    await son.audioWorklet.addModule("./voie.js"); const n = new AudioWorkletNode(son, "chut", { numberOfInputs: 0, outputChannelCount: [2] }), c = new MessageChannel; n.connect(son.destination); n.port.postMessage(c.port1, [c.port1]); parler({ volume: R.volume }); parler({ voie: c.port2 }, [c.port2]);
  } catch (e) { console.warn(e); son = null; $("#arret").textContent = d("Pas de son : ce jeu se joue à l’oreille.", "No sound: this game is played by ear."); }
}
function entendre(dt, arret) { const v = vue(), p = pieces[dit?.piece] ?? [5, 5, 2.5, .5]; parler({ a: Float32Array.of(v[0], v[1], v[2], v[3], v[4], v[5], ...p), l: S(M._ch_bruits(arret ? 1 : 0)), dt, pause: arret ? 1 : 0 }); }
addEventListener("chut-reglages", () => { parler({ volume: R.volume }); });

// MARK: les mains
let cap = 0, site = 0, douxC = 0, douxS = 0, accroupi = false, agir = false, passer = false, clic = false, glisse = null; const bas = new Set();
const lit = () => dit?.textes.some(t => t[0] === "note");
function regarder(x, y) { const k = .0021 * R.souris; cap -= x * k; site = Math.max(-1.4, Math.min(1.4, site - y * k)); }
function tenir() { if (!essai && toile.requestPointerLock && document.pointerLockElement !== toile) { const p = toile.requestPointerLock(); p?.catch?.(() => {}); } }
// tenue : le pointeur est pris par la partie en cours. Rendu alors sans qu'on l'ait demandé, c'est Échap ou une vraie perte : la pause s'ouvre.
// L'annonce arrive parfois en retard, sur une machine lente : un pointeur rendu pour la pause et annoncé après la reprise se reprend, sans rouvrir la pause.
let tenue = false;
const rendre = () => { tenue = false; document.exitPointerLock?.(); };
document.addEventListener("pointerlockchange", () => {
  if (document.pointerLockElement) { tenue = joue && !pause; if (!tenue) rendre(); return; }
  const perdue = tenue; tenue = false; if (!joue || pause) return;
  if (!perdue) tenir(); else if (document.hasFocus()) E.menu(true);
});
addEventListener("keydown", e => {
  if (!joue || pause || e.ctrlKey && e.code !== "ControlLeft" || e.metaKey) return; if (/^(Key[WASDEFCH]|Arrow|Space|Shift|Enter)/.test(e.code)) e.preventDefault(); if (e.repeat) return; bas.add(e.code);
  if (e.code === "KeyE" || e.code === "Enter") { if (lit()) passer = true; else agir = true; } if (e.code === "KeyC") accroupi = !accroupi; if (e.code === "KeyH") conseiller(but(dit?.etape), 8);
});
addEventListener("keyup", e => bas.delete(e.code)); addEventListener("blur", () => { bas.clear(); clic = false; if (joue && !pause && !essai) E.menu(true); }); document.addEventListener("visibilitychange", () => { if (document.hidden && joue && !pause) E.menu(true); });
toile.addEventListener("pointerdown", e => { if (!joue || pause || e.button) return; if (document.pointerLockElement !== toile) { tenir(); glisse = [e.clientX, e.clientY]; } if (lit()) passer = true; else clic = true; });
$("#note").addEventListener("pointerdown", () => { passer = true; }); addEventListener("pointerup", () => { clic = false; glisse = null; });
addEventListener("pointermove", e => { if (!joue || pause || lit()) return; if (document.pointerLockElement === toile) regarder(Math.max(-180, Math.min(180, e.movementX)), Math.max(-180, Math.min(180, e.movementY))); else if (glisse) { regarder(2 * (e.clientX - glisse[0]), 2 * (e.clientY - glisse[1])); glisse = [e.clientX, e.clientY]; } });
addEventListener("ricochet-menu", e => {
  if (!joue) return; pause = e.detail; bas.clear(); clic = agir = passer = false;
  if (pause) { rendre(); document.body.classList.remove("joue"); entendre(0, true); garder(); niveau = R.intensite; setTimeout(() => { if (pause) son?.suspend(); }, 400); }
  else {
    // Changer l'intensité garde l'endroit exact de la partie.
    if (niveau !== R.intensite) { const a = T(S(M._ch_sauver())); M._ch_commencer(graine, R.intensite / 2, a); M._free(a); }
    document.body.classList.add("joue"); son?.resume(); tenir();
  }
}); let niveau = R.intensite;
E.but = () => joue ? but(dit?.etape) : "";

// MARK: ce qui se lit
function conseiller(t, s) { conseil = t; conseilT = s; }
function aider(dt, v) {
  const marche = bas.has("KeyW") || bas.has("KeyA") || bas.has("KeyS") || bas.has("KeyD") || [...bas].some(k => k.startsWith("Arrow")); if (marche && v[6] < .5) aMarche += dt; if (v[9]) { aLampe = true; if (v[7] > .3) aTourne += dt; } else aLampe = false;
  conseilT -= dt; if (conseilT > 0) return; conseil = ""; if (v[6] > .5 || lit()) return;
  if (dit.etape === "arrivee" && !aLampe) conseil = (aMarche < 1.2 ? E.lettres + d(" pour marcher, la souris pour regarder. ", " to walk, mouse to look. ") : "") + but("arrivee");
  else if (aLampe && aTourne < 2) conseil = d("Maintiens F ou le clic : la manivelle éclaire. Elle s’entend aussi.", "Hold F or click: the crank gives light. It can be heard, too.");
}
function ecrire() {
  const cle = JSON.stringify(dit) + conseil; if (cle === vu) return; vu = cle; const t = dit.textes, note = t.find(x => x[0] === "note");
  $("#note").hidden = !note; if (note) $("#note p").textContent = dire(note[1]); $("#titre").textContent = dire(t.find(x => x[0] === "titre")?.[1] ?? ""); $("#dit").replaceChildren(...t.filter(x => x[0] !== "note" && x[0] !== "titre").map(x => { const p = document.createElement("p"); p.textContent = dire(x[1]); return p; }));
  const w = $("#verbe"); w.replaceChildren(); if (dit.viser && !note) { const k = document.createElement("kbd"); k.textContent = "E"; w.append(k, dire(dit.viser)); } $("#point").className = dit.viser ? "vise" : ""; $("#conseil").textContent = conseil;
}

// MARK: chaque image
let echelle = 1, lent = 0, vite = 0;
function taille() { const r = Math.min(devicePixelRatio || 1, 2), k = Math.min(1, Math.sqrt(3.6e6 / (innerWidth * innerHeight * r * r))) * echelle * r; return [Math.max(2, Math.round(innerWidth * k)), Math.max(2, Math.round(innerHeight * k))]; }
function avancer(dt) {
  const k = 1 - Math.exp(-dt * 34); douxC += (cap - douxC) * k; douxS += (site - douxS) * k; const a = c => bas.has(c) ? 1 : 0;
  M.HEAPF32.set([a("KeyW") + a("ArrowUp") - a("KeyS") - a("ArrowDown"), a("KeyD") + a("ArrowRight") - a("KeyA") - a("ArrowLeft"), douxC, douxS, R.tete ? 1 : 0].map((x, i) => i < 2 ? Math.max(-1, Math.min(1, x)) : x), entrees >> 2);
  const tient = a("KeyE") || a("Enter") || agir; M._ch_avancer(entrees, (a("ShiftLeft") || a("ShiftRight") ? 1 : 0) | (accroupi ? 2 : 0) | (a("Space") ? 4 : 0) | (a("KeyF") || clic ? 8 : 0) | (agir ? 16 : 0) | (passer ? 32 : 0) | (tient ? 64 : 0), dt); agir = passer = false;
  const v = vue(); if (v[6] > .99) { cap = douxC = v[3]; site = douxS = v[4]; } temps += dt; depuis += dt; dit = JSON.parse(S(M._ch_dire())); aider(dt, v); if (depuis > 5) garder(); if (v[10]) finir();
}
function peindre() { const [l, h] = taille(); image.peindre(l, h, temps); }
let avant = 0; function boucle(t) {
  requestAnimationFrame(boucle); const ecart = (t - avant) / 1000; avant = t; if (!joue || pause || gele) return; const dt = Math.min(.05, Math.max(.001, ecart));
  avancer(dt); if (!joue) return; entendre(dt, false); ecrire(); peindre();
  // Sur une puce modeste, moins de points plutôt que moins d'images.
  if (!essai && ecart < .2) { if (ecart > .024) { lent += ecart; if (lent > 1.6 && echelle > .5) { echelle *= .84; lent = 0; } } else lent = Math.max(0, lent - ecart * .5); }
}
requestAnimationFrame(boucle);
if (essai) window.__chut = { get pret() { return !!image; }, lancer, geler: x => { gele = x; }, avancer, peindre, ecrire, vue: () => [...vue()], get dit() { return dit; }, get M() { return M; }, get echelle() { return echelle; }, get triangles() { return image.triangles; }, viser: (c, s) => { cap = douxC = c; site = douxS = s; }, bas };
