# Chut

Ton grand-père est mort il y a trois semaines. Cette nuit, sa maison t’a appelé. Entre, comprends, et ressors. Ce qui marche là-dedans ne voit rien, mais entend tout : tes pas, les portes que tu pousses, et la manivelle de ta lampe. Pour voir, il faut faire du bruit.

Un jeu d’horreur d’une demi-heure, à jouer au casque.

Depuis la racine du dépôt, avec Node.js 20 ou plus récent, lance `node jeux/chut/jouer.mjs`. La première fois, le jeu télécharge ses ressources et vérifie leur empreinte. Après, il se joue sans connexion.

| Touche | Effet |
| --- | --- |
| ZQSD, WASD ou flèches | Marcher |
| Souris ou pavé tactile | Regarder |
| F ou clic, maintenu | Tourner la manivelle de la lampe |
| E ou Entrée | Ouvrir, prendre, lire |
| Espace, maintenu | Retenir ton souffle |
| C, Maj | T’accroupir, courir |
| H | Où tu en es |
| Échap | Pause, intensité, volume, sortie |

La partie se garde seule. Ajoute `?lang=en` à l’adresse pour jouer en anglais.

## Comment c’est fait

Aucune image n’est peinte d’avance. Chaque trait de la gravure est posé par la carte graphique selon la matière et la lumière, et le noir est vraiment noir. Aucun son n’est enregistré : pas, portes, pendules et voix sont calculés pendant la partie, puis placés autour de ta tête. Celle qui marche suit ce qu’elle entend, à travers les murs et les portes ouvertes.

| Pour changer | Ouvre |
| --- | --- |
| L’histoire, les objets, ce qui arrive et quand | [recit.json](chut/maison/recit.json), avec [son guide](moteur-web/traque/RECIT.md) |
| Le plan, les portes, les lampes | [lieu.json](chut/maison/lieu.json) |
| Les textes anglais et les aides | [textes.js](chut/textes.js) |
| L’ouïe et la façon de chercher | [Rodeur.cpp](moteur-web/traque/Rodeur.cpp) |
| Le trait, la lampe, la brume | [dessin.glsl](moteur-web/ombres/dessin.glsl) |
| Les sons | [son](moteur-web/son/) |
| Les murs, les meubles, les mains, la chemise | [fabrication](fabrication/) |

Pour travailler sur le jeu, prends une copie neuve du dépôt, puis depuis `jeux/chut` :

```sh
node extraire.mjs
make -C moteur-web -j4
python3 sources/nuanceurs.py
python3 -m http.server 8022 --bind 127.0.0.1 --directory chut
```

La compilation demande GNU Make et Emscripten. Ouvre ensuite `http://127.0.0.1:8022/chut.html`. `python3 sources/empaqueter.py` refait le lot de ressources.

[Origine des formes, des sons et du code](ORIGINES.md)
