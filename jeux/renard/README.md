# Le renard qui boude

Dans un vieux village à l’encre, il pleut depuis trois jours parce que le renard du sanctuaire boude. Il a faim, il sent la soupe et il a la tête mouillée : à toi de t’en occuper. Quand il ne boude plus, la pluie s’arrête pour de bon.

Depuis la racine du dépôt, avec Node.js 20 ou plus récent :

```sh
node jeux/renard/jouer.mjs
```

La première fois, une archive d’environ 31 Mo se télécharge et son empreinte est vérifiée. Ensuite, le jeu tourne sans connexion. Il faut un navigateur avec WebGL 2.

La partie dure environ cinq minutes. Le cuisinier, la grand-mère, l’enfant de la flaque et le tanuki ont aussi quelque chose à dire, et leurs phrases changent au fil de l’histoire.

| Geste | Commande |
| --- | --- |
| Marcher | Z Q S D ou W A S D selon le clavier, ou les flèches |
| Regarder | Clique pour prendre la souris, ou fais glisser. Deux doigts sur un pavé tactile. |
| Parler, prendre, poser, s’asseoir | E, ou un clic sur le bouton qui s’affiche |
| Courir | Maj |
| Voir le village de haut | **Remonter** |
| Pause et toutes les commandes | Échap |

Le jeu est en français et en anglais, selon la langue du navigateur. `?lang=en` ou `?lang=fr` la choisit. Le but en cours se relit dans la pause.

Le son est coupé à l’ouverture. Le bouton **Son coupé** le lance. Le jeu règle seul la finesse du dessin sur ta machine. `?qualite=0` (la plus belle) à `?qualite=6` (la plus légère) la fixe dans l’adresse.

## Comment il est fait

- `moteur-web/` contient la simulation en C++, celle de l’application, compilée en WebAssembly par `visite.cpp`. C’est le même moteur que [le Village des marées](../village).
- `dessin/sources/` contient les nuanceurs de l’application. `node dessin/nuanceurs.mjs` en tire `scene/nuanceurs.js` pour WebGL 2. Change les sources, jamais le résultat.
- `scene/encre.js` enchaîne les passes du dessin. `scene/visite.js` tient la page et les gestes, `scene/son.js` les bruits de pluie et de pas, `scene/qualite.js` les sept niveaux de finesse.
- `scene/mondes/japon/gestes.json` décrit ce que l’on peut prendre, à qui l’on parle et l’histoire. C’est le premier fichier à modifier. `anglais.json`, à côté, donne chaque phrase en anglais. Les mots de la page sont dans `scene/langue.js`.
- `"eclaircie"` dans `monde.json` est le nombre de secondes que met la pluie à s’arrêter après la dernière étape.
- [`../serre/`](../serre) allège la maquette pour le réseau. `serrer.py` arrondit les places à un demi-millimètre au plus et serre le reste à l’octet près, puis `serre.c` la relit dans la page.
- `sources/prises.py` montre comment le bol, le seau de yuzus et le chapeau ont été préparés. Il travaille sur les fichiers de l’atelier, qui ne sont pas dans le dépôt.

Pour recompiler le moteur, avec GNU Make et Emscripten 3.1.69 :

```sh
node jeux/renard/extraire.mjs
make -C jeux/renard/moteur-web -j4
python3 -m http.server 8021 --bind 127.0.0.1 --directory jeux/renard/scene
```

Ouvre ensuite `http://127.0.0.1:8021/visite.html`. L’extraction s’arrête si un fichier existe déjà.

## Vérifier

`node --test jeux/renard/verification.mjs` contrôle les fichiers, les droits des sons, la traduction et rejoue l’histoire jusqu’au bout, sans image. Le trajet se lit dans `essais/trajets/japon/histoire.txt`.

Crédits dans [ORIGINES.md](ORIGINES.md) et [SONS.md](SONS.md).
