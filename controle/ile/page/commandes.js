// Scènes intégrées. Le lecteur de l’application a déjà installé la pause et ses raccourcis.
(() => {
  const commandes = window.ricochetEntrees;
  let nuit = false;
  window.ricochetScene = {
    postMessage({etat}) {
      if (etat === 'pret' && commandes.ouvert) window.__scene?.pause(true);
      if (etat === 'erreur') commandes.signalerErreur();
    }
  };
  addEventListener('ricochet-pause', () => commandes.menu(true));
  addEventListener('ricochet-menu', e => window.__scene?.pause(e.detail));
  addEventListener('keydown', e => {
    if (e.repeat || e.altKey || e.ctrlKey || e.metaKey || e.isComposing || commandes.ouvert || !window.__scene) return;
    if (e.code === 'KeyC') window.__scene.recentrer();
    if (e.code === 'KeyN' && (!window.__scene.construire || document.documentElement.dataset.rendu === 'trait'))
      window.__scene.nuit(nuit = !nuit);
    if (e.code === 'KeyR') window.__scene.construire?.();
  });
})();
