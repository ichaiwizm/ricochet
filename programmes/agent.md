# De l’idée au jeu en ligne

Réponds dans la langue de l’auteur. Reply in the author’s language.

## 1. Préparer

Vérifie `node --version`. Il faut Node.js 20 ou plus. Installe la
[version LTS officielle](https://nodejs.org/fr/download) si nécessaire.
Aucun autre paquet n’est requis. Lance les commandes depuis la racine du
dossier décompressé, celui qui contient le dossier programmes.

Lis [le guide du format](README.md) et l’exemple le plus proche,
`exemples/cible.ricochet` en 2D ou `exemples/piste.ricochet` en 3D.

Le format 2 est le seul publiable aujourd’hui. Si l’idée demande des phrases
à l’écran ou deux joueurs, dis-le avant de commencer. L’auteur choisit entre
une version au format 2 à publier et une version au format 3 à garder en local.

## 2. Créer

Écris un nouveau fichier `mon-jeu.ricochet` à la racine, sans toucher aux
exemples ni au lecteur. Donne-lui un titre et un identifiant distincts, un
geste simple, une victoire et un échec si l’idée s’y prête. Relie les
mouvements à `dt`. Tout doit se jouer au pavé tactile. Demande une règle
à l’auteur seulement si elle change vraiment le jeu.

Le contrôle de Découvrir joue environ cinq secondes, sans connaître les règles.
Il ne touche à rien pendant 0,2 seconde, appuie 0,2 seconde sur droite, haut,
bas puis gauche, puis brièvement sur Espace chaque seconde. Tiens-en compte
dès l’écriture si l’auteur veut publier.

- Chaque instruction de dessin du fichier doit servir au moins deux fois
  pendant ces cinq secondes. Une scène de victoire dessinée à part est donc
  refusée. Réutilise les mêmes instructions et change leurs positions ou
  leurs couleurs avec des variables.
- Même règle pour `choix`, où qu’il soit. Ses deux résultats doivent sortir
  chacun au moins deux fois. Pour un événement rare comme un panier marqué ou
  une victoire, n’écris pas `["choix", ["=","etat",4], ROUGE, BLEU]`. Donne sa
  valeur à une variable avec `["si", ["=","etat",4], [["poser","teinte",ROUGE]]]`,
  puis dessine avec `teinte`.
- L’image change dès les premières commandes et la partie ne se termine pas
  avant.
- Le titre, le but, la commande et la description utilisent des mots
  courants, sans lien ni numéro de téléphone.
- Le titre tient en 64 caractères, le but et la commande en 100 chacun, le
  pseudonyme en 32 et la description en 240.
- Si le jeu suit le pointeur, écris-le dans le but.

## 3. Jouer et montrer

```sh
node programmes/lire.mjs mon-jeu.ricochet
node programmes/essayer.mjs mon-jeu.ricochet
node programmes/lire.mjs mon-jeu.ricochet apercu.html
```

`essayer.mjs` joue la partie du contrôle et nomme les dessins et les choix
qu’elle ne montre pas assez. Un jeu gagné à la main peut quand même y échouer.
Corrige jusqu’à ce qu’elle ne signale plus rien, et relance-la après chaque
changement. Elle ne lit pas les textes et ne regarde pas les images, Découvrir
garde donc le dernier mot.

`apercu.html` doit être un nouveau fichier. Ouvre-le et joue jusqu’à la victoire,
puis jusqu’à l’échec. Essaie Échap, la reprise et R. Montre ensuite le jeu
à l’auteur. Sans navigateur, donne-lui le HTML et dis clairement que seul le
démarrage a été vérifié.

## 4. Publier avec l’accord de l’auteur

Une fois le jeu montré, propose de le publier. Pose une seule question qui
réunit ces trois points et attends une réponse explicite.

- Le pseudonyme, qui va dans le champ `auteur`. Pas de nom réel sans son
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

## Jeux à garder en local

Pour des dialogues, deux joueurs ou un tracé, pars du format 3 et choisis
un exemple dans le tableau du guide. Garde chaque phrase lisible dans le
programme. N’encode pas les lettres en dessins. En duo, teste que chaque
personnage répond seul, puis que les deux réagissent au même instant.
