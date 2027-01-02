# Le convoi

![Un camion militaire roule sur un chemin de terre au pied d’une falaise](convoi/couverture.jpg)

Tu es en haut d’une colline. Un camion de soldats arrive sur la route, en contrebas. Arrête-le, puis mets ses quatre hommes hors de combat avant que les renforts n’arrivent.

Un fusil à lunette, quatre autres armes, et dix minutes au plus. « Le grand convoi » réunit une jeep, deux camions et dix soldats.

Depuis la racine du dépôt, avec Node.js 20 ou plus récent, lance `node jeux/convoi/jouer.mjs`. La première fois, le jeu télécharge ses ressources, environ 40 Mo, et vérifie leur empreinte. Après, il se joue sans connexion.

| Touche | Effet |
| --- | --- |
| Souris ou pavé tactile | Regarder |
| ZQSD ou WASD | Te déplacer |
| V, ou clic droit maintenu | Viser |
| Clic ou E | Tirer |
| Molette, + ou − | Grossir dans la lunette |
| Flèches | Corriger la hauteur et le vent dans la lunette |
| B | Jumelles |
| Maj | Courir ; dans la lunette, retenir ton souffle |
| Espace, C, X | Sauter, t’accroupir, te coucher |
| R, H | Recharger, te soigner |
| 1 à 5 | Choisir une arme |
| Échap | Pause, volume, sortie |

Ajoute `?lang=en` à l’adresse pour jouer en anglais.

## Comment c’est fait

Rien n’est joué d’avance. Le camion est fait de 1 346 pièces qui se percent, se plient et se détachent ; une balle dans le moteur, une roue ou le chauffeur n’a pas le même effet. La balle tombe et dérive avec le vent. Les soldats voient, entendent, doutent et se parlent ; ils ne savent pas où tu es tant qu’ils ne l’ont pas compris. La partie se calcule dans un fil à part, et la carte graphique peint la vallée, l’herbe brin à brin et la fumée.

| Pour changer | Ouvre |
| --- | --- |
| Le nombre de soldats, l’allure, la difficulté | [convoi.json](convoi/episode/convoi.json) |
| Les armes et la façon de se déplacer | [joueur.json](convoi/episode/joueur.json) |
| Ce que voient et décident les soldats | [Cerveau.cpp](moteur-web/episode/Cerveau.cpp) |
| Les règles de la partie | [Mission.cpp](moteur-web/episode/Mission.cpp) |
| La lumière, l’herbe, le ciel, la fumée | [nuances.js](convoi/nuances.js) |
| Les textes | [textes.js](convoi/textes.js), [commandes.js](convoi/commandes.js) |
| Les balles, la casse, le feu | [noyau](moteur-web/noyau/) |

Pour travailler sur le jeu, prends une copie neuve du dépôt, puis depuis `jeux/convoi` :

```sh
node extraire.mjs
git clone --depth 1 --branch v5.7.0 https://github.com/jrouwe/JoltPhysics moteur-web/JoltPhysics
git -C moteur-web/JoltPhysics apply ../jolt.patch
make -C moteur-web -j4
python3 -m http.server 8022 --bind 127.0.0.1 --directory convoi
```

La retouche de Jolt évite une boucle sans fin sur une enveloppe repliée. La compilation demande GNU Make et Emscripten. Ouvre ensuite `http://127.0.0.1:8022/convoi.html`.

[Origine des formes, des mouvements et du code](ORIGINES.md)
