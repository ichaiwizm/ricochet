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
  ["gauche", "KeyA"], ["droite", "KeyD"], ["haut", "KeyW"], ["bas", "KeyS"],
  ["action", "Space"], ["gauche2", "ArrowLeft"], ["droite2", "ArrowRight"],
  ["haut2", "ArrowUp"], ["bas2", "ArrowDown"], ["action2", "Enter", "NumpadEnter"],
] : [
  ["gauche", "KeyA", "ArrowLeft"],
  ["droite", "KeyD", "ArrowRight"],
  ["haut", "KeyW", "ArrowUp"],
  ["bas", "KeyS", "ArrowDown"],
  ["action", "Space"],
];
function aide(touches = "ZQSD / WASD") {
  el("#aide").textContent = duo
    ? "J1 · " + touches + " · Espace ou clic pour " + jeu.action +
      " · J2 · flèches · Entrée pour " + jeu.action2
    : touches + " ou flèches · Espace ou clic pour " + jeu.action;
  el("dialog p").textContent =
    el("#aide").textContent + " · R pour recommencer";
}
aide();
async function disposition() {
  try {
    const table = await navigator.keyboard.getLayoutMap();
    aide(
      ["KeyW", "KeyA", "KeyS", "KeyD"]
        .map((k) => table.get(k))
        .join("")
        .toUpperCase() || undefined,
    );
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
    automate = construire(jeu, globalThis.suiviDesFormes);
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
  if (e.ctrlKey || e.altKey || e.metaKey || stop || menu.open) return;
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
    if (e.code === "KeyW") aide(e.key.toLowerCase() === "z" ? "ZQSD" : "WASD");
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
