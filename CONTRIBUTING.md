# Modifier Ricochet

Pour changer le lecteur ou les outils, crée une branche dans ta copie. Lance
`node --test programmes/essais.test.mjs verification.mjs`, puis essaie le jeu au clavier et au
pavé tactile. Vérifie la pause et la sortie. Si tu modifies le dessin, joins des
captures avant et après. Indique les éléments repris et leur licence.

Sous Windows, le navigateur traduit les programmes de dessin pour Direct3D. Dans un vecteur, écris
`0.` et non `0` : `node --test vitrine/nuanceurs.test.mjs` repère le mélange qu’il refuse. À chaque
mise à jour de `main`, `controle/windows/ouvrir.mjs` ouvre tous les jeux dans Edge, avec le moteur
normal de la machine. Ne lui impose jamais un autre moteur : la panne resterait cachée.

Ouvre une demande de fusion vers la branche principale. Le responsable compare
les changements et examine leur provenance avant de décider. Les contrôles
automatiques ne fusionnent rien et ne déploient rien.

Sur Linux, depuis une copie de confiance, prépare un dossier neuf avec
`git archive` de la révision à contrôler. Lance `bash controle/isoler dossier`.
Il faut Node.js 20 ou plus, Bubblewrap et les espaces de noms Linux. Les tests
ne reçoivent ni jeton ni accès réseau. Ils écrivent dans un espace temporaire
en mémoire. Le code de la proposition reste en lecture seule.

## Traduire un jeu

Catastrophes, le relais des toits, le salon de soin, l’île-cube et la ruelle du port gardent tous leurs textes
dans un dossier `langues/`, avec un fichier par langue. Pour corriger une phrase, change-la
dans le fichier de sa langue. Les mots entre accolades, comme `{nom}`, sont remplis par le jeu.

Pour ajouter une langue, copie `en.js` sous le code de la tienne, par exemple `es.js`, et
remplace `en` par ce code au début du fichier. Traduis ce qui est à droite des deux-points.
Ajoute ensuite le fichier juste avant `langue.js` dans la page du jeu et dans `sortie.html`,
puis dans `fichiers.json`. Lance `node --test vitrine/langues.test.mjs`, qui nomme les textes
oubliés. Pour voir le résultat, ajoute `?lang=es` à l’adresse du jeu.

Les autres jeux n’ont que le français et l’anglais, rangés autrement.

- Chut : toutes les phrases dans `jeux/chut/chut/textes.js`.
- La descente aux lanternes : `jeux/lanternes/scene/langue.js`.
- L’atelier : `jeux/atelier/atelier/textes.js`, et `commandes.js` pour la pause.
- Le convoi : toutes les phrases dans `jeux/convoi/convoi/textes.js`.
- Le marteau : dans `jeux/marteau/marteau/commandes.js` et `main.js`.
- Le Village et la Maison des marées : les phrases françaises dans `gestes.json` et leur
  traduction dans `anglais.json`, côte à côte dans `jeux/village/scene/mondes/`. Les mots
  de la page sont dans `jeux/village/scene/langue.js`.
- Les petits mondes : un fichier `anglais.json` par monde dans `jeux/petits-mondes/scene/mondes/`.
- Les promenades : `jeux/promenades/scene/langue.js`.

## Proposer un jeu

Pour proposer un jeu, utilise [Découvrir](programmes/publier.md). Les demandes de fusion sont réservées aux modifications de Ricochet.
