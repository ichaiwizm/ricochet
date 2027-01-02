// Les textes du salon de soin en français. Chaque langue a le même fichier, avec les mêmes noms à gauche.
// {nom}, {n}… sont remplis par le jeu.
(window.ricochetTextes ??= {}).fr = {
  nom: 'Le salon de soin',

  // La consigne change avec l'outil en main et ce qui reste sur le visage.
  guide: {
    brosse: 'Prends la grosse brosse ronde et frotte une tache.',
    levres: 'Ce pinceau sert aux lèvres. Prends la grosse brosse ronde.',
    frotter: 'Frotte une tache pour faire mousser.',
    eponge: 'Prends l’éponge bleue et essuie la mousse.',
    essuyer: 'Essuie la mousse sur les taches.',
    fini: 'Bravo ! Essaie les autres soins.',
    taches: '{fait} / {total} taches nettoyées',
    indisponible: 'Progression indisponible',
  },

  // Le menu d'Échap : à gauche la touche ou le geste, à droite ce qu'il fait.
  pause: {
    titre: 'En pause',
    commandes: 'Commandes',
    suite: 'Plus de commandes ↓',
    reprendre: 'Reprendre',
    quitter: 'Quitter',
    echap: 'Échap',
    clic: 'Clic',
    outil: 'Choisir un outil',
    glisser: 'Glisser',
    utiliser: 'Utiliser l’outil sur le visage',
    survoler: 'Survoler le visage',
    rapprocher: 'Rapprocher la vue',
    neuf: 'Remettre à neuf',
    nuit: 'Passer du jour à la nuit',
  },

  sortie: { titre: 'Partie terminée', rejouer: 'Revenir au salon' },
};
