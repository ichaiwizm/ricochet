# De l’idée au jeu en ligne

Réponds dans la langue de l’auteur. Reply in the author’s language.

## 1. Préparer

Vérifie `node --version`. Il faut Node.js 20 ou plus. Installe la
[version LTS officielle](https://nodejs.org/fr/download) si nécessaire.
Aucun autre paquet n’est requis. Lance les commandes depuis la racine du
dossier décompressé, celui qui contient le dossier programmes.

Lis [le guide du format](README.md) et l’exemple le plus proche,
`programmes/exemples/cible.ricochet` en 2D ou
`programmes/exemples/piste.ricochet` en 3D.

Pour des phrases à l’écran, des images, deux joueurs, plusieurs niveaux ou un
tracé, prends la structure complète et un exemple du tableau du guide.
`programmes/exemples/lanternes-du-quai-3.ricochet` réunit tables, sons, phrases
de fin, anglais, trajet et couverture, avec son robot à côté.
Ne parle pas à l’auteur de structure ni de numéro. Il crée un jeu et le publie.
Le fichier `.ricochet` est le seul à envoyer, la page HTML sert à essayer.

## 2. Créer

Demande dès maintenant le pseudonyme à afficher si l’auteur veut publier, sans
bloquer la création. Il va dans le champ `auteur` et se corrige jusqu’à l’envoi.

Écris un nouveau fichier `mon-jeu.ricochet` à la racine, sans toucher aux
exemples ni au lecteur. Donne-lui un titre et un identifiant distincts, un
geste simple, une victoire et un échec si l’idée s’y prête. Relie les
mouvements à `dt`. Tout doit se jouer au pavé tactile. Demande une règle
à l’auteur seulement si elle change vraiment le jeu.

Découvrir joue avant de publier. Avec la structure complète, procède dans
cet ordre. Le contrôle rejoue ce trajet, puis essaie seul quelques touches.

1. Termine le jeu sans `trajet` ni `couverture`. Une couverture mise d’avance
   fait refuser le fichier.
2. Enregistre un trajet qui traverse tout le jeu jusqu’à la victoire, avec un
   petit robot comme dans le guide. La commande écrit un nouveau fichier.
3. Ajoute la `couverture` dans ce nouveau fichier. C’est lui que tu envoies.

Si tu changes le jeu ensuite, enregistre de nouveau.

Avec la structure simple, il joue environ cinq secondes sans connaître les
règles. Il ne touche à rien pendant 0,2 seconde, appuie 0,2 seconde sur droite, haut,
bas puis gauche, puis brièvement sur Espace chaque seconde. Tiens-en compte
dès l’écriture si l’auteur veut publier.

- Montre alors ton jeu sous son meilleur jour pendant ces cinq secondes. La
  couverture vient de là. Un dessin ou une couleur qui n’apparaît que plus
  tard, comme une scène de victoire, ne bloque pas la publication.
- L’image change dès les premières commandes et la partie ne se termine pas
  avant.
- Le titre, le but, la commande et la description utilisent des mots
  courants, sans lien ni numéro de téléphone.
- Le titre tient en 64 caractères, le but et la commande en 100 chacun, le
  pseudonyme en 32 et la description en 240.
- Si le jeu suit le pointeur, écris-le dans le but.
- Garde chaque phrase lisible dans le programme. N’encode pas les lettres en
  dessins ni en pixels.
- En duo, teste que chaque personnage répond seul, puis que les deux
  réagissent au même instant.

## 3. Jouer et montrer

```sh
node programmes/lire.mjs mon-jeu.ricochet
node programmes/essayer.mjs mon-jeu.ricochet
node programmes/lire.mjs mon-jeu.ricochet apercu.html
```

`lire.mjs` essaie aussi chaque touche sur une partie neuve. Une erreur donne
l’endroit du programme, `programme[3][2][0]` par exemple, compté depuis 0. Les
deux commandes affichent le plus grand nombre de dessins et de calculs atteint. `essayer.mjs` joue
la partie du contrôle. Corrige ce qui suit « À corriger ». Ce qu’elle donne
« pour information » n’empêche pas la publication. Elle ne lit pas les textes
et ne regarde pas les images, Découvrir garde donc le dernier mot.

`apercu.html` doit être un nouveau fichier. Ouvre-le et joue jusqu’à la victoire,
puis jusqu’à l’échec. Essaie Échap, la reprise et R. Montre ensuite le jeu
à l’auteur. Sans navigateur, donne-lui le HTML et dis clairement que seul le
démarrage a été vérifié.

## 4. Publier avec l’accord de l’auteur

Une fois le jeu montré, propose de le publier. Pose une seule question qui
réunit ces trois points et attends une réponse explicite.

- Le pseudonyme inscrit dans le champ `auteur`. Pas de nom réel sans son
  accord. Les noms qui contiennent Ricochet sont réservés.
- Ses droits sur toutes les ressources du jeu.
- Le jeu, son fichier et ce nom seront publics après vérification.

Sans accord, laisse tout en local. Avec son accord, lance l’envoi une fois.

```sh
node programmes/publier.mjs --fr mon-jeu.ricochet "Une phrase qui dit quoi faire." --droits
```

Le premier numéro affiché est celui de reprise, le second celui de l’envoi.
Si la connexion coupe avant le second, refais la même commande en ajoutant
`--reprise` et le premier numéro. Le jeu ne partira pas deux fois. La commande
attend ensuite le résultat environ une minute et demie. Si le contrôle dure
plus longtemps, ne renvoie pas le jeu. Relis son état avec le numéro de l’envoi.

```sh
node programmes/publier.mjs --fr etat NUMERO
```

Un refus donne son motif. Corrige, rejoue, montre le changement et demande
l’accord avant un nouvel envoi. Un doute reste hors ligne jusqu’à l’examen.
Dis que le jeu est en ligne seulement quand la commande affiche son lien.

## 5. Remettre

Donne à l’auteur le lien pour jouer, le numéro de l’envoi et ces deux gestes.

- Mettre à jour. Garder l’identifiant et le pseudonyme, augmenter la version,
  puis refaire l’envoi.
- Retirer. `node programmes/publier.mjs --fr retirer NUMERO --confirmer`

Sa clé privée est dans `.ricochet/ricochet-cle-privee.txt`, dans son dossier
personnel. Dis-lui de la sauvegarder, sans elle il ne pourra plus modifier son
jeu. Ne l’ouvre pas, ne l’affiche pas, ne la copie ni dans la conversation ni
dans le dossier du jeu.

Le détail est dans [le guide de publication](publier.md), ou
[en anglais](publier.en.md) avec l’option `--en`.
