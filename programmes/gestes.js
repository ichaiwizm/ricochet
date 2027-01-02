const el = (nom) => document.querySelector(nom),
  canvas = el("canvas"),
  menu = el("dialog");
const jeu = JSON.parse(el("#jeu").textContent);
// Seul le format 3 a des textes traduits. La page qui accueille le lecteur
// peut indiquer la langue choisie, sinon celle du navigateur décide.
const avance = jeu.format === 3;
const voulue = (document.documentElement.dataset.langue || navigator.language || "fr").slice(0, 2);
const langueJeu = jeu.langues?.[voulue] ? voulue : (jeu.langue ?? "fr");
const dire = (s) => (jeu.langues?.[langueJeu] && Object.hasOwn(jeu.langues[langueJeu], s) ? jeu.langues[langueJeu][s] : s);
const t = (fr, en) => (avance && voulue !== "fr" ? en : fr);
if (avance) document.documentElement.lang = langueJeu;
document.title = el("h1").textContent = dire(jeu.titre);
el("#but").textContent = dire(jeu.but);
const suivi = globalThis.suiviDesFormes;
let images = null;
let automate,
  fini = false,
  stop = false,
  temps = 0,
  avant = 0,
  id,
  audio,
  dernierSon = -1;
const entreesJeu = { px: 480, py: 270 },
  pressees = new Set();
const duo = avance && jeu.joueurs === 2;
const axes = duo ? [
  ["gauche", "KeyA", "KeyQ"], ["droite", "KeyD"], ["haut", "KeyW", "KeyZ"], ["bas", "KeyS"],
  ["action", "Space"], ["gauche2", "ArrowLeft"], ["droite2", "ArrowRight"],
  ["haut2", "ArrowUp"], ["bas2", "ArrowDown"], ["action2", "Enter", "NumpadEnter"],
] : [
  ["gauche", "KeyA", "KeyQ", "ArrowLeft"],
  ["droite", "KeyD", "ArrowRight"],
  ["haut", "KeyW", "KeyZ", "ArrowUp"],
  ["bas", "KeyS", "ArrowDown"],
  ["action", "Space"],
];
const commandes = new Set();
const directions = ["haut", "gauche", "bas", "droite"];
const fleches = ["↑", "←", "↓", "→"];
let dispositionActive = "";
function aide(touches = dispositionActive) {
  dispositionActive = touches;
  const indications = [];
  for (const second of duo ? [false, true] : [false]) {
    const suffixe = second ? "2" : "";
    const indices = [0, 1, 2, 3].filter(i => commandes.has(directions[i] + suffixe));
    const actions = [];
    if (indices.length) {
      const lettres = clavier => indices.map(i => clavier[i]).join("");
      const groupe = touches ? lettres(touches) : lettres("ZQSD") + " / " + lettres("WASD");
      const signes = indices.length === 4 ? t("flèches", "arrow keys") : lettres(fleches);
      actions.push(duo ? (second ? signes : groupe) : groupe + t(" ou ", " or ") + signes);
    }
    const touche = commandes.has("action" + suffixe);
    const tenu = commandes.has("appui");
    const clic = commandes.has("clic") || tenu;
    if (touche || (clic && !second)) {
      const geste = second ? t("Entrée", "Enter")
        : touche ? (tenu ? t("Espace ou clic maintenu", "Space or hold click") : t("Espace ou clic", "Space or click"))
        : tenu ? t("Clic maintenu", "Hold click") : t("Clic", "Click");
      actions.push(geste + t(" pour ", " to ") + dire(jeu["action" + suffixe]));
    }
    // Un jeu qui suit le pointeur le dit, même quand aucune touche ne sert.
    if (!second && (commandes.has("px") || commandes.has("py")))
      actions.unshift(t("Déplace le pointeur", "Move the pointer"));
    if (actions.length) {
      indications.push((duo ? (second ? t("J2 · ", "P2 · ") : t("J1 · ", "P1 · ")) : "") + actions.join(" · "));
    }
  }
  el("#aide").textContent = indications.join("   /   ");
  el("dialog p").textContent = [...indications, t("R pour recommencer", "R to restart")].join(" · ");
}
let lecture = 0;
async function disposition() {
  const numero = ++lecture;
  try {
    const table = await navigator.keyboard.getLayoutMap();
    const lettres = ["KeyW", "KeyA", "KeyS", "KeyD"].map(k => table.get(k)).join("").toUpperCase();
    if (numero === lecture && lettres.length === 4) aide(lettres);
  } catch {}
}
disposition();
navigator.keyboard?.addEventListener?.("layoutchange", disposition);
function pauseJeu(titre = t("En pause", "Paused"), fin = false, issue = "") {
  if (stop || menu.open) return;
  fini = fin;
  cancelAnimationFrame(id);
  pressees.clear();
  entreesJeu.clic = entreesJeu.appui = 0;
  taire();
  menu.dataset.issue = fin ? issue || "erreur" : "";
  // À la fin, la dernière image du jeu reste visible derrière le menu.
  menu.className = avance && issue ? "fin" : "";
  el("h2").textContent = titre;
  el("#reprendre").textContent = fin ? t("Rejouer", "Play again") : t("Reprendre", "Resume");
  menu.showModal();
}
function jouerSon([hz, duree]) {
  if (!audio || temps - dernierSon < 0.18) return;
  dernierSon = temps;
  const source = audio.createOscillator(),
    gain = audio.createGain(),
    t = audio.currentTime;
  source.frequency.value = Math.min(1800, Math.max(90, hz));
  const fin = t + Math.max(0.035, Math.min(0.2, duree));
  gain.gain.setValueAtTime(0, t);
  gain.gain.linearRampToValueAtTime(0.035, t + 0.008);
  gain.gain.exponentialRampToValueAtTime(0.0001, fin);
  source.connect(gain);
  gain.connect(audio.destination);
  source.start();
  source.stop(fin);
}
// Synthèse bornée. Quatre sons par image au plus, seize voix, un niveau
// commun plafonné et rien avant que le joueur active le son.
const departs = new Map();
const voix = new Set();
let souffle = null, sortieSon = null;
function taire() {
  for (const source of voix) source.stop();
  voix.clear();
}
function jouerBruitage([nom, niveau]) {
  if (!audio || !niveau || temps - (departs.get(nom) ?? -1) < 0.06) return;
  departs.set(nom, temps);
  const { onde, notes } = jeu.sons[nom];
  if (!sortieSon) {
    const limite = audio.createDynamicsCompressor(), general = audio.createGain();
    general.gain.value = 0.09;
    limite.connect(general);
    general.connect(audio.destination);
    sortieSon = limite;
  }
  for (const [debut, duree, depart, arrivee, volume] of notes) {
    if (voix.size >= 16) return;
    const t0 = audio.currentTime + debut, fin = t0 + duree;
    const gain = audio.createGain();
    let source, hauteur;
    if (onde === "souffle") {
      if (!souffle) {
        // Bruit fixe, calculé une fois sans hasard.
        souffle = audio.createBuffer(1, audio.sampleRate, audio.sampleRate);
        const d = souffle.getChannelData(0);
        for (let i = 0, n = 1; i < d.length; i++) {
          n = (n * 16807) % 2147483647;
          d[i] = n / 1073741823.5 - 1;
        }
      }
      source = audio.createBufferSource();
      source.buffer = souffle;
      source.loop = true;
      const filtre = audio.createBiquadFilter();
      filtre.type = "bandpass";
      hauteur = filtre.frequency;
      source.connect(filtre);
      filtre.connect(gain);
    } else {
      source = audio.createOscillator();
      source.type = { douce: "sine", ronde: "triangle", carree: "square", vive: "sawtooth" }[onde];
      hauteur = source.frequency;
      source.connect(gain);
    }
    hauteur.setValueAtTime(depart, t0);
    hauteur.exponentialRampToValueAtTime(arrivee, fin);
    const fort = Math.max(0.0002, volume * niveau * (onde === "carree" || onde === "vive" ? 0.5 : 1));
    gain.gain.setValueAtTime(0.0001, t0);
    gain.gain.exponentialRampToValueAtTime(fort, t0 + Math.min(0.01, duree / 3));
    gain.gain.exponentialRampToValueAtTime(0.0001, fin);
    gain.connect(sortieSon);
    source.start(t0);
    source.stop(fin);
    voix.add(source);
    source.onended = () => voix.delete(source);
  }
}
el("#son").onclick = () => {
  taire();
  sortieSon = souffle = null;
  if (audio) {
    audio.close();
    audio = null;
  } else audio = new AudioContext();
  el("#son").textContent = audio ? t("Son actif", "Sound on") : t("Son coupé", "Sound off");
  el("#son").blur();
};
function imageJeu(t) {
  if (menu.open || stop) return;
  const dt = avant ? Math.min(0.05, (t - avant) / 1000) : 0;
  avant = t;
  temps += dt;
  for (const [nom, ...codes] of axes)
    entreesJeu[nom] = +codes.some((c) => pressees.has(c));
  if (entreesJeu.clic) entreesJeu.action = 1;
  try {
    const r = automate({ ...entreesJeu, temps, dt, graine });
    entreesJeu.clic = 0;
    if (suivi) suivi.rendu = { dessin: r.dessin, images };
    if (!suivi?.muet) dessinerJeu(canvas, r.dessin, images);
    if (r.jouer) r.jouer.forEach(jouerBruitage);
    if (r.son) jouerSon(r.son);
    if (r.score) el("output").textContent = String(Math.round(r.score[0]));
    if (r.resultat?.[0])
      return finir(r.resultat[0]);
    id = requestAnimationFrame(imageJeu);
  } catch (e) {
    pauseJeu(e.message, true);
  }
}
function finir(issue) {
  const cle = issue < 0 ? "perdu" : duo && issue === 2 && jeu.fin?.gagne2 ? "gagne2" : "gagne";
  const phrase = jeu.fin?.[cle];
  const defaut = issue > 0 ? t("Bravo !", "Well done!") : t("Essaie encore", "Try again");
  pauseJeu(phrase ? dire(phrase) : defaut, true, String(Math.sign(issue)));
}
// Un tirage par partie. Le contrôle et le trajet de l’auteur utilisent 0,5.
let graine = 0.5;
function debut() {
  cancelAnimationFrame(id);
  taire();
  departs.clear();
  entreesJeu.appui = 0;
  graine = suivi ? (suivi.graine ?? 0.5) : Math.random();
  avant = temps = 0;
  dernierSon = -1;
  fini = stop = false;
  pressees.clear();
  el("#pause").blur();
  el("#pause").textContent = t("Échap · Menu", "Esc · Menu");
  el("output").textContent = "";
  try {
    commandes.clear();
    automate = construire(jeu, suivi, commandes, langueJeu);
    images ??= preparerImages(jeu.images);
    aide();
    id = requestAnimationFrame(imageJeu);
  } catch (e) {
    pauseJeu(e.message, true);
  }
}
function reprendreJeu() {
  menu.close();
  el("#pause").blur();
  if (fini) return debut();
  avant = 0;
  id = requestAnimationFrame(imageJeu);
}
menu.oncancel = (e) => {
  e.preventDefault();
  if (!fini) reprendreJeu();
};
el("#reprendre").onclick = reprendreJeu;
el("#quitter").onclick = () => {
  stop = true;
  menu.close();
  el("#pause").textContent = t("Rejouer", "Play again");
  el("output").textContent = t("Partie terminée", "Game over");
  if (audio) el("#son").click();
};
el("#pause").onclick = () => (stop ? debut() : pauseJeu());
addEventListener("keydown", (e) => {
  if (e.ctrlKey || e.altKey || e.metaKey || stop) return;
  // Le menu annonce R, en pause comme à la fin.
  if (menu.open) {
    if (e.code === "KeyR" && !e.repeat) {
      e.preventDefault();
      menu.close();
      debut();
    }
    return;
  }
  if (e.code === "Escape" && !e.repeat) {
    e.preventDefault();
    pauseJeu();
    return;
  }
  if (e.code === "KeyR" && !e.repeat) {
    debut();
    return;
  }
  if (e.target instanceof HTMLButtonElement && ["Space", "Enter", "NumpadEnter"].includes(e.code)) return;
  if (axes.some(([, ...codes]) => codes.includes(e.code))) {
    e.preventDefault();
    pressees.add(e.code);
    if (!e.repeat && (e.code === "KeyW" || e.code === "KeyA")) {
      const nom = e.key.toLowerCase();
      if ("zqwa".includes(nom) && nom.length === 1) {
        ++lecture;
        aide(nom === "z" || nom === "q" ? "ZQSD" : "WASD");
      }
    }
  }
});
addEventListener("keyup", (e) => pressees.delete(e.code));
addEventListener("blur", () => pauseJeu());
function pointer(e) {
  const r = canvas.getBoundingClientRect();
  entreesJeu.px = ((e.clientX - r.left) * 960) / r.width;
  entreesJeu.py = ((e.clientY - r.top) * 540) / r.height;
}
canvas.onpointermove = pointer;
canvas.onpointerdown = (e) => {
  if (!menu.open && !stop && e.button === 0) {
    pointer(e);
    entreesJeu.clic = entreesJeu.appui = 1;
    // Le maintien suit le doigt même s’il sort de l’image.
    if (avance && e.isTrusted) canvas.setPointerCapture(e.pointerId);
  }
};
canvas.onpointerup = canvas.onpointercancel = canvas.onlostpointercapture = () => {
  entreesJeu.appui = 0;
};
if (avance) canvas.oncontextmenu = (e) => e.preventDefault();
if (voulue !== "fr" && avance) {
  el("#quitter").textContent = "Quit";
  el("#son").textContent = "Sound off";
}
if (suivi) suivi.dessiner = dessinerJeu;
debut();
