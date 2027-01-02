# Créer un défi dans Catastrophes

Lance `node jouer.mjs`, puis choisis **Défis** et **Premier caillou**.
Tiens le bouton enfoncé sur la tour rouge jusqu’à ce que le cercle s’agrandisse.
Relâche et laisse les morceaux retomber. Sur un pavé tactile, tu peux aussi
cliquer brièvement plusieurs fois pour lancer de petits météores.

## Essayer une règle

1. Quitte la partie avec Échap, ferme l’onglet et arrête le serveur avec Ctrl+C.
2. Ouvre [la liste des défis](catastrophes/jeu/defis.js) dans un éditeur.
   Duplique la première entrée entre accolades, en séparant les entrées par une virgule.
3. Donne à la copie un nouvel `id`, par exemple `tour-express`. Essaie trois
   coups au lieu de cinq dans `coups`.
4. Écris son `nom` et sa consigne `dit` sous ce même identifiant, dans la partie
   `defis` de [fr.js](catastrophes/langues/fr.js) et de [en.js](catastrophes/langues/en.js).
5. Relance le serveur et choisis le nouveau défi. Vérifie que le jeu s’arrête
   si tu rates tes trois coups, puis recommence et fais tomber la tour.

Le regard initial dépend de `regard`. Si un bâtiment cache ce qu’il faut voir, `oeil`
fait partir d’un autre point que le toit, avec ses deux coordonnées sur le plan.
Toutes les conditions de `but` doivent
être remplies pour gagner. Les bâtiments dans `garde` doivent rester debout.
Une victoire donne une étoile et chacune des deux conditions dans `etoiles`
peut en ajouter une. Observe **Pas la mairie** pour combiner ces règles.

Ces changements modifient ta copie de la ville. Pour inventer un jeu indépendant,
ouvre [le guide du lecteur programmable](programmes/README.md).
