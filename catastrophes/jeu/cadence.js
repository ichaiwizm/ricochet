/** Intervalles entre deux images du jeu, en millisecondes. Aucun identifiant de machine.
 * Le premier intervalle après une pause ou un chargement ne fait pas partie de la partie. */
export function cadence(emetteur) {
  let precedent, temps = 0, intervalles = [];
  return (t, actif, finesse, toile) => {
    if (!actif) { precedent = undefined; return; }
    const dt = t - precedent;
    precedent = t;
    if (!(dt > 0) || !Number.isFinite(dt)) return;
    temps += dt;
    intervalles.push(dt);
    if (temps < 5000) return;
    const images = intervalles.length;
    intervalles.sort((a,b) => a-b);
    const quantile = p => +intervalles[Math.ceil(images*p)-1].toFixed(2);
    emetteur({images, secondes:+(temps/1000).toFixed(3), medianeMs:quantile(.5), p95Ms:quantile(.95),
      plusDe33Ms:intervalles.filter(x => x > 33.33334).length, finesse,
      largeur:toile.width, hauteur:toile.height});
    temps = 0;
    intervalles = [];
  };
}

/** Dégrader la définition du dessin 3D seulement, jamais le texte.
 * Un incident isolé ne doit pas rendre le décor flou, des saccades répétées si. */
export function finesse(rendu, densite = () => window.devicePixelRatio || 1) {
  let cran = 0, somme = 0, n = 0, calme = 0, longs = 0, plein = 0, crans;
  function poser() {
    rendu.setPixelRatio(crans[cran]);
    somme = n = calme = longs = 0;
  }
  function adapter() {
    const d = Math.min(2, densite());
    if (plein === d) return;
    plein = d;
    crans = [...new Set([1, .85, .72, .6, .5].map(k => Math.max(k*plein, Math.min(plein,.75))))];
    cran = Math.min(cran, crans.length-1);
    poser();
  }
  adapter();
  return {
    /** `calcul` : part de l'image passée dans le jeu, hors dessin. Quand elle domine, un dessin plus flou n'irait pas plus vite. */
    mesurer(ms, calcul = 0) {
      if (!(ms > 0) || !Number.isFinite(ms)) return;
      if (ms > 20 && calcul > ms / 2) { longs = 0; return; }
      if (ms > 50) ++longs;
      else longs = 0;
      if (longs >= 4 && cran < crans.length-1) { ++cran; poser(); return; }
      // La reprise d'un onglet est traitée par la boucle, un pic seul est plafonné.
      somme += Math.min(ms, 75);
      if (++n < 40) return;
      adapter();
      if (!n) return;
      const m = somme/n;
      somme = n = 0;
      if (m > 20 && cran < crans.length-1) { ++cran; poser(); }
      else if (m < 17.5 && cran) { if (++calme >= 20) { --cran; poser(); } }
      else calme = 0;
    },
    get valeur() { return crans[cran]; }
  };
}
