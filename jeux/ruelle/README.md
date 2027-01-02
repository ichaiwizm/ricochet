# La ruelle du port

Fin d’après-midi dans un port japonais. Sayo rentre du marché avec son panier, et c’est toi qui la conduis : la pente de pierre, les hortensias, les chats, le voisin sur son banc, puis la mer.

Depuis la racine du dépôt, avec Node.js 20 ou plus récent :

```sh
node jeux/ruelle/jouer.mjs
```

La première fois, une archive d’environ 97 Mo se télécharge et son empreinte est vérifiée. Ensuite, la promenade tourne sans connexion. Il faut un navigateur avec WebGL 2 et une vraie carte graphique.

| Geste | Commande |
| --- | --- |
| Diriger Sayo | Z Q S D ou W A S D selon le clavier, ou les flèches |
| Tourner la vue | Clique pour prendre la souris, ou fais glisser. Deux doigts sur un pavé tactile. |
| Presser le pas | Maj |
| Pause et toutes les commandes | Échap |

Le son est coupé à l’ouverture. Le bouton **Son coupé** le lance. La page règle seule la finesse du dessin sur ta machine. `?qualite=0` (la plus belle) à `?qualite=7` (la plus légère) la fixe dans l’adresse.

## Comment elle est faite

- `moteur-web/` contient la marche de Sayo, la caméra et les corps animés, en C++. Ce sont les fichiers de l’application, compilés en WebAssembly par `visite.cpp`.
- `dessin/sources/` contient les nuanceurs de l’application. `node dessin/nuanceurs.mjs` en tire `scene/nuanceurs.js` pour WebGL 2. Change les sources, jamais le résultat.
- `scene/peintre.js` enchaîne les passes : ombres, miroir, matières, eau, vitres, contours, lueurs et mise au point.
- `scene/visite.js` tient la page et les commandes, `scene/son.js` les bruits et la musique, `scene/qualite.js` les huit niveaux de finesse.
- `scene/monde/` est le décor. `donnees/alleger.py` le tire de la version complète, qui pèse dix fois plus : il retire ce que Sayo ne peut jamais voir, réduit ce qui reste loin et serre les tables. Il est donné pour montrer la méthode, la version complète n’est pas dans ce dépôt.

Pour recompiler le moteur, avec GNU Make et Emscripten 3.1.69 :

```sh
node jeux/ruelle/extraire.mjs
make -C jeux/ruelle/moteur-web
python3 -m http.server 8022 --bind 127.0.0.1 --directory jeux/ruelle/scene
```

Ouvre ensuite `http://127.0.0.1:8022/visite.html`. L’extraction s’arrête si un fichier existe déjà.

## Vérifier

`node --test jeux/ruelle/verification.mjs` contrôle les fichiers et les droits des sons, puis descend la ruelle jusqu’à l’eau, sans image. Les promenades écrites sont dans `essais/`. Après un changement dans `scene/`, `node jeux/ruelle/emballer.mjs` refait l’archive et les inventaires.

Crédits dans [ORIGINES.md](ORIGINES.md) et [SONS.md](SONS.md).
