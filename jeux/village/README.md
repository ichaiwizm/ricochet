# Le Village et la Maison des marées

Un petit port japonais à l’encre et en couleurs. Le voisin du banc a oublié sa tasse de l’autre côté de la voie. En chemin, il y a un café-librairie, trois chats, un vélo et une nuit qui tombe.

Depuis la racine du dépôt, avec Node.js 20 ou plus récent :

```sh
node jeux/village/jouer.mjs
```

Pour la **Maison des marées**, un pavillon sur l’eau dont le gardien est parti chercher du sel, lance :

```sh
node jeux/village/jouer.mjs marees
```

Sa lanterne est restée sur le pont, ses sandales sont en travers et son cahier dit le reste. La partie dure environ trois minutes et finit sur un coussin, à côté du chat.

La première fois, une archive d’environ 43 Mo se télécharge et son empreinte est vérifiée. Ensuite, le jeu tourne sans connexion. Il faut un navigateur avec WebGL 2.

| Geste | Commande |
| --- | --- |
| Marcher, rouler | Z Q S D ou W A S D selon le clavier, ou les flèches |
| Regarder | Clique pour prendre la souris, ou fais glisser. Deux doigts sur un pavé tactile. |
| Ouvrir, prendre, parler, lire, monter à vélo | E, ou un clic sur le bouton qui s’affiche |
| Courir | Maj |
| Voir le village de haut | **Remonter** |
| Pause et toutes les commandes | Échap |

Les deux lieux sont en français et en anglais, selon la langue du navigateur. `?lang=en` ou `?lang=fr` la choisit. Le but en cours se relit dans la pause.

Le son est coupé à l’ouverture. Le bouton **Son coupé** le lance. Le jeu règle seul la finesse du dessin sur ta machine. `?qualite=0` (la plus belle) à `?qualite=6` (la plus légère) la fixe dans l’adresse.

## Comment il est fait

- `moteur-web/` contient la simulation en C++, celle de l’application, compilée en WebAssembly par `visite.cpp`.
- `dessin/sources/` contient les nuanceurs de l’application. `node dessin/nuanceurs.mjs` en tire `scene/nuanceurs.js` pour WebGL 2. Change les sources, jamais le résultat.
- `scene/encre.js` enchaîne les passes du dessin. `scene/visite.js` tient la page et les gestes, `scene/son.js` les bruits et la musique, `scene/qualite.js` les sept niveaux de finesse.
- `scene/mondes/village-marees/gestes.json` décrit ce que l’on peut faire, les dialogues, les lectures et l’histoire. C’est le premier fichier à modifier. `anglais.json`, à côté, donne chaque phrase en anglais. Les mots de la page sont dans `scene/langue.js`.

Pour recompiler le moteur, avec GNU Make et Emscripten 3.1.69 :

```sh
node jeux/village/extraire.mjs
make -C jeux/village/moteur-web -j4
python3 -m http.server 8021 --bind 127.0.0.1 --directory jeux/village/scene
```

Ouvre ensuite `http://127.0.0.1:8021/visite.html`. L’extraction s’arrête si un fichier existe déjà.

## Vérifier

`node --test jeux/village/verification.mjs` contrôle les fichiers, les droits des sons et rejoue dix trajets jusqu’au bout, sans image. `node jeux/village/essais/sans-image.mjs village-marees histoire` en rejoue un seul. Le format des trajets se lit dans `essais/trajets/village-marees/`.

## Ajouter un lieu du même dessin

Rien dans le moteur ni dans l’afficheur ne nomme le village. Un lieu est un dossier `scene/mondes/<lieu>/` avec `monde.bin` (la maquette passée par [`../serre/serrer.py`](../serre)), `monde.json`, `gestes.json`, `sons.json` et `anglais.json`, plus une entrée dans `scene/lieux.json` pour ses musiques. Ouvre-le avec `?lieu=<lieu>`. Après un ajout, `node jeux/village/emballer.mjs` refait l’archive et les inventaires.

Crédits dans [ORIGINES.md](ORIGINES.md) et [SONS.md](SONS.md).
