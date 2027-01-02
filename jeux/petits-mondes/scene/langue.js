// Les mots de la page. Ceux de chaque monde sont dans sa règle et dans son anglais.json.
(() => {
  "use strict";
  // La galerie passe ?lang=. Sans elle, c'est la langue du système, puis l'anglais.
  const demande=new URLSearchParams(location.search).get("lang"), systeme=navigator.languages?.[0] || navigator.language || "fr";
  const anglais=demande==="en" || demande!=="fr" && !/^fr\b/i.test(systeme);
  const MOTS={
    "Pause":"Pause", "Pause et commandes":"Pause and controls", "Son coupé":"Sound off", "Son actif":"Sound on",
    "Remonter":"Go up", "Descendre":"Go down", "Plein écran":"Full screen", "Fenêtre":"Window",
    "Ouverture":"Opening", "Partie terminée":"Game over", "Revenir":"Back to the game", "Retour":"Back", "Le décor arrive…":"The scene is on its way…", "Le dessin se prépare…":"Getting the picture ready…",
    "Le jeu n’a pas pu s’ouvrir":"The game could not open", "Recharge la page.":"Reload the page.",
    "Un fichier du jeu est indisponible. Recharge la page quand la connexion sera rétablie.":"A game file is unavailable. Reload the page once you are back online.",
    "Ce navigateur n’ouvre pas WebGL 2, dont le dessin a besoin.":"This browser cannot open WebGL 2, which the picture needs.",
    "La carte graphique a été reprise par une autre application. Recharge la page.":"Another app took over the graphics card. Reload the page.",
    "Choisis un endroit dégagé au sol":"Pick a clear spot on the ground", "Échap pour les commandes.":"Esc for the controls.",
    "En pause":"Paused", "Plus de commandes ↓":"More controls ↓", "Commandes":"Controls", "Reprendre":"Resume", "Quitter":"Quit", "Crédits":"Credits",
    "Échap":"Esc", "Entrée":"Enter", "Molette":"Wheel", "Deux doigts":"Two fingers", "Deux doigts ou molette":"Two fingers or wheel",
    "Z Q S D ou W A S D":"W A S D or Z Q S D", "Souris":"Mouse", "Pavé tactile":"Trackpad", "Souris ou pavé tactile":"Mouse or trackpad",
    "Toucher un repère ou un objet":"Tap a marker or an object", "Écarter deux doigts":"Pinch", "Glisser à gauche":"Drag on the left", "Glisser à droite":"Drag on the right", "Toucher":"Tap",
    "Clic sur un repère ou un objet":"Click a marker or an object", "Jouer":"Play", "Glisser":"Drag", "Flèches ou {m}":"Arrows or {m}",
    "Tourner autour du monde":"Turn around the world", "Se rapprocher ou reculer":"Move closer or back", "{z}, + ou −":"{z}, + or −",
    "Alt et glisser":"Alt and drag", "Déplacer la vue":"Move the view", "Recentrer":"Center the view",
    "Entrée ou double clic":"Enter or double click", "Descendre à pied":"Walk inside", "Marcher":"Walk", "Maj maintenue":"Hold Shift", "Courir":"Run",
    "Regarder autour de soi":"Look around", "{e}, Entrée ou clic":"{e}, Enter or click", "Agir sur ce que tu regardes":"Act on what you look at",
    "Retour arrière":"Backspace", "Revoir le monde de haut":"See the world from above", "Tab":"Tab",
    "Libérer le pointeur":"Release the pointer", "Reprendre le contrôle de la vue":"Take back control of the view",
    "Couper le son":"Turn the sound off", "Activer le son":"Turn the sound on",
    "À gauche pour marcher, à droite pour regarder, toucher pour agir":"Left side to walk, right side to look, tap to act",
    "{m} ou flèches pour marcher, {e} pour agir, Échap pour les commandes":"{m} or arrows to walk, {e} to act, Esc for the controls"
  };
  const absents=new Set();
  const dire=(texte, valeurs={})=>{
    let t=texte;
    if(anglais) { if(MOTS[texte]) t=MOTS[texte]; else absents.add(texte); }
    return t.replace(/\{(\w)\}/g, (tout, n)=>valeurs[n]??tout);
  };
  document.documentElement.lang=anglais ? "en" : "fr";
  window.ricochetLangue={anglais, dire, absents};
  addEventListener("DOMContentLoaded", ()=>{
    for(const e of document.querySelectorAll("[data-mot]")) e.textContent=dire(e.dataset.mot);
    for(const e of document.querySelectorAll("[data-nom]")) e.setAttribute("aria-label", dire(e.dataset.nom));
  });
})();
