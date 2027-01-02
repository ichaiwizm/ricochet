// The English texts of the spa. Every language has the same file, with the same names on the left.
// {nom}, {n}… are filled in by the game.
(window.ricochetTextes ??= {}).en = {
  nom: 'The Spa',

  // The instruction follows the tool in hand and what is left on the face.
  guide: {
    brosse: 'Take the big round brush and rub a spot.',
    levres: 'This brush is for the lips. Take the big round one.',
    frotter: 'Rub a spot to work up a lather.',
    eponge: 'Take the blue sponge and wipe the lather off.',
    essuyer: 'Wipe the lather off the spots.',
    fini: 'Well done! Try the other treatments.',
    taches: '{fait} / {total} spots cleaned',
    indisponible: 'Progress unavailable',
  },

  // The Esc menu: the key or gesture on the left, what it does on the right.
  pause: {
    titre: 'Paused',
    commandes: 'Controls',
    suite: 'More controls ↓',
    reprendre: 'Resume',
    quitter: 'Quit',
    echap: 'Esc',
    clic: 'Click',
    outil: 'Choose a tool',
    glisser: 'Drag',
    utiliser: 'Use the tool on the face',
    survoler: 'Hover over the face',
    rapprocher: 'Move closer',
    neuf: 'Start fresh',
    nuit: 'Switch between day and night',
  },

  sortie: { titre: 'Game over', rejouer: 'Back to the spa' },
};
