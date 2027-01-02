// Choisit la langue du jeu et donne ses textes. Ce fichier se charge après ceux des langues.
// Pour ajouter une langue : copie en.js sous un autre code (es.js par exemple), traduis ce qui est
// à droite des deux-points, puis ajoute le fichier à la page du jeu, à sortie.html et à fichiers.json.
window.ricochetLangue = (() => {
  'use strict';
  const textes = window.ricochetTextes;
  // La galerie passe ?lang=. Sans elle, c'est la langue du système, puis l'anglais.
  const souhaits = [new URLSearchParams(location.search).get('lang'), navigator.languages?.[0] || navigator.language || 'fr', 'en'];
  const code = souhaits.map(s => String(s ?? '').toLowerCase().split('-')[0]).find(s => Object.hasOwn(textes, s)) ?? 'fr';
  const accord = new Intl.PluralRules(code);
  const chercher = (source, cle) => cle.split('.').reduce((o, k) => o?.[k], source);

  /** Le texte d'une clé « groupe.nom ». Un texte à deux formes (one, other) s'accorde avec la valeur n. */
  function t(cle, valeurs = {}) {
    let x = chercher(textes[code], cle) ?? chercher(textes.fr, cle);
    if (x && typeof x === 'object') x = x[accord.select(valeurs.n)] ?? x.other;
    if (typeof x !== 'string') { console.error('Texte absent : ' + cle); return cle; }
    return x.replace(/\{(\w+)\}/g, (tout, nom) => Object.hasOwn(valeurs, nom) ? valeurs[nom] : tout);
  }
  /** Un nombre écrit comme dans cette langue. */
  const nombre = (n, decimales = 0) => n.toLocaleString(code, { minimumFractionDigits: decimales, maximumFractionDigits: decimales, useGrouping: false });
  const a = cle => chercher(textes[code], cle) !== undefined || chercher(textes.fr, cle) !== undefined;

  document.documentElement.lang = code;
  for (const e of document.querySelectorAll('[data-texte]')) e.textContent = t(e.dataset.texte);
  for (const e of document.querySelectorAll('[data-etiquette]')) e.setAttribute('aria-label', t(e.dataset.etiquette));
  return { code, t, a, nombre };
})();
