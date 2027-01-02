# La route aux pastèques

![Un camion chargé de pastèques au départ d’une route de terre](pasteques/couverture.jpg)

Conduis un camion plein de pastèques jusqu’au marché, de l’autre côté de la vallée. Trop vite sur une bosse, elles sautent de la benne et éclatent. Trop doucement, le marché ferme. Trois livraisons, de plus en plus chargées.

Depuis la racine du dépôt, avec Node.js 20 ou plus récent, lance `node jeux/pasteques/jouer.mjs`. La première fois, le jeu télécharge ses ressources, environ 19 Mo, et vérifie leur empreinte. Après, il se joue sans connexion.

| Touche | Effet |
| --- | --- |
| Z Q S D, W A S D ou les flèches | Accélérer, freiner, tourner. Freiner encore pour reculer |
| Espace | Frein à main |
| C | Changer de vue |
| R | Recommencer |
| M | Couper ou remettre le son |
| Échap | Pause, volume, sortie |

Le son est coupé au départ. Ajoute `?lang=en` à l’adresse pour jouer en anglais.

## Comment c’est fait

Rien n’est joué d’avance. Le camion a six roues, des ressorts et un moteur à cinq vitesses. Chaque pastèque roule, cogne et pèse pour de vrai dans la benne. Au-dessus d’une certaine force de choc, elle éclate en huit quartiers.

| Pour changer | Ouvre |
| --- | --- |
| Les livraisons, le temps, le nombre de pastèques, ce qui traîne sur la route | [trajet.js](pasteques/trajet.js) |
| Les virages, les côtes, les bosses, le tremplin | [trajet.js](pasteques/trajet.js), puis `node fabrique/tracer.mjs` |
| La force du moteur, les ressorts, la solidité des pastèques | [conduite.cpp](moteur-web/conduite.cpp), puis `make` |
| La règle, la caméra, les textes | [main.js](pasteques/main.js), [commandes.js](pasteques/commandes.js) |
| Le bruit du moteur et des chocs | [son.js](pasteques/son.js) |
| La lumière, l’herbe, le ciel | [nuances.js](pasteques/nuances.js) |
| La forme des étals et des fanions | [marche.mjs](fabrique/marche.mjs), puis `node fabrique/tracer.mjs` |

Une livraison tient sur une ligne : les pastèques chargées, les secondes avant la fermeture, combien en livrer, combien pour la deuxième étoile. La troisième étoile demande en plus de finir avec un cinquième du temps devant soi.

Pour travailler sur le jeu, prends une copie neuve du dépôt, puis depuis `jeux/pasteques` :

```sh
node extraire.mjs
python3 -m http.server 8023 --bind 127.0.0.1 --directory pasteques
```

Ouvre ensuite `http://127.0.0.1:8023/pasteques.html`. Pour changer le moteur, il faut aussi GNU Make et Emscripten :

```sh
git clone --depth 1 --branch v5.7.0 https://github.com/jrouwe/JoltPhysics ../convoi/moteur-web/JoltPhysics
git -C ../convoi/moteur-web/JoltPhysics apply ../jolt.patch
make -C moteur-web -j4
```

[Origine des formes et du code](ORIGINES.md)
