// La partie : les livraisons, le volant, la caméra, ce qui s'affiche.
import { rendu } from "./rendu.js"; import { ouvrir, CORPS } from "./monde.js"; import { creerSon } from "./son.js"; import { LIVRAISONS, BOSSES, TREMPLINS, DEPART, MARCHE, routeZ, routeP } from "./trajet.js";
const $ = s => document.querySelector(s), E = window.ricochetEntrees, R = E.reglages, d = (f, e) => E.anglais ? e : f, essai = new URLSearchParams(location.search).has("essai"), toile = $("#vue"), son = creerSon(R), CLE = "ricochet-pasteques-livraisons";
let faits = {}; try { faits = JSON.parse(localStorage.getItem(CLE)) ?? {}; } catch {}
let monde, dessin, pret = false, joue = false, pause = false, gele = false, rang = 0, L = LIVRAISONS[0], temps = 0, duree = 0, parti = false, fini = null, arret = 0, bord = { v: 0, regime: 700, rapport: 0, droit: 1, volant: 0, sol: 6 }, bilan = { bord: 0, entieres: 0 }, avantBord = 0, vue = 0, finesse = 1, stats, renverse = 0;
const NOMS = [d("Première tournée", "First delivery"), d("Grosse commande", "Big order"), d("Avant la fermeture", "Before closing time")], min = s => `${Math.floor(s / 60)}:${String(Math.floor(s % 60)).padStart(2, "0")}`;

// MARK: l'accueil
$("h1").textContent = d("La route aux pastèques", "Melon Run"); $("#ouverture .but").textContent = d("Conduis le camion jusqu’au marché, de l’autre côté de la vallée. Chaque bosse peut faire sauter une pastèque hors de la benne.", "Drive the truck to the market on the far side of the valley. Any bump can throw a melon out of the back."); $("#encore").textContent = d("Recommencer", "Try again");
const bas = () => { $(".bas").textContent = pret ? d(`${E.lettres} ou les flèches pour conduire. Échap pour la pause et les commandes.`, `${E.lettres} or the arrows to drive. Esc for the pause menu and controls.`) : ""; };
function accueil(message) {
  const premier = LIVRAISONS.findIndex((_, i) => !faits[i]); $("#livraisons").replaceChildren(...LIVRAISONS.map((l, i) => { const x = document.createElement("li"), b = document.createElement("button"), s = document.createElement("small"); b.textContent = NOMS[i]; s.textContent = message && !i ? message : faits[i] ? "★".repeat(faits[i].etoiles) + "☆".repeat(3 - faits[i].etoiles) : d(`${l.charge} pastèques, ${min(l.temps)}`, `${l.charge} melons, ${min(l.temps)}`); b.append(s); b.disabled = !pret; b.className = i === premier ? "suite" : ""; b.onclick = () => entrer(i); x.append(b); return x; })); bas();
}
accueil(d("Chargement…", "Loading…")); let recu = 0, images = 0; const TOTAL = 15.04e6, avancement = () => { if (!pret) accueil(d("Chargement ", "Loading ") + Math.min(99, Math.round(recu / TOTAL * 75 + images * 24)) + " %"); };
const panne = m => { if (window.__erreur) return; console.error(m); window.__erreur = String(m); joue = pret = false; son.suspendre(); $("#dedans").hidden = true; $("#ouverture").hidden = false; $("#ouverture .but").textContent = /webgl2/.test(m) ? d("Ce navigateur n’affiche pas la 3D (WebGL 2).", "This browser cannot display 3D (WebGL 2).") : d("Le jeu s’est arrêté. Recharge la page pour reprendre la route.", "The game stopped. Reload the page to get back on the road."); $("#livraisons").hidden = true; };
toile.addEventListener("webglcontextlost", () => panne("image perdue"));
ouvrir(x => { recu = x; avancement(); }).then(async o => { monde = o.monde; dessin = await rendu(toile, o.lieu, o.fiches, o.images, x => { images = x; avancement(); }); monde.partie(12); pret = true; accueil(); $("#livraisons .suite, #livraisons button")?.focus(); }).catch(x => panne(String(x?.message ?? x)));

// MARK: une livraison
function entrer(k) { if (!pret) return; rang = k; L = LIVRAISONS[k]; recommencer(); joue = true; pause = false; $("#ouverture").hidden = true; $("#dedans").hidden = false; son.ouvrir(); son.regler(); toile.focus(); }
function recommencer() { monde.partie(L.charge); duree = arret = renverse = 0; parti = false; fini = null; avantBord = L.charge; cam.neuve = true; bilan = monde.bilan(); poussieres.length = jus.length = 0; $("#resultat").hidden = true; $("#volee").className = ""; afficher(); }
function juger(dt) {
  const q = monde.etat, x = q[4], z = q[6]; bilan = monde.bilan(); if (fini) return; if (!parti && Math.abs(bord.v) > .6) parti = true; if (parti) duree += dt;
  if (bilan.bord < avantBord && parti) { const n = avantBord - bilan.bord; $("#volee").textContent = d(n > 1 ? `${n} pastèques perdues` : "Une pastèque perdue", n > 1 ? `${n} melons lost` : "One melon lost"); $("#volee").className = "la"; clearTimeout(juger.t); juger.t = setTimeout(() => $("#volee").className = "", 900); } if (parti || bilan.bord > avantBord) avantBord = bilan.bord;
  renverse = bord.droit < .35 ? renverse + dt : 0; if (renverse > 2) return conclure(d("Le camion s’est renversé.", "The truck tipped over."));
  if (bilan.bord < L.minimum && parti) { arret += dt; if (arret > 1.5) return conclure(d(`Il fallait en garder au moins ${L.minimum}. Freine avant les bosses et le tremplin.`, `You needed to keep at least ${L.minimum}. Brake before the bumps and the ramp.`)); return; }
  if (duree > L.temps) return conclure(d("Le marché a fermé.", "The market has closed."));
  const la = x > MARCHE - 9 && x < MARCHE + 12 && Math.abs(z - routeZ(x)) < 12; arret = la && Math.abs(bord.v) < .7 ? arret + dt : 0; if (arret > .8) conclure();
}
function conclure(rate) {
  const n = bilan.bord, bien = !rate, etoiles = bien ? 1 + (n >= L.or) + (n >= L.or && L.temps - duree >= L.temps * .2) : 0; fini = { bien, etoiles, n, duree }; son.fin(bien); clearTimeout(juger.t); $("#volee").className = "";
  if (bien && (faits[rang]?.etoiles ?? 0) < etoiles) { faits[rang] = { etoiles, n }; try { localStorage.setItem(CLE, JSON.stringify(faits)); } catch {} }
  $("#resultat h2").textContent = bien ? d(`${n} pastèques livrées`, `${n} melons delivered`) : d("Livraison manquée", "Delivery failed"); $(".etoiles").textContent = "★".repeat(etoiles) + "☆".repeat(3 - etoiles);
  $(".detail").textContent = rate ?? (etoiles === 3 ? d(`En ${min(duree)}. Le marché n’a jamais vu ça.`, `In ${min(duree)}. The market has never seen anything like it.`) : etoiles === 2 ? d(`En ${min(duree)}. Troisième étoile en moins de ${min(L.temps * .8)}.`, `In ${min(duree)}. Third star under ${min(L.temps * .8)}.`) : d(`En ${min(duree)}. Deuxième étoile avec ${L.or} pastèques.`, `In ${min(duree)}. Second star with ${L.or} melons.`));
  const suite = bien && rang < LIVRAISONS.length - 1; $("#apres").textContent = suite ? d("Livraison suivante", "Next delivery") : d("Toutes les livraisons", "All deliveries"); $("#apres").onclick = suite ? () => entrer(rang + 1) : revenir; $("#resultat").hidden = false; (bien ? $("#apres") : $("#encore")).focus();
}
function revenir() { joue = false; son.suspendre(); $("#dedans").hidden = true; $("#ouverture").hidden = false; accueil(); $("#livraisons .suite, #livraisons button")?.focus(); }
$("#encore").onclick = () => { recommencer(); toile.focus(); }; E.but = () => joue ? d(`Livre au moins ${L.minimum} pastèques au marché avant ${min(L.temps)}.`, `Deliver at least ${L.minimum} melons to the market within ${min(L.temps)}.`) : "";
const poser = (s, t) => { const e = $(s); if (e.textContent !== t) e.textContent = t; };
function afficher() {
  const reste = Math.max(0, L.temps - duree), x = monde.etat[4]; poser("#charge b", String(bilan.bord)); poser("#charge span", d(`à bord, ${L.minimum} à livrer`, `on board, ${L.minimum} to deliver`)); $("#charge").className = bilan.bord < L.minimum ? "perdu" : ""; poser("#temps", min(Math.ceil(reste))); $("#temps").className = reste < 15 ? "presse" : ""; poser("#allure b", String(Math.round(Math.abs(bord.v) * 3.6))); $("#route i").style.left = Math.max(0, Math.min(1, (x - DEPART) / (MARCHE - DEPART))) * 100 + "%";
  poser("#conseil", fini ? "" : !parti ? d(`Roule jusqu’au marché avec ${E.lettres} ou les flèches`, `Drive to the market with ${E.lettres} or the arrows`) : duree < 9 ? d("Ralentis avant les bosses", "Slow down before the bumps") : rang === 0 && bord.v > 8 && x > TREMPLINS[0][0] - 34 && x < TREMPLINS[0][0] + 6 ? d("Freine avant le tremplin", "Brake before the ramp") : rang === 0 && bord.v > 9 && BOSSES.some(([b]) => x > b - 26 && x < b) ? d("Freine, la route est bosselée", "Brake, bumpy road ahead") : x > MARCHE + 12 ? d("Recule jusqu’aux étals", "Back up to the stalls") : x > MARCHE - 9 ? d("Arrête-toi ici", "Stop here") : x > MARCHE - 34 ? d("Passe la banderole, puis arrête-toi", "Pass the banner, then stop") : "");
}

// MARK: le volant
const touches = new Set, t = (...k) => k.some(x => touches.has(x)) ? 1 : 0; let forcer = null, freinage = false;
addEventListener("keydown", e => {
  if (!joue || pause || e.ctrlKey || e.metaKey || e.altKey) return; if (/^(Arrow|Space)/.test(e.code) && !(e.code === "Space" && document.activeElement?.tagName === "BUTTON")) e.preventDefault(); if (e.repeat) return; touches.add(e.code);
  const l = /^[a-z]$/i.test(e.key) ? e.key.toLowerCase() : { KeyR: "r", KeyC: "c", KeyM: "m" }[e.code]; if (l === "r") recommencer(); if (l === "c") { vue = (vue + 1) % 3; cam.neuve = true; } if (l === "m") { R.son = !R.son; E.noter(); }
});
addEventListener("keyup", e => touches.delete(e.code)); addEventListener("blur", () => { touches.clear(); if (joue && !pause && !essai) E.menu(true); }); document.addEventListener("visibilitychange", () => { if (document.hidden && joue && !pause) E.menu(true); });
addEventListener("ricochet-menu", e => { if (!joue) return; pause = e.detail; touches.clear(); if (pause) son.suspendre(); else { son.reprendre(); toile.focus(); } }); addEventListener("pasteques-reglages", () => son.regler()); addEventListener("contextmenu", e => e.preventDefault());
function commandes() {
  if (forcer) return forcer; if (fini) return { gaz: 0, frein: 1, volant: 0, main: 0 }; const a = t("KeyW", "ArrowUp"), b = t("KeyS", "ArrowDown"), recule = b && !freinage && bord.v < .6; freinage = b && !recule; // Freiner jusqu’à l’arrêt ne fait pas reculer : il faut relâcher, puis rappuyer.
  return { gaz: a && bord.v > -.8 ? 1 : recule && !a ? -.6 : 0, frein: a && bord.v < -.8 || b && !recule ? 1 : !a && !b ? .06 : 0, volant: t("KeyD", "ArrowRight") - t("KeyA", "ArrowLeft"), main: t("Space") };
}

// MARK: la caméra, la poussière et le jus
const cam = { p: [0, 3, 0], v: [1, 0, 0], neuve: true, secousse: 0, cap: 0 }, poussieres = [], jus = []; let graine = 0;
const tourner = (q, v) => { const [x, y, z, w] = q, c = [y * v[2] - z * v[1] + w * v[0], z * v[0] - x * v[2] + w * v[1], x * v[1] - y * v[0] + w * v[2]]; return [v[0] + 2 * (y * c[2] - z * c[1]), v[1] + 2 * (z * c[0] - x * c[2]), v[2] + 2 * (x * c[1] - y * c[0])]; };
function regarder(dt) {
  const e = monde.etat, p = e.subarray(4, 7), q = e.subarray(7, 11), f = tourner(q, [1, 0, 0]), cap = Math.atan2(f[2], f[0]); let oeil, but, foc = 1.55;
  if (cam.neuve) cam.cap = cap; let k = cap - cam.cap; k = Math.atan2(Math.sin(k), Math.cos(k)); cam.cap += k * (1 - Math.exp(-dt * 3.2)); const c = Math.cos(cam.cap), s = Math.sin(cam.cap), place = (x, y, z) => [p[0] + c * x - s * z, p[1] + y, p[2] + s * x + c * z];
  if (vue === 0) { oeil = place(-11.2, 4.9, 0); but = place(1.5, 1.3, 0); } else if (vue === 1) { oeil = place(-8.6, 4.3, 3.1); but = place(-2.6, 1.2, -.2); foc = 1.35; } else { oeil = place(5.5, 1.5, -5.5); but = place(-2.4, 1.5, 0); foc = 1.5; }
  if (fini?.bien) { const a = temps * .12 + 1.2; oeil = [p[0] - c * 3 + Math.cos(cam.cap + a) * 9.5, p[1] + 4.6, p[2] - s * 3 + Math.sin(cam.cap + a) * 9.5]; but = place(-2.6, -.9, 0); }
  oeil[1] = Math.max(oeil[1], monde.hauteur(oeil[0], oeil[2]) + .9); const m = cam.neuve ? 1 : 1 - Math.exp(-dt * (fini ? 2 : 9)); cam.p = cam.p.map((x, i) => x + (oeil[i] - x) * m); cam.b = cam.neuve ? but : cam.b.map((x, i) => x + (but[i] - x) * (1 - Math.exp(-dt * 11))); cam.neuve = false; cam.secousse *= Math.exp(-dt * 6);
  return { oeil: cam.p.map((x, i) => x + (i === 1 ? Math.sin(temps * 51) : Math.sin(temps * 43 + i)) * cam.secousse * .05), vers: cam.b.map((x, i) => x - cam.p[i]), focale: foc, cible: [p[0] - f[0] * 2.4, p[1] + .8, p[2] - f[2] * 2.4] };
}
function vivre(dt, chocs) {
  for (let i = 0; i < chocs.length; i += 8) { const [casse, x, y, z, v, a, b] = chocs.subarray(i, i + 7); son.choc(casse, v, a, b); if ((a === 1 || b === 1) && v > 3) cam.secousse = Math.min(2, cam.secousse + v * .09); if (casse) { jus.push({ p: [x, y + .1, z], t: temps, g: graine = graine + 17 & 4095 }); if (jus.length > 14) jus.shift(); } }
  const e = monde.etat, v = Math.abs(bord.v); if (v > 2.5 && !pause) for (const r of [3, 4, 5, 6]) { const i = r * CORPS, x = e[i + 4], y = e[i + 5], z = e[i + 6]; if (y - monde.hauteur(x, z) < .62 && Math.random() < dt * v * 1.5) poussieres.push({ p: [x - .3, y - .32, z], v: [(Math.random() - .5) * .9, .35 + Math.random() * .5, (Math.random() - .5) * .9], t: temps, n: graine = graine + 1 & 4095, f: Math.min(1, v / 13) }); }
  while (poussieres.length && (poussieres.length > 110 || temps - poussieres[0].t > 2)) poussieres.shift();
}
function peindre(dt) {
  const r = regarder(dt), im = monde.image(r.oeil), pp = []; for (const q of poussieres) { const a = (temps - q.t) / 2; if (a < 1) pp.push(q.p[0] + q.v[0] * a * 2, q.p[1] + q.v[1] * a * 1.5, q.p[2] + q.v[2] * a * 2, .25 + 1.15 * Math.sqrt(a), 0, 0, 0, .34 * q.f * (1 - a) ** 1.5 * Math.min(1, a * 9), temps - q.t, q.n, 0, 0); } im.volutes = new Float32Array(pp);
  const g = []; for (const q of jus) { const a = temps - q.t; if (a < 1.1) g.push(...q.p, a, 0, 1, 0, .75, 5.2, .1, .5, .25, 0, 0, 0, 1.1, .72, .05, .05, 9.8, .78, .16, .12, q.g); } im.gerbes = new Float32Array(g);
  const px = Math.min(devicePixelRatio || 1, 2), k = Math.min(1, Math.sqrt(3.2e6 / (innerWidth * innerHeight * px * px))); stats = dessin.peindre(im, r, { finesse: k * px * finesse, herbe: finesse > .8 ? 1 : .75, temps, mal: 0, gris: 0 });
}
function pas(dt) { temps += dt; const c = commandes(), chocs = monde.avancer(dt, c); bord = monde.bord(); vivre(dt, chocs); juger(dt); son.suivre(bord, Math.abs(c.gaz), c.frein > .5); afficher(); }
let avant = 0, lent = 0; function boucle(h) {
  requestAnimationFrame(boucle); const dt = Math.min(.1, Math.max(0, (h - avant) / 1000)); avant = h; if (!joue || pause || gele || !dessin) return; pas(dt); peindre(dt);
  if (!essai) { if (dt > .022) { lent += dt; if (lent > 1.6 && finesse > .5) { finesse *= .85; lent = 0; } } else lent = Math.max(0, lent - dt * .5); }
}
requestAnimationFrame(boucle);
if (essai) window.__pasteques = { get pret() { return pret; }, get monde() { return monde; }, get bord() { return bord; }, get bilan() { return bilan; }, get fini() { return fini; }, get duree() { return duree; }, get stats() { return stats; }, get finesse() { return finesse; }, entrer, geler: x => { gele = x; }, conduire: x => { forcer = x; }, vue: x => { vue = x; cam.neuve = true; }, pas, peindre: (dt = 1 / 60) => { peindre(dt); dessin.gl.finish(); return stats; }, cap: () => { const f = tourner(monde.etat.subarray(7, 11), [1, 0, 0]); return Math.atan2(f[2], f[0]); }, routeP, routeZ };
