# Les petits mondes

Sept maquettes à tenir entre les mains. Chacune a un but, qui tient en quelques minutes.

| Monde | Le but |
| --- | --- |
| La ville de la comète | Suivre la comète, la photographier au bon moment et gagner neuf étoiles. |
| Village sous la neige | Conduire la rame de la Sept jusqu’au terminus. |
| L’île au phare | Trouver la baleine dans le faisceau, puis lui ouvrir la route du port. |
| Les carillons d’été | Jouer un air avec le vent et les clochettes. |
| La roue libre | Remettre un vélo et son atelier en marche. |
| Après la séance | Rapporter trois sardines aux chats sans prendre l’eau du taxi. |
| Le grand roux | Suivre le regard du cerf et trouver qui se cache. |

Depuis la racine du dépôt, avec Node.js 20 ou plus récent :

```sh
node jeux/petits-mondes/jouer.mjs comete
```

Les autres noms sont `alpin`, `phare`, `embruns`, `remise`, `traverse` et `lisiere`, ou `tous`. La première fois, l’archive commune et celle du monde demandé se téléchargent, et leur empreinte est vérifiée. Compte de 18 à 50 Mo selon le monde. Ensuite, le jeu tourne sans connexion. Il faut un navigateur avec WebGL 2.

| Geste | Commande |
| --- | --- |
| Jouer | Clique sur un repère ou un objet |
| Tourner autour du monde | Glisse, ou les flèches |
| Se rapprocher | Molette, deux doigts, + ou − |
| Descendre à pied | **Descendre**, Entrée ou un double clic au sol |
| Marcher | Z Q S D ou W A S D selon le clavier, ou les flèches |
| Agir à pied | E, Entrée ou un clic |
| Pause et toutes les commandes | Échap |

Le jeu suit la langue du navigateur, en français ou en anglais. `?lang=fr` et `?lang=en` la choisissent dans l’adresse. Le son est coupé à l’ouverture. Le jeu règle seul la finesse du dessin sur ta machine. `?qualite=0` (la plus belle) à `?qualite=6` (la plus légère) la fixe.

## Comment ils sont faits

- `moteur-web/` contient la simulation en C++, celle de l’application, compilée en WebAssembly par `visite.cpp`. Les règles de chaque monde sont dans `moteur-web/moteur/escales/`.
- `dessin/sources/` contient les nuanceurs de l’application. `node jeux/petits-mondes/dessin/nuanceurs.mjs` en tire `scene/nuanceurs.js` pour WebGL 2. Change les sources, jamais le résultat.
- `scene/encre.js` enchaîne les passes du dessin. `scene/visite.js` tient la page et les gestes, `scene/reperes.js` les signes posés sur l’image, `scene/son.js` les bruits, `scene/langue.js` les mots de la page.
- `scene/mondes/<monde>/decouverte.json` règle la partie, `anglais.json` porte ses textes anglais, `sons.json` ses bruits.

Pour recompiler le moteur, avec GNU Make et Emscripten 3.1.69 :

```sh
node jeux/petits-mondes/extraire.mjs
make -C jeux/petits-mondes/moteur-web -j4
python3 -m http.server 8021 --bind 127.0.0.1 --directory jeux/petits-mondes/scene
```

Ouvre ensuite `http://127.0.0.1:8021/visite.html?monde=comete`. L’extraction s’arrête si un fichier existe déjà.

## Vérifier

`node --test jeux/petits-mondes/verification.mjs` contrôle les fichiers, les droits des sons, les deux langues, et joue les sept parties jusqu’au bout sans image.

`node jeux/petits-mondes/essais/navigateur.mjs` les rejoue dans le Chrome de la machine, sans fenêtre et sans son, puis descend à pied, met en pause et remonte. Il demande Node 22 et `playwright-core`. `--images=dossier` garde les images, `--langue=en` joue en anglais. `essais/safari.swift` joue les mêmes parties dans le moteur de Safari, sur Mac. Les parties sont écrites dans `essais/parties/`.

Après un changement, `node jeux/petits-mondes/emballer.mjs` refait les archives et les inventaires.

Crédits dans [ORIGINES.md](ORIGINES.md) et [SONS.md](SONS.md).
