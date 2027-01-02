# Écrire un jeu de Ricochet

Dans ce dossier, le jeu et le lecteur sont séparés. Le fichier du jeu contient un
programme numérique et son état initial. Choisis un exemple qui ressemble à ton idée.
Dans `piste.ricochet`, la position de la voiture commande la caméra en perspective.
Dans `cible.ricochet`, la position d’un disque et l’instant du clic donnent le score.

Si tu veux [publier ton jeu](publier.md), pars du format 2 comme ces deux exemples.
Le format 3, les pages HTML et les jeux à deux restent jouables en local.

Avec Node.js 20 ou plus, lance ces commandes depuis le dossier qui contient `programmes`.

```sh
node programmes/lire.mjs programmes/exemples/piste.ricochet
node programmes/essayer.mjs programmes/exemples/piste.ricochet
node programmes/lire.mjs programmes/exemples/piste.ricochet essai.html
node --test programmes/*.test.mjs
```

Ouvre le fichier HTML pour jouer. Essaie Espace ou un clic au pavé tactile.
R recommence. Échap affiche les commandes, la reprise et la sortie.
Le son est coupé au départ. Chaque jeu garde son propre état en mémoire.

## Ce que le programme peut décrire

Le format 2 contient les champs de l’exemple. Une variable est un nombre.
Les variables persistent d’une image à l’autre. Les expressions sont des nombres,
des noms de variables ou des tableaux qui commencent par une opération.
Les opérations arithmétiques sont `+`, `-`, `*`, `/`, `%`, `min`, `max`, `sin`,
`cos`, `abs`, `racine` et `entier`. Les comparaisons `<`, `>`, `=`, `et`, `ou`
renvoient 0 ou 1. `["choix", condition, oui, non]` sélectionne une valeur.
Les angles sont en radians, sauf le champ de vision qui est en degrés.

| Instruction | Paramètres dans l’ordre |
|---|---|
| poser | Nom de variable, expression |
| si | Condition, instructions quand elle est vraie, instructions facultatives sinon |
| repeter | Nombre entier de 1 à 128, instructions |
| fond | Couleur RVB entière entre 0 et 16777215 |
| camera | Position x y z, cible x y z, champ vertical |
| bloc | Centre x y z, largeur, hauteur, profondeur, couleur, rotation autour de Y |
| balle | Centre x y z, rayon, couleur |
| rectangle | Centre x y, largeur, hauteur, couleur |
| disque | Centre x y, rayon, couleur |
| score | Nombre à afficher |
| resultat | 1 pour gagner, −1 pour perdre |
| son | Fréquence en hertz et durée en secondes pour un effet bref |

Les entrées en lecture seule sont `temps` et `dt` en secondes, `gauche`, `droite`,
`haut`, `bas`, `action` (espace ou clic), `clic`, `px` et `py` (pointeur dans
une surface de 960 par 540). L’axe Y monte en 3D et descend en 2D.
En 2D, le format 2 dessine des rectangles droits et des disques. Pour une
étoile, répète des disques de plus en plus petits le long de cinq branches.

```json
["repeter", 5, [
  ["poser", "a", ["+", "a", 1.2566]], ["poser", "k", 0],
  ["repeter", 6, [
    ["disque", ["+", 480, ["*", ["*", "k", 7], ["cos", "a"]]],
               ["+", 270, ["*", ["*", "k", 7], ["sin", "a"]]],
               ["-", 14, ["*", "k", 2]], 16765286],
    ["poser", "k", ["+", "k", 1]]]]]]
```

Déclare `a` à -0.3142 pour une pointe en haut et `k` à 0. Garde la caméra hors des volumes. Le dessin par faces peut se tromper pour
les intersections complexes.

## Jeux à deux, dialogues et virages

Le format 3 conserve les mêmes budgets. Pars du format 2, remplace le numéro
par 3 et ajoute `"joueurs": 1` ou `"joueurs": 2`. Pour deux joueurs, ajoute
aussi `"action2": "servir"` en adaptant le verbe au jeu.

- Le lecteur indique les directions lues par le programme. En solo, les
  flèches doublent les positions ZQSD sur AZERTY et WASD sur QWERTY.
- En duo, ZQSD ou WASD, Espace et le clic restent au premier joueur. Les flèches
  commandent `gauche2`, `droite2`, `haut2` et `bas2`. Entrée donne `action2`.
  Les touches sont indépendantes. Pour jouer au pavé tactile, utilise aussi
  `clic` et la position `px` pour séparer les deux moitiés de l’écran.

| Exemple | À modifier |
|---|---|
| `exemples/averse-3.ricochet` | Les répliques des trois témoins, puis l’identité des propriétaires des parapluies. |
| `exemples/perles-jumelles-3.ricochet` | Le rythme des perles. Espace et Entrée changent la ligne des poissons. |
| `exemples/col-de-braise-3.ricochet` | Braque à gauche ou à droite pour prendre la corde. Haut accélère, bas freine. Un clic au milieu d’une bande dorée donne le meilleur élan. Au pavé tactile, tu peux aussi laisser la voiture suivre la route et cliquer pour déraper. |

Ajoute une ligne avec `["texte","Qui a vu le bus ?",60,264,24,1208168]`.
Les paramètres sont le texte fixe, le bord gauche, le centre vertical,
la taille de 12 à 64 et la couleur. Au plus 100 caractères par ligne et
24 lignes par image. Pour changer de dialogue, choisis une ligne avec `si`.
Le lecteur dessine le texte dans le canevas avec la police du système.

`["trait",x1,y1,x2,y2,épaisseur,couleur]` trace un segment arrondi et
`["triangle",x1,y1,x2,y2,x3,y3,couleur]` remplit un triangle.
Les expressions `["angle",dy,dx]` en radians, `["distance",dx,dy]` et
`["borne",vitesse,0,120]` aident à piloter une trajectoire.

## Limites du lecteur expérimental

Une partie ne reçoit que des entrées numériques. Le lecteur valide tout le
programme avant la première image. Une instruction inconnue, y compris dans
une branche inactive, interrompt le chargement. La limite est de 256 Kio par
fichier, 256 variables, 8 192 éléments de programme, 32 niveaux de profondeur,
30 000 opérations contrôlées et 512 commandes de dessin par image.
Aucun module externe, fichier ou accès système ne fait partie du langage.
Garde les programmes reçus au format .ricochet et crée toi-même le HTML
avec ton lecteur de confiance. La première minute reste à essayer en jouant.
