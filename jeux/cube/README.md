# L’île-cube

Suis l’eau d’un bassin à l’autre jusque sous les jardins suspendus. Cette maquette se regarde de tous les côtés. Il n’y a ni score ni fin imposée.

Depuis ce dossier, lance `node jouer.mjs` ou `node jouer.mjs --trait` pour la version dessinée. Glisse pour tourner, pince pour approcher, C pour recentrer et R pour revoir la construction. En mode trait, N change l’heure. Échap ouvre les commandes.

## Fabrication

Les fichiers calculés sont livrés avec les ressources. Pour étudier les générateurs, travaille dans une copie séparée sous Linux avec Python, NumPy, SciPy, scikit-image, Numba et Pillow. Dans `sources`, crée un dossier vide `sortie`, puis exécute les commandes suivantes.

```sh
python3 forme.py sortie 0.056
python3 naissance.py sortie
python3 ville.py sortie
python3 ciel.py sortie/ciel.webp
```

## Crédits

Ricochet a créé les formes, le ciel et les textures. Le trait s’inspire du [dessin de Charmer](https://x.com/CharmerChenmeng/status/2138203648018579801). La ville reprend le contraste d’échelles d’une [image de MadMaraca](https://x.com/MadMaraca/status/2138328164401352999). Aucune de ces images n’est distribuée. Three.js 0.170.0 et OrbitControls conservent leur [licence MIT](cube/vendor/LICENSE.txt).
