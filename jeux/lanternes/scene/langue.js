// Les mots de la page, en français et en anglais.
(() => {
  "use strict";
  // L'application donne sa langue. Sur le web, la galerie passe ?lang=, puis vient la langue du système.
  const demande=new URLSearchParams(location.search).get("lang"), systeme=navigator.languages?.[0] || navigator.language || "fr";
  const anglais=window.ricochetEntrees ? window.ricochetEntrees.anglais===true : demande==="en" || demande!=="fr" && !/^fr\b/i.test(systeme);
  const MOTS={
    "La descente aux lanternes":"Lantern Run", "Passe sous chaque guirlande pour allumer ses lanternes, et arrive en bas avant la lueur.":"Ski under every garland to light its lanterns, and reach the bottom before the glow.",
    "tourner":"turn", "se baisser, plus vite":"tuck, go faster", "freiner":"brake", "sauter":"jump", "Espace":"Space", "Descendre":"Go", "Redescendre":"Run again", "Pause":"Pause", "La neige se pose…":"The snow is settling…", "ARRIVÉE":"FINISH",
    "Le ricochet du jour":"Today’s Run", "Le grand parcours":"The full run", "Défier un ami":"Challenge a friend", "Lien du défi":"Challenge link", "Défi gagné":"Challenge won", "Le défi tient encore":"The challenge still stands",
    "Une piste courte, la même pour tout le monde, et une autre demain. Allume les lanternes et devance la lueur.":"One short run, the same for everyone, and a new one tomorrow. Light the lanterns and beat the glow.",
    "Un ami est descendu en {t}. Sa lueur part avec toi : arrive avant elle.":"A friend skied this in {t}. Their glow starts with you: get there first.",
    "Ce lien est abîmé, le passage de ton ami n’a pas pu s’ouvrir. Voici quand même la piste de ce jour-là.":"This link is damaged, so your friend’s run could not open. Here is that day’s slope anyway.",
    "Lien copié, avec ton passage de {t}":"Link copied, with your {t} run", "Copie ce lien, il porte ton passage de {t}":"Copy this link, it carries your {t} run",
    "Son coupé":"Sound off", "Son actif":"Sound on", "Lanterne manquée · +2 s":"Lantern missed · +2 s", "{t} s en l’air":"{t} s of air",
    "Tu es arrivé avant la lueur":"You beat the glow", "La lueur est arrivée avant toi":"The glow got there first", "Ton meilleur passage":"Your best run", "Ton meilleur passage tient encore":"Your best run still stands",
    "Lanterne d’or":"Gold lantern", "Lanterne d’argent":"Silver lantern", "Lanterne de bronze":"Bronze lantern", "Pas encore de médaille":"No medal yet", "L’or est à {t}":"Gold is {t}", "L’argent est à {t}":"Silver is {t}", "Le bronze est à {t}":"Bronze is {t}", "La plus haute récompense":"The highest award", "{t} s d’avance":"{t} s ahead", "{t} s devant la lueur":"{t} s ahead of the glow", "{t} s derrière la lueur":"{t} s behind the glow", "{t} s de retard":"{t} s behind", "{a} lanternes sur {n}":"{a} of {n} lanterns",
    "{g} {d} ou ← →":"{g} {d} or ← →", "{z} ou ↑":"{z} or ↑", "{s} ou ↓":"{s} or ↓", "Tourner":"Turn", "Se baisser pour aller plus vite":"Tuck to go faster", "Freiner en travers":"Brake sideways", "Espace, tenir puis lâcher":"Space, hold then release", "Sauter":"Jump", "Repartir du haut":"Restart from the top", "Activer le son":"Turn the sound on", "Couper le son":"Turn the sound off", "Glisser sur le pavé":"Move on the trackpad", "Souris, après un clic":"Mouse, after a click", "Tourner aussi":"Turn as well",
    "En pause":"Paused", "Plus de commandes ↓":"More controls ↓", "Commandes":"Controls", "Reprendre":"Resume", "Quitter":"Quit", "Crédits":"Credits", "Échap":"Esc", "Virgule":"Comma", "Molette":"Wheel", "Deux doigts":"Two fingers", "Deux doigts ou molette":"Two fingers or wheel", "Z Q S D ou W A S D":"W A S D or Z Q S D",
    "Partie terminée":"Game over", "Revenir":"Back to the game", "Retour":"Back", "Le jeu n’a pas pu s’ouvrir. Recharge la page.":"The game could not open. Reload the page.", "La carte graphique a été reprise par une autre application. Recharge la page.":"Another app took over the graphics card. Reload the page."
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
