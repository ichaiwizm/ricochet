// The English texts of the harbour lane. Every language has the same file, with the same names on the left.
(window.ricochetTextes ??= {}).en = {
  nom: 'The Harbour Lane',
  vue: 'The Harbour Lane. Press Esc for controls.',
  but: 'Walk Sayo down the stone lane to the water.',

  ouverture: {
    debut: 'Opening',
    decor: 'The lane is on its way…',
    peintures: 'Hanging the paintings…',
    panne: 'The walk could not start',
    recharger: 'Reload the page.',
    retour: 'Back',
  },

  // The buttons above the picture.
  barre: {
    pause: 'Pause',
    pauseEtCommandes: 'Pause and controls',
    sonActif: 'Sound on',
    sonCoupe: 'Sound off',
    plein: 'Full screen',
    fenetre: 'Window',
  },

  aide: {
    doigts: 'Left side to walk Sayo, right side to look around',
    libre: '{touches} or arrow keys to walk Sayo · click the picture to look around · Esc for controls',
    tenue: '{touches} or arrow keys to walk Sayo · Esc for controls',
  },

  // The Esc menu: the key or gesture on the left, what it does on the right.
  pause: {
    titre: 'Paused',
    commandes: 'Controls',
    faire: 'To do',
    suite: 'More controls ↓',
    reprendre: 'Resume',
    quitter: 'Quit',
    credits: 'Credits',
    echap: 'Esc',
    ou: 'W A S D or Z Q S D',
    fleches: 'Arrow keys or {touches}',
    diriger: 'Walk Sayo',
    maj: 'Hold Shift',
    presser: 'Walk faster',
    souris: 'Mouse',
    pave: 'Trackpad',
    sourisOuPave: 'Mouse or trackpad',
    tourner: 'Look around Sayo',
    rappeler: 'Show the goal and the keys again',
    liberer: 'Release the pointer',
    reprendreVue: 'Take control of the view again',
    couper: 'Turn the sound off',
    activer: 'Turn the sound on',
  },

  panne: {
    relief: 'This browser cannot draw in 3D. Open the lane in a recent version of Chrome, Edge, Firefox or Safari.',
    lumiere: 'This graphics card cannot hold the light of the lane.',
    fichier: 'A file of the lane is unavailable. Reload the page once you are back online.',
    incomplet: 'A file of the lane is incomplete. Reload the page.',
    memoire: 'The lane needs more memory than this browser allows.',
    reprise: 'Another application took over the graphics card. Reload the page to come back to the lane.',
  },

  sortie: { titre: 'Visit over', revenir: 'Go back' },
};
