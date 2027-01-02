// La page : la main du joueur, les défis, l'image, ce qui s'affiche. La matière se calcule dans ouvrier.js.
import { rendu } from "./rendu.js"; import { AIRE } from "./nuances.js";
import { d, OUTILS, GESTES, OBJETS } from "./textes.js"; import { EPREUVES, LIBRE } from "./epreuves.js";
const $ = s => document.querySelector(s), E = window.ricochetEntrees, R = E.reglages, toile = $("#vue"), verre = $("#verre"), g2 = verre.getContext("2d"), essai = new URLSearchParams(location.search).has("essai"), NOMS = Object.keys(OBJETS), SALLE = [...NOMS, "rocher", "arbre"];
// La jarre a un couvercle et des mandarines qui bougent seuls : sa terre cuite pèse moins de la moitié du tout.
const CORPS = { jarre: .453 }, CLE = "ricochet-atelier-defis"; let faits = {}; try { faits = JSON.parse(localStorage.getItem(CLE)) ?? {}; } catch {}
let dessin, im, pret = false, joue = false, pause = false, gele = false, demande = false, attente = 0, temps = 0, finesse = 1, calcul = 0, stats, eveilles = 0;
let rang = 0, ep = EPREUVES[0], scene = 0, neuve = 0, gestes = 0, duree = 0, sur = 0, calme = 0, fini = null, tenu = false, etats = [], ralenti = false, lune = false, outil = "main"; const file = [];

// MARK: l'ouverture
$("h1").textContent = d("L’atelier", "The Workshop"); $("#ouverture .but").textContent = d("Coupe, lance, brûle, fais sauter : chaque objet réagit comme un vrai. Dix défis, puis la table est à toi.", "Cut, throw, burn, blow up: every object behaves like a real one. Ten challenges, then the table is yours.");
$(".bas").textContent = d("Tout se fait à la souris ou au pavé tactile. Échap met en pause et montre les commandes.", "Everything works with a mouse or a trackpad. Esc pauses and shows the controls.");
const commencer = $("#commencer"), libre = $("#libre"); commencer.textContent = d("Chargement…", "Loading…"); libre.textContent = LIBRE.nom; $("#reprendre").textContent = d("Recommencer", "Start again"); $("#ralenti").textContent = d("Ralenti", "Slow motion"); $("#encore").textContent = d("Recommencer", "Try again");
const premier = () => { const k = EPREUVES.findIndex((_, i) => !faits[i]); return k < 0 ? 0 : k; };
function defis() { $("#defis").replaceChildren(...EPREUVES.map((x, i) => { const l = document.createElement("li"), b = document.createElement("button"), s = document.createElement("span"); b.textContent = `${i + 1}. ${x.nom}`; s.textContent = faits[i] ? faits[i] <= x.gestes ? "★" : d("réussi", "done") : ""; b.append(s); b.disabled = !pret; b.onclick = () => entrer(i); l.append(b); return l; })); commencer.textContent = pret ? Object.keys(faits).length ? d("Continuer", "Continue") : d("Commencer", "Start") : commencer.textContent; commencer.disabled = libre.disabled = !pret; }
defis(); const ouvrier = new Worker("./ouvrier.js", { type: "module" }), TOTAL = 26.8e6; let images = 0, recu = 0;
const avancement = () => { if (!pret) commencer.textContent = d("Chargement ", "Loading ") + Math.min(99, Math.round(recu / TOTAL * 75 + images * 24)) + " %"; };
// Une panne en pleine partie ramène à l'accueil, avec de quoi repartir.
const panne = m => { if (window.__erreur) return; console.error(m); window.__erreur = m; joue = pret = false; son?.suspend(); document.exitPointerLock?.(); document.body.classList.remove("joue"); $("#dedans").hidden = true; $("#libre").hidden = $("#defis").hidden = true; g2.clearRect(0, 0, verre.width, verre.height); $("#ouverture .but").textContent = d("Le jeu s’est arrêté. Recharge la page pour continuer, tes défis réussis sont gardés.", "The game stopped. Reload the page to go on. Your finished challenges are saved."); $("#ouverture").hidden = false; commencer.disabled = false; commencer.textContent = d("Recharger", "Reload"); commencer.onclick = () => location.reload(); commencer.focus(); };
toile.addEventListener("webglcontextlost", () => panne("image perdue"));
const echec = m => { if (pret) return panne(m); console.error(m); commencer.disabled = true; commencer.textContent = /webgl2/.test(m) ? d("Ce navigateur n’affiche pas la 3D (WebGL 2).", "This browser cannot display 3D (WebGL 2).") : d("Le jeu n’a pas pu se charger. Recharge la page.", "The game could not load. Reload the page."); window.__erreur = m; };
ouvrier.onerror = x => echec(x.message); const attend = [];
ouvrier.onmessage = async ({ data: k }) => {
  if (k.recu) { recu = k.recu; avancement(); } if (k.erreur) echec(k.erreur);
  if (k.ouvert) try { dessin = await rendu(toile, k.lieu, k.fiches, k.images, x => { images = x; avancement(); }); pret = true; defis(); commencer.focus(); } catch (x) { echec(String(x?.message ?? x)); }
  if (k.neuve !== undefined) { dessin.oublier(); neuve = k.neuve; }
  if (k.image) { im = k.image; im.rangs = SALLE.map((_, i) => i); for (const t of k.tailles) dessin?.ajouter(t); calcul = k.duree; eveilles = k.eveilles; tenu = k.tenu; lire(); demande = false; attend.splice(0).forEach(f => f()); }
};
ouvrier.postMessage({ ouvrir: NOMS });

// MARK: la partie
commencer.onclick = () => entrer(premier()); libre.onclick = () => entrer(-1);
function entrer(k) { if (!pret) return; rang = k; ep = k < 0 ? LIBRE : EPREUVES[k]; outil = ep.outils[0]; oeil.lacet = .28; oeil.haut = .3; [VISE[1], oeil.loin] = ep.vue; recommencer(); joue = true; pause = false; $("#ouverture").hidden = true; $("#dedans").hidden = false; sonner(); toile.focus(); }
function recommencer() { file.length = 0; trait = null; charge = 0; gestes = duree = sur = calme = 0; fini = null; etats = []; ralenti = false; $("#resultat").hidden = true; $("#conseil").hidden = false; ouvrier.postMessage({ scene: ep.scene, numero: ++scene, gravite: lune ? 1.62 : 9.81 }); afficher(); }
const suite = () => entrer(rang < 0 || rang === EPREUVES.length - 1 ? -1 : rang + 1);
$("#reprendre").onclick = $("#encore").onclick = () => { recommencer(); toile.focus(); }; $("#suivant").onclick = $("#apres").onclick = suite; $("#ralenti").onclick = () => { ralenti = !ralenti; afficher(); toile.focus(); };
function lire() { if (neuve !== scene) { etats = []; return; } const q = im.objets; etats = []; for (let i = 0; i < q.length; i += 16) if (q[i + 2]) etats.push({ e: q[i], n: SALLE[q[i + 1]], part: q[i + 3], gros: Math.min(1, q[i + 4] / (CORPS[SALLE[q[i + 1]]] ?? 1)), x: q[i + 5], y: q[i + 6], z: q[i + 7], droit: q[i + 8], roussi: q[i + 9], coupes: q[i + 10], bouts: q[i + 11], loin: Math.hypot(q[i + 5] - q[i + 13], q[i + 7] - q[i + 15]) }); }
function juger(dt) {
  if (rang < 0 || fini || etats.length < ep.scene.length) return; if (gestes) duree += dt; const m = { tenu }, non = ep.perdu?.(etats, m); if (non) return conclure(false, non);
  sur = gestes && ep.gagne(etats, m) ? sur + dt : 0; if (sur > (ep.calme ?? .5)) return conclure(true);
  if (ep.temps && duree > ep.temps) return conclure(false, d("Le temps est écoulé.", "Time is up."));
  if (ep.essais && gestes >= ep.essais) { calme += dt; if (calme > 4.5) return conclure(false, d("Le mur tient encore. Essaie plus près, avec une plus grosse charge.", "The wall is still standing. Get closer, with a bigger charge.")); }
}
function conclure(bien, mot) {
  fini = { bien }; if (bien) { faits[rang] = Math.min(faits[rang] ?? 99, gestes); try { localStorage.setItem(CLE, JSON.stringify(faits)); } catch {} defis(); }
  const g = n => d(n > 1 ? `${n} gestes` : "un geste", n > 1 ? `${n} moves` : "one move"); $("#resultat h2").textContent = bien ? gestes <= ep.gestes ? d("Parfait ★", "Perfect ★") : d("Réussi", "Done") : d("Raté", "Missed"); $("#resultat p").textContent = bien ? ep.temps ? d(`En ${Math.ceil(duree)} secondes.`, `In ${Math.ceil(duree)} seconds.`) : gestes <= ep.gestes ? d(`En ${g(gestes)}.`, `In ${g(gestes)}.`) : d(`En ${g(gestes)}. L’étoile se gagne en ${g(ep.gestes)}.`, `In ${g(gestes)}. The star takes ${g(ep.gestes)}.`) : mot;
  $("#apres").textContent = rang === EPREUVES.length - 1 ? LIBRE.nom : d("Défi suivant", "Next challenge"); $("#resultat").hidden = false; $("#conseil").hidden = true; (bien ? $("#apres") : $("#encore")).focus();
}
let vu = ""; function afficher() {
  const s = rang < 0 ? null : ep.suivi && etats.length ? ep.suivi(etats) : null, reste = ep.temps ? Math.max(0, Math.ceil(ep.temps - duree)) : 0, cle = [rang, scene, outil, ralenti, lune, s?.toFixed(2), reste, gestes].join("|"); if (cle === vu) return; vu = cle;
  $("#but b").textContent = rang < 0 ? ep.nom : d(`Défi ${rang + 1} sur ${EPREUVES.length}`, `Challenge ${rang + 1} of ${EPREUVES.length}`) + (ep.temps ? `, ${reste} s` : ""); $("#but p").textContent = ep.but; $("#but i").hidden = s === null; if (s !== null) $("#but u").style.width = s * 100 + "%";
  $("#conseil").textContent = GESTES[outil]; $("#ralenti").setAttribute("aria-pressed", ralenti); $("#suivant").textContent = rang < 0 ? d("Les défis", "Challenges") : rang === EPREUVES.length - 1 ? LIBRE.nom : d("Défi suivant", "Next challenge"); $("#suivant").onclick = rang < 0 ? revenir : suite;
  $("#outils").replaceChildren(...OUTILS.map((o, i) => { const b = document.createElement("button"), t = document.createElement("small"); t.textContent = i + 1; b.append(t, o.nom); b.disabled = !ep.outils.includes(o.id); b.setAttribute("aria-pressed", outil === o.id); b.onclick = () => { prendre(o.id); toile.focus(); }; return b; }));
  const p = $("#objets"); p.hidden = rang >= 0; if (rang < 0) { const b = (t, f, c = "") => { const x = document.createElement("button"); x.textContent = t; x.className = c; x.onclick = () => { f(x); toile.focus(); }; return x; }, l = b(d("Gravité de la Lune", "Moon gravity"), () => { lune = !lune; ouvrier.postMessage({ gravite: lune ? 1.62 : 9.81 }); afficher(); }, "large"); l.setAttribute("aria-pressed", lune); p.replaceChildren(...NOMS.map(n => b(OBJETS[n], () => nombre() >= PLEIN ? plein() : ouvrier.postMessage({ poser: [n, AIRE[0] + (Math.random() - .5) * 1.1, .02, AIRE[1] + .2 + Math.random() * .6, Math.random() * 6] }))), l); }
}
// Au-delà, le jeu ralentirait. `etats` ne garde que les objets de départ : on compte ici tous ceux qui restent.
const PLEIN = 60, nombre = () => { let k = 0; for (let i = 3; i < im.objets.length; i += 16) k += im.objets[i] > 0; return k; }, plein = () => { $("#conseil").textContent = d("Il n’y a plus de place. Recommence pour vider la table.", "No room left. Start again to clear the table."); };
function revenir() { joue = false; $("#dedans").hidden = true; $("#ouverture").hidden = false; g2.clearRect(0, 0, verre.width, verre.height); defis(); commencer.focus(); }
const prendre = o => { if (!ep.outils.includes(o)) return; lacher(); outil = o; trait = null; charge = 0; afficher(); };

// MARK: le son
let son; async function sonner() {
  if (son) { son.resume(); return; }
  try { son = new AudioContext({ sampleRate: 48000, latencyHint: "interactive" }); await son.audioWorklet.addModule("./voie.js"); const n = new AudioWorkletNode(son, "atelier", { numberOfInputs: 0, outputChannelCount: [2] }), c = new MessageChannel; n.connect(son.destination); n.port.postMessage(c.port1, [c.port1]); ouvrier.postMessage({ volume: R.volume }); ouvrier.postMessage({ voie: c.port2 }, [c.port2]); } catch (x) { console.warn(x); son = null; }
}
addEventListener("atelier-reglages", () => ouvrier.postMessage({ volume: R.volume }));

// MARK: l'œil et la main
const oeil = { lacet: .28, haut: .3, loin: 2.35 }, VISE = [AIRE[0], .5, AIRE[1]], FOC = 2, bas = new Set(); let tourne = null, trait = null, charge = 0, appui = 0, prise = false, souris = [innerWidth / 2, innerHeight / 2];
const regard = () => { const c = Math.cos(oeil.haut), v = [-Math.sin(oeil.lacet) * c, -Math.sin(oeil.haut), -Math.cos(oeil.lacet) * c]; return { oeil: VISE.map((x, i) => x - v[i] * oeil.loin), vers: v, focale: FOC }; };
function rayon([x, y]) { const r = regard(), f = r.vers, l = Math.hypot(f[0], f[2]), D = [-f[2] / l, 0, f[0] / l], U = [-D[2] * f[1], D[2] * f[0] - D[0] * f[2], D[0] * f[1]], a = (x / innerWidth * 2 - 1) * innerWidth / innerHeight / FOC, b = (1 - y / innerHeight * 2) / FOC, v = f.map((q, i) => q + D[i] * a + U[i] * b), n = Math.hypot(...v); return { o: r.oeil, d: v.map(q => q / n) }; }
const faire = (quoi, p, plus = {}) => file.push({ quoi, ...rayon(p), ...plus }), compter = () => { if (!fini) gestes++; }, lacher = () => { if (prise) { file.push({ quoi: "lacher", ...rayon(souris) }); prise = false; if (tenu) compter(); } };
const tourner = (x, y) => { oeil.lacet -= x * R.souris; oeil.haut = Math.max(.02, Math.min(1.35, oeil.haut + y * R.souris)); }, approcher = k => { oeil.loin = Math.max(.9, Math.min(6, oeil.loin * k)); };
const force = () => Math.min(1, (performance.now() - appui) / 900);
toile.addEventListener("pointerdown", x => {
  if (!joue || pause) return; toile.setPointerCapture(x.pointerId); souris = [x.clientX, x.clientY]; if (x.button === 2 || x.altKey) { tourne = souris; return; } if (x.button) return;
  if (outil === "main") { faire("attraper", souris, { sauf: ep.fixes }); prise = true; } else if (outil === "lame") trait = [souris, souris]; else if (outil === "marteau" || outil === "dynamite") { appui = performance.now(); charge = 1; } else { faire(outil === "pistolet" ? "tirer" : "allumer", souris); compter(); }
});
toile.addEventListener("pointermove", x => { const p = [x.clientX, x.clientY]; if (tourne) { tourner((p[0] - tourne[0]) / innerHeight * 3, (p[1] - tourne[1]) / innerHeight * 2); tourne = p; return; } souris = p; if (trait) trait[1] = p; });
addEventListener("pointerup", x => { if (tourne) { tourne = null; return; } if (x.button) return; if (prise) lacher(); if (trait) { const [a, b] = trait; if (Math.hypot(a[0] - b[0], a[1] - b[1]) > 24) { faire("couper", a, { d2: rayon(b).d }); compter(); } trait = null; } if (charge) { faire(outil === "marteau" ? "frapper" : "exploser", souris, { force: force() }); compter(); charge = 0; } });
addEventListener("pointercancel", () => { tourne = trait = null; charge = 0; lacher(); }); addEventListener("contextmenu", x => x.preventDefault());
addEventListener("wheel", x => { if (!joue || pause) return; x.preventDefault(); const k = Math.sign(x.deltaY) * Math.min(Math.abs(x.deltaY), 60); if (prise) file.push({ quoi: "pousser", ...rayon(souris), force: -k * .004 }); else if (x.ctrlKey || Math.abs(x.deltaY) >= Math.abs(x.deltaX)) approcher(Math.exp(k * .0025)); else tourner(x.deltaX / innerHeight * 1.5, 0); }, { passive: false });
addEventListener("keydown", x => {
  if (!joue || pause || x.ctrlKey || x.metaKey || x.altKey) return; const k = x.code; if (/^Arrow/.test(k)) x.preventDefault(); if (x.key === "+" || x.key === "=") approcher(.9); if (x.key === "-") approcher(1.11); if (x.repeat) return; bas.add(k);
  const l = x.key.toLowerCase(); if (/^(Digit|Numpad)[1-6]$/.test(k)) prendre(OUTILS[+k.at(-1) - 1].id); if (l === "r") recommencer(); if (l === "t") { ralenti = !ralenti; afficher(); } if (l === "n") rang < 0 ? revenir() : suite();
});
addEventListener("keyup", x => bas.delete(x.code)); addEventListener("blur", () => { bas.clear(); trait = null; charge = 0; lacher(); if (joue && !pause && !essai) E.menu(true); }); document.addEventListener("visibilitychange", () => { if (document.hidden && joue && !pause) E.menu(true); });
addEventListener("ricochet-menu", x => { if (!joue) return; pause = x.detail; bas.clear(); if (pause) { trait = tourne = null; charge = 0; lacher(); setTimeout(() => pause && son?.suspend(), 250); } else { son?.resume(); toile.focus(); } }); E.but = () => joue ? ep.but : "";

// MARK: chaque image
function tracer() {
  const r = Math.min(devicePixelRatio || 1, 2), L = innerWidth, H = innerHeight; if (verre.width !== Math.round(L * r) || verre.height !== Math.round(H * r)) { verre.width = L * r; verre.height = H * r; } g2.setTransform(r, 0, 0, r, 0, 0); g2.clearRect(0, 0, L, H); g2.lineCap = "round";
  const ligne = (f, c, l) => { g2.strokeStyle = c; g2.lineWidth = l; g2.beginPath(); f(); g2.stroke(); };
  if (trait) for (const [c, l] of [["#15202c99", 5], ["#fdf8ea", 2]]) ligne(() => { g2.moveTo(...trait[0]); g2.lineTo(...trait[1]); }, c, l);
  if (charge) for (const [c, l] of [["#15202c99", 8], ["#ffe9a8", 4]]) ligne(() => g2.arc(...souris, 26, -Math.PI / 2, -Math.PI / 2 + Math.PI * 2 * Math.max(.02, force())), c, l);
  toile.style.cursor = prise ? "grabbing" : outil === "main" ? "grab" : "crosshair";
}
function options() { const r = Math.min(devicePixelRatio || 1, 2), k = Math.min(1, Math.sqrt(3.2e6 / (innerWidth * innerHeight * r * r))); return { finesse: k * r * finesse, herbe: finesse > .8 ? 1 : .75, temps, mal: 0, gris: 0 }; }
function peindre() { stats = dessin.peindre(im, regard(), options()); }
function demander(dt) {
  const a = k => bas.has(k) ? 1 : 0; if (prise) { const p = a("ArrowUp") - a("ArrowDown"); if (p) file.push({ quoi: "pousser", ...rayon(souris), force: p * dt * 1.2 }); tourner((a("ArrowRight") - a("ArrowLeft")) * dt * -1.4, 0); file.push({ quoi: "tenir", ...rayon(souris) }); } else tourner((a("ArrowLeft") - a("ArrowRight")) * dt * 1.4, (a("ArrowUp") - a("ArrowDown")) * dt);
  const r = regard(), v = ralenti ? .2 : 1; demande = true; temps += dt * v; ouvrier.postMessage({ dt, allure: v, regard: [...r.oeil, ...r.vers, r.focale], gestes: file.splice(0) }); juger(dt * v);
}
let avant = 0, lent = 0; function boucle(t) {
  requestAnimationFrame(boucle); const ecart = Math.max(0, (t - avant) / 1000); avant = t; if (!joue || pause || gele || !im) return; attente += ecart; if (demande) return; const dt = Math.min(.05, attente); attente = 0; demander(dt); afficher(); tracer(); peindre();
  if (!essai && dt < .05) { if (dt > .024 && calcul < 12) { lent += dt; if (lent > 1.6 && finesse > .5) { finesse *= .85; lent = 0; } } else lent = Math.max(0, lent - dt * .5); }
}
requestAnimationFrame(boucle);
if (essai) window.__atelier = { get pret() { return pret; }, get etats() { return etats; }, get fini() { return fini; }, get gestes() { return gestes; }, get duree() { return duree; }, get calcul() { return calcul; }, get im() { return im; }, get stats() { return stats; }, get eveilles() { return eveilles; }, entrer, prendre, rayon, oeil, geler: x => { gele = x; }, pas: dt => new Promise(f => { attend.push(f); demander(dt); }), peindre: () => { afficher(); tracer(); peindre(); dessin.gl.finish(); return stats; }, projeter: p => { const r = regard(), f = r.vers, l = Math.hypot(f[0], f[2]), D = [-f[2] / l, 0, f[0] / l], U = [-D[2] * f[1], D[2] * f[0] - D[0] * f[2], D[0] * f[1]], v = p.map((x, i) => x - r.oeil[i]), s = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2], z = s(v, f); return [(1 + s(v, D) / z * FOC * innerHeight / innerWidth) / 2 * innerWidth, (1 - s(v, U) / z * FOC) / 2 * innerHeight]; } };
