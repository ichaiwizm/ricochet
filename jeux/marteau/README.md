# Le marteau

Un établi, un marteau, six commandes dans le carnet du menuisier. Enfonce un clou à ras, plantes-en un neuf, arrache-le à la griffe, aplatis la boîte, casse la brique, puis le bocal. Moins tu donnes de coups, plus tu as d’étoiles. Ensuite l’établi est à toi.

Depuis la racine du dépôt, avec Node.js 20 ou plus récent, lance `node jeux/marteau/jouer.mjs`. La première fois, le jeu télécharge ses ressources (environ 50 Mo) et vérifie leur empreinte. Après, il se joue sans connexion.

| Geste | Effet |
| --- | --- |
| Clic ou Entrée | Prendre ce que tu vises |
| Maintenir, puis relâcher | Lever l’outil, puis frapper |
| F | Retourner le marteau, face ou griffe |
| Espace | Lâcher |
| Q | Reposer l’outil à sa place |
| Glisser dans le vide, ou flèches | Tourner autour de l’établi |
| Molette, pincement, + et − | Rapprocher ou éloigner |
| R, M, Échap | Tout remettre en place, couper le son, pause et sortie |

Les lettres sont les mêmes en AZERTY et en QWERTY. Ajoute `?lang=en` à l’adresse pour jouer en anglais.

## Comment c’est fait

Rien n’est joué d’avance. Le clou s’enfonce selon l’énergie du coup et la dureté du pin, il se tord s’il est frappé de travers, le bois garde la marque, le fer-blanc plie, la brique et le verre se découpent là où ils cèdent. Cette simulation est écrite en C++ dans [moteur-web](moteur-web/) avec Jolt Physics, et tourne en WebAssembly à côté de l’image. Le son naît des mêmes chocs.

| Pour changer | Ouvre |
| --- | --- |
| Les commandes du carnet et leurs étoiles | [carnet.js](marteau/carnet.js) |
| Les gestes, les aides, la boucle | [main.js](marteau/main.js) |
| La lumière de la fenêtre et les marques dans le bois | [ombres.js](marteau/ombres.js) |
| La profondeur de champ et la couleur | [tirage.js](marteau/tirage.js) |
| Les lois du bois, du verre, de la brique et de la tôle | [noyau/etabli](moteur-web/noyau/etabli/) |
| Le son | [son/etabli](moteur-web/son/etabli/) |

Pour travailler sur le jeu, prends une copie neuve du dépôt, puis depuis `jeux/marteau` :

```sh
node extraire.mjs
git clone --depth 1 --branch v5.7.0 https://github.com/jrouwe/JoltPhysics moteur-web/JoltPhysics
git -C moteur-web/JoltPhysics apply ../jolt.patch
make -C moteur-web -j4
python3 -m http.server 8021 --bind 127.0.0.1 --directory marteau
```

La retouche de Jolt évite une boucle sans fin sur une enveloppe repliée. La compilation demande GNU Make et Emscripten. Ouvre ensuite `http://127.0.0.1:8021/marteau.html`. `python3 sources/empaqueter.py` refait le lot de ressources.

[Origine des formes, des images et des sons](ORIGINES.md)
