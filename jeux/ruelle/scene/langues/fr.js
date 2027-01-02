// Les textes français de la ruelle. Chaque langue a le même fichier, avec les mêmes noms à gauche.
(window.ricochetTextes ??= {}).fr = {
  nom: 'La ruelle du port',
  vue: 'La ruelle du port. Échap pour les commandes.',
  but: 'Descends la ruelle avec Sayo, jusqu’à l’eau.',

  ouverture: {
    debut: 'Ouverture',
    decor: 'Le décor arrive…',
    peintures: 'Les peintures se posent…',
    panne: 'La promenade n’a pas pu commencer',
    recharger: 'Recharge la page.',
    retour: 'Retour',
  },

  // Les boutons du haut de l'image.
  barre: {
    pause: 'Pause',
    pauseEtCommandes: 'Pause et commandes',
    sonActif: 'Son actif',
    sonCoupe: 'Son coupé',
    plein: 'Plein écran',
    fenetre: 'Fenêtre',
  },

  aide: {
    doigts: 'À gauche pour diriger Sayo, à droite pour tourner la vue',
    libre: '{touches} ou flèches pour diriger Sayo · clique dans l’image pour tourner la vue · Échap pour les commandes',
    tenue: '{touches} ou flèches pour diriger Sayo · Échap pour les commandes',
  },

  // Le menu d'Échap : la touche ou le geste à gauche, ce qu'il fait à droite.
  pause: {
    titre: 'En pause',
    commandes: 'Commandes',
    faire: 'À faire',
    suite: 'Plus de commandes ↓',
    reprendre: 'Reprendre',
    quitter: 'Quitter',
    credits: 'Crédits',
    echap: 'Échap',
    ou: 'Z Q S D ou W A S D',
    fleches: 'Flèches ou {touches}',
    diriger: 'Diriger Sayo',
    maj: 'Maj maintenue',
    presser: 'Presser le pas',
    souris: 'Souris',
    pave: 'Pavé tactile',
    sourisOuPave: 'Souris ou pavé tactile',
    tourner: 'Tourner la vue autour de Sayo',
    rappeler: 'Revoir le but et les touches',
    liberer: 'Libérer le pointeur',
    reprendreVue: 'Reprendre le contrôle de la vue',
    couper: 'Couper le son',
    activer: 'Activer le son',
  },

  panne: {
    relief: 'Ce navigateur ne propose pas le dessin en relief. Ouvre la ruelle dans une version récente de Chrome, Edge, Firefox ou Safari.',
    lumiere: 'Cette carte graphique ne sait pas garder la lumière de la ruelle.',
    fichier: 'Un fichier de la ruelle est indisponible. Recharge la page quand la connexion sera rétablie.',
    incomplet: 'Un fichier de la ruelle est incomplet. Recharge la page.',
    memoire: 'La ruelle demande trop de mémoire à ce navigateur.',
    reprise: 'La carte graphique a été reprise par une autre application. Recharge la page pour revenir dans la ruelle.',
  },

  sortie: { titre: 'Visite terminée', revenir: 'Revenir' },
};
