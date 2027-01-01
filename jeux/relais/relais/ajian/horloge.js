// Le déplacement du joueur garde son temps réel. Seul le geste change de vitesse.
// Les instants sont ceux de la séquence. Un retour ne déclenche aucun événement.
export function horloge(suite, signaler = () => {}) {
  const { duree, evenements } = suite;
  let temps = 0, vitesse = 1, pause = false, prochain = 0;
  let limite = duree;
  function verifier(t) {
    if (!Number.isFinite(t) || t < 0 || t > duree)
      throw new RangeError('Instant hors de la séquence Ajian.');
    return t;
  }
  function aller(t = 0) {
    temps = verifier(t);
    limite = duree;
    prochain = 0;
    while (prochain < evenements.length && evenements[prochain].temps < temps) prochain++;
    return temps;
  }
  function avancer(dt) {
    if (!Number.isFinite(dt) || dt < 0) throw new RangeError('Durée de lecture invalide.');
    if (pause || !dt || temps >= limite) return temps;
    temps = Math.min(limite, temps + dt * vitesse);
    // Tous les repères franchis sont livrés, même entre deux images espacées.
    // Les changements de position et de pause se décident après cette boucle.
    const fin = temps;
    const debut = prochain;
    while (prochain < evenements.length && evenements[prochain].temps <= fin) prochain++;
    const suiteDesSignaux = prochain;
    for (let i = debut; i < suiteDesSignaux; i++) signaler(evenements[i]);
    return temps;
  }
  function arreterA(t) {
    if (verifier(t) < temps) throw new RangeError('Le point d’arrêt est déjà passé.');
    limite = t;
  }
  function regler(facteur) {
    if (!Number.isFinite(facteur) || facteur <= 0) throw new RangeError('Vitesse de lecture invalide.');
    vitesse = facteur;
  }
  return {
    avancer, aller, arreterA, regler,
    poursuivre() { limite = duree; },
    suspendre(oui) { pause = Boolean(oui); },
    get maintenant() { return temps; },
    get vitesse() { return vitesse; },
    get enAttente() { return temps >= limite && temps < duree; },
    get termine() { return temps >= duree; },
  };
}
