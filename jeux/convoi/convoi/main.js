// La page : les mains du joueur, l'image, ce qui s'affiche. La partie elle-même se calcule dans ouvrier.js.
import { rendu } from "./rendu.js";
import { d, dire, ARMES, nombre } from "./textes.js";
const $ = s => document.querySelector(s), E = window.ricochetEntrees, R = E.reglages, toile = $("#vue"), verre = $("#verre"), g2 = verre.getContext("2d"), choix = new URLSearchParams(location.search), essai = choix.has("essai"), grand = choix.get("convoi") === "grand";
let dessin, im, e, joue = false, pause = false, gele = false, pret = false, demande = false, temps = 0, attente = 0, finesse = 1, conseilVu = "", stats, calcul = 0, fini = 0;

// MARK: l'ouverture
$("h1").textContent = d("Le convoi", "The Convoy"); $("#ouverture .but").textContent = grand ? d("Une jeep et deux camions arrivent sur la route, en contrebas. Arrête-les, puis mets leurs dix hommes hors de combat.", "A jeep and two trucks are coming down the road below. Stop them, then take out their ten men.") : d("Un camion de soldats arrive sur la route, en contrebas. Arrête-le, puis mets ses quatre hommes hors de combat.", "A truckload of soldiers is coming down the road below. Stop it, then take out its four men.");
function touches() { $("#ouverture ul").replaceChildren(...[["V", d("viser (ou clic droit), la molette grossit", "aim (or right click), the wheel zooms")], [d("Clic", "Click"), d("tirer", "fire")], [E.lettres, d("te déplacer", "move")], ["1", d("à 5, changer d’arme", "to 5, change weapon")]].map(([k, t]) => { const li = document.createElement("li"), b = document.createElement("kbd"); b.textContent = k; li.append(b, t); return li; })); }
touches(); setTimeout(touches, 400); $(".bas").textContent = d("Échap met en pause et montre toutes les commandes.", "Esc pauses and shows every control.");
// L'autre partie se charge dans la même page, avec ses véhicules.
const autre = () => { const q = new URLSearchParams(location.search); if (grand) q.delete("convoi"); else q.set("convoi", "grand"); location.search = q; }; for (const b of document.querySelectorAll(".autre")) { b.textContent = grand ? d("Un seul camion", "Just one truck") : d("Le grand convoi", "The big convoy"); b.onclick = autre; }
const commencer = $("#commencer"); commencer.textContent = d("Chargement…", "Loading…"); $("#rejouer").textContent = d("Rejouer", "Play again"); $("#partir").textContent = d("Quitter", "Quit");
const ouvrier = new Worker("./ouvrier.js", { type: "module" }), TOTAL = grand ? 38e6 : 30.2e6; let images = 0, recu = 0;
const avancement = () => { if (!pret) commencer.textContent = d("Chargement ", "Loading ") + Math.min(99, Math.round(recu / TOTAL * 75 + images * 24)) + " %"; };
// Une panne en pleine partie ramène à l'accueil, avec de quoi repartir.
const panne = m => { if (window.__erreur) return; console.error(m); window.__erreur = m; joue = pret = false; son?.suspend(); document.exitPointerLock?.(); document.body.classList.remove("joue"); $("#dedans").hidden = true; $("#fin").hidden = true; $("#ouverture ul").replaceChildren(); for (const b of document.querySelectorAll(".autre")) b.hidden = true; g2.clearRect(0, 0, verre.width, verre.height); $("#ouverture .but").textContent = d("Le jeu s’est arrêté. Recharge la page pour recommencer.", "The game stopped. Reload the page to start again."); $("#ouverture").hidden = false; commencer.disabled = false; commencer.textContent = d("Recharger", "Reload"); commencer.onclick = () => location.reload(); commencer.focus(); };
toile.addEventListener("webglcontextlost", () => panne("image perdue"));
const echec = m => { if (pret) return panne(m); console.error(m); commencer.disabled = true; commencer.textContent = /webgl2/.test(m) ? d("Ce navigateur n’affiche pas la 3D (WebGL 2).", "This browser cannot display 3D (WebGL 2).") : d("Le jeu n’a pas pu se charger. Recharge la page.", "The game could not load. Reload the page."); window.__erreur = m; };
ouvrier.onerror = x => echec(x.message); const attend = [];
ouvrier.onmessage = async ({ data: k }) => {
  if (k.recu) { recu = k.recu; avancement(); }
  if (k.erreur) echec(k.erreur);
  if (k.ouvert) try { dessin = await rendu(toile, k.lieu, k.fiches, k.images, x => { images = x; avancement(); }); pret = true; commencer.disabled = false; commencer.textContent = d("Commencer", "Start"); commencer.focus(); } catch (x) { echec(String(x?.message ?? x)); }
  if (k.image) { im = k.image; im.rangs = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10]; e = JSON.parse(k.ecran); calcul = k.duree; demande = false; attend.splice(0).forEach(f => f(e)); }
};
ouvrier.postMessage({ taille: grand ? "entiere" : "petite" });

// MARK: la partie
commencer.onclick = () => { if (pret) { montrer(); sonner(); tenir(); } };
function montrer() { joue = true; pause = false; fini = 0; vise = jumelles = false; bas.clear(); $("#ouverture").hidden = $("#fin").hidden = true; $("#dedans").hidden = false; document.body.classList.add("joue"); toile.focus(); }
function rejouer() { vu = ""; aVise = aTire = 0; demande = true; ouvrier.postMessage({ rejouer: 1 + Math.floor(Math.random() * 1e6) }); montrer(); tenir(); } $("#rejouer").onclick = rejouer;
$("#partir").onclick = () => location.replace(location.pathname.startsWith("/ricochet/") ? "../" : "./sortie.html");
function finir() {
  joue = false; rendre(); document.body.classList.remove("joue"); $("#dedans").hidden = true; $("#fin").hidden = false; g2.clearRect(0, 0, verre.width, verre.height);
  $("#fin h2").textContent = e.phase === 2 ? d("Convoi arrêté", "Convoy stopped") : d("C’est perdu", "You lost"); $("#fin p").textContent = dire(e.fin);
  const m = Math.floor(e.duree / 60), s = Math.floor(e.duree % 60); $("#fin dl").replaceChildren(...[[d("Durée", "Time"), (m ? m + " min " : "") + s + " s"], [d("Balles tirées", "Shots fired"), nombre(e.tirs)], [d("Dans la cible", "On target"), nombre(e.touches)], [d("Tir le plus lointain", "Longest hit"), e.loin > 0 ? nombre(e.loin) + " m" : ""]].filter(x => x[1]).flatMap(([a, b]) => { const t = document.createElement("dt"), v = document.createElement("dd"); t.textContent = a; v.textContent = b; return [t, v]; })); $("#rejouer").focus();
}

// MARK: le son
let son; async function sonner() {
  if (son) { son.resume(); return; }
  try { son = new AudioContext({ sampleRate: 48000, latencyHint: "interactive" }); await son.audioWorklet.addModule("./voie.js"); const n = new AudioWorkletNode(son, "convoi", { numberOfInputs: 0, outputChannelCount: [2] }), c = new MessageChannel; n.connect(son.destination); n.port.postMessage(c.port1, [c.port1]); ouvrier.postMessage({ volume: R.volume }); ouvrier.postMessage({ voie: c.port2 }, [c.port2]); } catch (x) { console.warn(x); son = null; }
}
addEventListener("convoi-reglages", () => ouvrier.postMessage({ volume: R.volume }));

// MARK: les mains
const bas = new Set(), une = new Set(); let dx = 0, dy = 0, droit = false, clic = false, vise = false, jumelles = false, zoom = 1, arme = -1, suivante = 0, hauteur = 0, lateral = 0, glisse = null, aVise = 0, aTire = 0;
function tenir() { if (!essai && toile.requestPointerLock && document.pointerLockElement !== toile) toile.requestPointerLock()?.catch?.(() => {}); }
// tenue : le pointeur est pris par la partie en cours. Rendu alors sans qu'on l'ait demandé, c'est Échap ou une vraie perte : la pause s'ouvre.
// L'annonce arrive parfois en retard, sur une machine lente : un pointeur rendu pour la pause et annoncé après la reprise se reprend, sans rouvrir la pause.
let tenue = false;
const rendre = () => { tenue = false; document.exitPointerLock?.(); };
document.addEventListener("pointerlockchange", () => {
  if (document.pointerLockElement) { tenue = joue && !pause; if (!tenue) rendre(); return; }
  const perdue = tenue; tenue = false; if (!joue || pause) return;
  if (!perdue) tenir(); else if (document.hasFocus()) E.menu(true);
});
const regarder = (x, y) => { dx += x / innerHeight * R.souris; dy += y / innerHeight * R.souris; };
addEventListener("keydown", x => {
  if (!joue || pause || x.ctrlKey || x.metaKey || x.altKey) return; const k = x.code; if (/^(Key[A-Z]|Arrow|Space|Shift|Digit[1-5]|Numpad|Equal|Minus|BracketRight|Slash)/.test(k)) x.preventDefault();
  if (e?.lunette && k.startsWith("Arrow")) { hauteur += (k === "ArrowUp") - (k === "ArrowDown"); lateral += (k === "ArrowRight") - (k === "ArrowLeft"); return; }
  if (x.key === "+" || x.key === "=" || k === "NumpadAdd") zoom *= 1.15; if (x.key === "-" || k === "NumpadSubtract") zoom /= 1.15;
  if (x.repeat) return; bas.add(k); if (k === "KeyV") { vise = !vise; jumelles = false; } if (k === "KeyB") { jumelles = !jumelles; vise = false; } if (/^Digit[1-5]$/.test(k)) { arme = +k[5] - 1; vise = jumelles = false; }
  const u = { Space: "sauter", KeyC: "baisser", KeyX: "allonger", KeyR: "recharger", KeyH: "soigner" }[k]; if (u) une.add(u);
});
addEventListener("keyup", x => bas.delete(x.code)); addEventListener("contextmenu", x => x.preventDefault());
addEventListener("blur", () => { bas.clear(); clic = droit = false; if (joue && !pause && !essai) E.menu(true); }); document.addEventListener("visibilitychange", () => { if (document.hidden && joue && !pause) E.menu(true); });
toile.addEventListener("pointerdown", x => { if (!joue || pause) return; if (document.pointerLockElement !== toile) { tenir(); glisse = [x.clientX, x.clientY]; } if (x.button === 2) { droit = true; vise = false; } else if (x.button === 0) clic = true; });
addEventListener("pointerup", x => { if (x.button === 2) droit = false; else clic = false; glisse = null; });
addEventListener("pointermove", x => { if (!joue || pause) return; if (document.pointerLockElement === toile) regarder(Math.max(-200, Math.min(200, x.movementX)), Math.max(-200, Math.min(200, x.movementY))); else if (glisse) { regarder(x.clientX - glisse[0], x.clientY - glisse[1]); glisse = [x.clientX, x.clientY]; } });
addEventListener("wheel", x => { if (!joue || pause) return; if (e?.lunette) zoom *= Math.exp(-Math.sign(x.deltaY) * Math.min(Math.abs(x.deltaY), 60) * .0025); else if (Math.abs(x.deltaY) > 20 && performance.now() - roue > 250) { roue = performance.now(); suivante = Math.sign(x.deltaY); } }, { passive: true }); let roue = 0;
addEventListener("ricochet-menu", x => { if (!joue) return; pause = x.detail; bas.clear(); clic = droit = false; if (pause) { rendre(); document.body.classList.remove("joue"); ouvrier.postMessage({ dt: 0, c: new Float32Array(18), muet: true }); setTimeout(() => pause && son?.suspend(), 250); } else { document.body.classList.add("joue"); son?.resume(); tenir(); } });
E.but = () => joue && e ? but() : "";
function commandes(dt) {
  const a = (...l) => l.some(k => bas.has(k)) ? 1 : 0, libre = !e?.lunette; if (libre) regarder((a("ArrowRight") - a("ArrowLeft")) * dt * 420, (a("ArrowDown") - a("ArrowUp")) * dt * 300);
  const c = Float32Array.of(dx, dy, a("KeyW") - a("KeyS"), a("KeyD") - a("KeyA"), a("ShiftLeft", "ShiftRight"), vise || droit, clic || a("KeyE"), jumelles, une.has("sauter"), une.has("baisser"), une.has("allonger"), une.has("recharger"), une.has("soigner"), arme, suivante, zoom, hauteur, lateral);
  dx = dy = suivante = hauteur = lateral = 0; zoom = 1; arme = -1; une.clear(); return c;
}

// MARK: ce qui se lit
// Un véhicule roule-t-il encore ? Une fois tous à l'arrêt, ce sont les hommes qui comptent. Les renforts sont en route dès l'alerte.
let avance = new Map, roule = 1, alerte = -1, repere = -1; const RENFORTS = 600;
function suivre() {
  if (e.duree < repere) { avance = new Map; roule = 1; alerte = repere = -1; } if (e.alerte > 0 && alerte < 0) alerte = e.duree; if (repere >= 0 && e.duree - repere < .8) return;
  const k = im.corps, ici = new Map; let n = 0; for (let i = 0; i < k.length; i += 12) if (/camion|jeep/.test(dessin.noms[im.rangs[k[i]]]) && k[i + 10] < .5) { const p = [k[i + 6], k[i + 8]], q = avance.get(k[i + 11]); ici.set(k[i + 11], p); if (q && Math.hypot(p[0] - q[0], p[1] - q[1]) / (e.duree - repere) > .6) n++; }
  if (repere >= 0) roule = n; avance = ici; repere = e.duree;
}
const but = () => e.vehicules && roule ? grand ? d("Arrête le convoi", "Stop the convoy") : d("Arrête le camion", "Stop the truck") : e.ennemis ? d(e.ennemis > 1 ? `Encore ${e.ennemis} soldats` : "Encore un soldat", e.ennemis > 1 ? `${e.ennemis} soldiers left` : "One soldier left") : d("C’est calme…", "All quiet…");
const renforts = () => { const s = alerte < 0 ? 99 : Math.ceil(alerte + RENFORTS - e.duree); return s <= 60 && s > 0 && e.ennemis ? d(`Renforts dans ${Math.ceil(s / 5) * 5} s`, `Reinforcements in ${Math.ceil(s / 5) * 5} s`) : ""; };
// Ce qu'il reste dans chaque arme, tenu à jour pour celle en main : sans balles, le jeu dit laquelle prendre.
const ORDRE = ["fusil-assaut", "fusil-sniper", "lance-roquettes", "pistolet", "fusil-pompe"]; let garnies = {}, dernier = 0;
function ailleurs() { const k = ORDRE.findIndex(n => n !== e.objet && garnies[n] !== 0); return k < 0 ? d("Plus une seule balle", "Out of ammo") : d(`Plus de balles. ${k + 1} pour prendre le ${ARMES[ORDRE[k]].toLowerCase()}`, `Out of ammo. ${k + 1} for the ${ARMES[ORDRE[k]].toLowerCase()}`); }
function conseil() {
  if (e.duree < dernier) garnies = {}; dernier = e.duree; garnies[e.objet] = e.balles + e.reserve; if (!garnies[e.objet] && ORDRE.includes(e.objet)) return ailleurs();
  if (e.visee > .9) aVise = 1; if (e.tirs) aTire = 1; const t = e.duree;
  if (e.balles === 0 && e.reserve > 0 && !e.recharge) return d("R pour recharger", "R to reload"); if (e.vie < .5 && e.soins && !e.soin) return d("H pour te soigner", "H to heal");
  if (e.objet !== "fusil-sniper" && !aTire && t < 40 && e.distance > 150) return d("2 pour prendre le fusil à lunette", "2 for the scoped rifle");
  if (!aVise && !aTire) return d("V pour viser", "V to aim"); if (!aTire && e.lunette) return d("Vise devant le chauffeur : le camion roule vers la droite. Maj retient ton souffle.", "Aim ahead of the driver: the truck is moving right. Shift holds your breath.");
  return "";
}
let vu = ""; function ecrire() {
  const c = conseil(), m = e.soin > 0 ? d("Tu te soignes", "Healing") : e.recharge ? d("Rechargement", "Reloading") : renforts(), cle = [c, m, but(), e.objet, e.balles, e.reserve, Math.ceil(e.vie * 60), e.soins].join("|"); if (cle === vu) return; vu = cle;
  $("#but").textContent = but(); $("#conseil").textContent = c; $("#message").textContent = m; $("#arme b").textContent = e.balles + " / " + e.reserve; $("#arme span").textContent = ARMES[e.objet] ?? "";
  const n = e.segments || 1, v = $("#vie"); v.className = e.vie < .4 ? "bas" : ""; v.querySelector("i").replaceChildren(...Array.from({ length: n }, (_, i) => { const b = document.createElement("b"), u = document.createElement("u"); u.style.width = 100 * Math.max(0, Math.min(1, e.vie * n - i)) + "%"; b.append(u); return b; })); v.querySelector("span").textContent = e.soins ? d(`Soins : ${e.soins}`, `Medkits: ${e.soins}`) : "";
}
// Le verre : viseur, lunette, jumelles, et d'où vient le danger.
function viser() {
  const r = Math.min(devicePixelRatio || 1, 2), L = innerWidth, H = innerHeight; if (verre.width !== Math.round(L * r) || verre.height !== Math.round(H * r)) { verre.width = L * r; verre.height = H * r; } g2.setTransform(r, 0, 0, r, 0, 0); g2.clearRect(0, 0, L, H); const x = L / 2, y = H / 2, encre = "#10181f", clair = "#fdf8ea";
  if (e.lunette) {
    const R0 = H * .47, mil = .001 * e.focale * H / 2; g2.fillStyle = "#06090c"; g2.beginPath(); g2.rect(0, 0, L, H); g2.moveTo(x + R0, y); g2.arc(x, y, R0, 0, 2 * Math.PI, true); g2.fill(); const b = g2.createRadialGradient(x, y, R0 * .84, x, y, R0); b.addColorStop(0, "#06090c00"); b.addColorStop(1, "#06090c"); g2.fillStyle = b; g2.beginPath(); g2.arc(x, y, R0 + 1, 0, 7); g2.fill();
    g2.strokeStyle = encre; g2.lineWidth = 1.2; g2.beginPath(); g2.moveTo(x - R0, y); g2.lineTo(x - 5, y); g2.moveTo(x + 5, y); g2.lineTo(x + R0, y); g2.moveTo(x, y - R0); g2.lineTo(x, y - 5); g2.moveTo(x, y + 5); g2.lineTo(x, y + R0);
    for (let i = 1; i * mil < R0 * .7 && i < 40; i++) { const t = i % 5 ? 4 : 8; if (mil < 7 && i % 5) continue; for (const s of [-1, 1]) { g2.moveTo(x + s * i * mil, y - t); g2.lineTo(x + s * i * mil, y + t); g2.moveTo(x - t, y + s * i * mil); g2.lineTo(x + t, y + s * i * mil); } } g2.stroke(); g2.lineWidth = 4; g2.beginPath(); for (const [a, b2] of [[1, 0], [-1, 0], [0, 1]]) { g2.moveTo(x + a * R0, y + b2 * R0); g2.lineTo(x + a * R0 * .72, y + b2 * R0 * .72); } g2.stroke();
    g2.fillStyle = e.cible ? "#e2442a" : encre; g2.beginPath(); g2.arc(x, y, 1.8, 0, 7); g2.fill(); g2.font = "600 15px system-ui,sans-serif"; g2.textAlign = "center"; g2.fillStyle = clair; const t = ["× " + nombre(e.grossi, 1), e.distance > 0 ? nombre(e.distance) + " m" : ""]; if (e.reglage || e.derive) t.push(d("hauteur ", "height ") + nombre(e.reglage) + d(" m, vent ", " m, wind ") + nombre(e.derive, 1)); g2.fillText(t.filter(Boolean).join("     "), x, y + R0 - 14);
    if (e.souffle < .99) { g2.fillStyle = "#fdf8ea55"; g2.fillRect(x - 60, y + R0 - 46, 120, 4); g2.fillStyle = clair; g2.fillRect(x - 60, y + R0 - 46, 120 * e.souffle, 4); }
  } else if (e.jumelles) {
    const q = H * .42; g2.fillStyle = "#06090c"; g2.beginPath(); g2.rect(0, 0, L, H); g2.fill(); g2.globalCompositeOperation = "destination-out"; for (const s of [-1, 1]) { const b = g2.createRadialGradient(x + s * q * .55, y, q * .9, x + s * q * .55, y, q); b.addColorStop(0, "#000"); b.addColorStop(1, "#0000"); g2.fillStyle = b; g2.beginPath(); g2.arc(x + s * q * .55, y, q, 0, 7); g2.fill(); } g2.globalCompositeOperation = "source-over"; if (e.distance > 0) { g2.fillStyle = clair; g2.font = "600 16px system-ui,sans-serif"; g2.textAlign = "center"; g2.fillText(nombre(e.distance) + " m", x, y + q * .8); }
  } else if (e.visee < .5) { g2.strokeStyle = e.cible ? "#ff6a48" : clair; g2.lineWidth = 2; g2.shadowColor = "#15202c"; g2.shadowBlur = 3; g2.beginPath(); for (const [a, b] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) { g2.moveTo(x + a * 6, y + b * 6); g2.lineTo(x + a * 13, y + b * 13); } g2.stroke(); g2.shadowBlur = 0; }
  const cote = p => Math.atan2((p[0] - e.oeil[0]) * -e.vers[2] + (p[2] - e.oeil[2]) * e.vers[0], (p[0] - e.oeil[0]) * e.vers[0] + (p[2] - e.oeil[2]) * e.vers[2]) - Math.PI / 2, arc = (p, ray, large, ep, coul) => { const a = cote(p); g2.strokeStyle = coul; g2.lineWidth = ep; g2.beginPath(); g2.arc(x, y, ray, a - large, a + large); g2.stroke(); }; g2.lineCap = "round";
  for (const [a, b, c, j, v] of e.guets) if (j > .05) arc([a, b, c], H * .20, .05 + .13 * j, 4, v ? "#ff6a48dd" : `rgba(255,233,168,${.25 + .6 * j})`); for (const [a, b, c, t, v] of e.recus) arc([a, b, c], H * .26, .2, v ? 9 : 4, `rgba(226,68,42,${(v ? .9 : .45) * Math.max(0, 1 - t / 1.5)})`); g2.lineCap = "butt";
}

// MARK: chaque image
function options() { const r = Math.min(devicePixelRatio || 1, 2), k = Math.min(1, Math.sqrt(3.2e6 / (innerWidth * innerHeight * r * r))); return { finesse: k * r * finesse, herbe: finesse > .8 ? 1 : .75, temps, mal: Math.max(0, .55 - e.vie) * 1.5 + e.recus.reduce((a, q) => a + (q[4] ? .5 * Math.max(0, 1 - q[3]) : 0), 0), gris: e.phase === 3 ? Math.min(.75, fini * .3) : 0 }; }
function peindre() { e.mains = true; stats = dessin.peindre(im, e, options()); }
function demander(dt) { demande = true; temps += dt; ouvrier.postMessage({ dt, c: commandes(dt) }); }
let avant = 0, lent = 0; function boucle(t) {
  requestAnimationFrame(boucle); const ecart = Math.max(0, (t - avant) / 1000); avant = t; if (!joue || pause || gele || !im) return; attente += ecart; if (demande) return; suivre();
  const dt = Math.min(.1, attente), a = [im, e]; attente = 0; if (e.phase > 1) { fini += dt; if (fini > (e.phase === 3 ? 3.2 : 2)) return finir(); } demander(dt); ecrire(); viser(); peindre();
  if (!essai && dt < .2) { if (dt > .024 && calcul < 12) { lent += dt; if (lent > 1.6 && finesse > .5) { finesse *= .85; lent = 0; } } else lent = Math.max(0, lent - dt * .5); }
}
requestAnimationFrame(boucle);
if (essai) window.__convoi = { get noms() { return dessin.noms; }, get pret() { return pret; }, montrer, geler: x => { gele = x; }, avancer: (dt, c = {}) => new Promise(f => { attend.push(f); demande = true; temps += dt; const k = commandes(dt); for (const q in c) k[q] = c[q]; ouvrier.postMessage({ dt, c: k }); }), peindre: () => { suivre(); ecrire(); viser(); peindre(); dessin.gl.finish(); return stats; }, get e() { return e; }, get im() { return im; }, get calcul() { return calcul; }, get finesse() { return finesse; }, rejouer, finir, bas };
