const el = (nom) => document.querySelector(nom),
  canvas = el("canvas"),
  menu = el("dialog");
const jeu = JSON.parse(el("#jeu").textContent);
document.title = el("h1").textContent = jeu.titre;
el("#but").textContent = jeu.but;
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
const duo = jeu.format === 3 && jeu.joueurs === 2;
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
      const signes = indices.length === 4 ? "flèches" : lettres(fleches);
      actions.push(duo ? (second ? signes : groupe) : groupe + " ou " + signes);
    }
    const touche = commandes.has("action" + suffixe);
    const clic = commandes.has("clic");
    if (touche || (clic && !second)) {
      const geste = second ? "Entrée" : touche ? "Espace ou clic" : "Clic";
      actions.push(geste + " pour " + jeu["action" + suffixe]);
    }
    // Un jeu qui suit le pointeur le dit, même quand aucune touche ne sert.
    if (!second && (commandes.has("px") || commandes.has("py"))) actions.unshift("Déplace le pointeur");
    if (actions.length) {
      indications.push((duo ? (second ? "J2 · " : "J1 · ") : "") + actions.join(" · "));
    }
  }
  el("#aide").textContent = indications.join("   /   ");
  el("dialog p").textContent = [...indications, "R pour recommencer"].join(" · ");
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
function pauseJeu(titre = "En pause", fin = false) {
  if (stop || menu.open) return;
  fini = fin;
  cancelAnimationFrame(id);
  pressees.clear();
  entreesJeu.clic = 0;
  el("h2").textContent = titre;
  el("#reprendre").textContent = fin ? "Rejouer" : "Reprendre";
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
el("#son").onclick = () => {
  if (audio) {
    audio.close();
    audio = null;
  } else audio = new AudioContext();
  el("#son").textContent = audio ? "Son actif" : "Son coupé";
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
    const r = automate({ ...entreesJeu, temps, dt });
    entreesJeu.clic = 0;
    dessinerJeu(canvas, r.dessin);
    if (r.son) jouerSon(r.son);
    if (r.score) el("output").textContent = String(Math.round(r.score[0]));
    if (r.resultat?.[0])
      return pauseJeu(r.resultat[0] > 0 ? "Bravo !" : "Essaie encore", true);
    id = requestAnimationFrame(imageJeu);
  } catch (e) {
    pauseJeu(e.message, true);
  }
}
function debut() {
  cancelAnimationFrame(id);
  avant = temps = 0;
  dernierSon = -1;
  fini = stop = false;
  pressees.clear();
  el("#pause").blur();
  el("#pause").textContent = "Échap · Menu";
  el("output").textContent = "";
  try {
    commandes.clear();
    automate = construire(jeu, globalThis.suiviDesFormes, commandes);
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
  el("#pause").textContent = "Rejouer";
  el("output").textContent = "Partie terminée";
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
    entreesJeu.clic = 1;
  }
};
debut();
