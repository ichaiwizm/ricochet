# L’atelier

![Une pastèque ouverte en deux sur une table, dans une clairière](atelier/couverture.jpg)

Une table dans une clairière, et six outils : ta main, un marteau, une lame, un pistolet, une allumette, de la dynamite. Coupe une pastèque, abats un mur, fais brûler une caisse. Dix défis, puis la table est à toi, avec treize objets à poser où tu veux.

Depuis la racine du dépôt, avec Node.js 20 ou plus récent, lance `node jeux/atelier/jouer.mjs`. La première fois, le jeu télécharge ses ressources, environ 30 Mo, et vérifie leur empreinte. Après, il se joue sans connexion.

| Touche | Effet |
| --- | --- |
| Clic, ou clic et glisser | Te servir de l’outil en main |
| 1 à 6 | Choisir un outil |
| Flèches, ou glisser avec le clic droit | Tourner autour de la table |
| Molette ou deux doigts, + ou − | Approcher ou reculer |
| Molette, avec un objet en main | Le pousser ou le ramener |
| R | Recommencer |
| T | Ralenti |
| N | Défi suivant |
| Échap | Pause, volume, sortie |

Ajoute `?lang=en` à l’adresse pour jouer en anglais.

## Comment c’est fait

Aucune casse n’est préparée. Chaque objet est fait de morceaux tenus par des liens, avec le poids et la solidité de sa matière : le choc décide où il cède. La lame tranche le maillage là où passe ton trait et peint l’intérieur. Le feu chauffe, roussit, puis mange le bois. Les sons se calculent à partir du choc et de la matière.

| Pour changer | Ouvre |
| --- | --- |
| Les défis, ce qui est posé, ce qui fait gagner | [epreuves.js](atelier/epreuves.js) |
| La force des outils | [ouvrier.js](atelier/ouvrier.js) |
| La façon de trancher un objet | [trancher.js](atelier/trancher.js) |
| La lumière, l’herbe, la clairière | [nuances.js](atelier/nuances.js) |
| Les textes | [textes.js](atelier/textes.js), [commandes.js](atelier/commandes.js) |
| Le lien entre la page et le moteur | [pont.cpp](moteur-web/pont.cpp) |
| Les chocs, la casse, le feu | [le moteur du Convoi](../convoi/moteur-web/noyau/), commun aux deux jeux |

Un défi tient sur une ligne : les objets et leur place, les outils permis, le nombre de gestes prévu, et la condition pour gagner.

Pour travailler sur le jeu, prends une copie neuve du dépôt, puis depuis `jeux/atelier` :

```sh
node extraire.mjs
git clone --depth 1 --branch v5.7.0 https://github.com/jrouwe/JoltPhysics ../convoi/moteur-web/JoltPhysics
git -C ../convoi/moteur-web/JoltPhysics apply ../jolt.patch
make -C moteur-web -j4
python3 -m http.server 8023 --bind 127.0.0.1 --directory atelier
```

La retouche de Jolt évite une boucle sans fin sur une enveloppe repliée. La compilation demande GNU Make et Emscripten. Ouvre ensuite `http://127.0.0.1:8023/atelier.html`.

[Origine des formes et du code](ORIGINES.md)
