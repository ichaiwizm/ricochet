# Écrire un jeu de Ricochet

Dans ce dossier, le jeu et le lecteur sont séparés. Le fichier du jeu contient un
programme numérique et son état initial. Commence par lire les deux exemples.
Dans `piste.ricochet`, la position de la voiture commande la caméra en perspective.
Dans `cible.ricochet`, la position d’un disque et l’instant du clic donnent le score.

Avec Node.js 20 ou plus, dans ce dossier, lance ces commandes.

```sh
node lire.mjs exemples/piste.ricochet
node lire.mjs exemples/piste.ricochet essai.html
node --test essais.test.mjs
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
Garde la caméra hors des volumes. Le dessin par faces peut se tromper pour
les intersections complexes.

## Limites du lecteur expérimental

Une partie ne reçoit que des entrées numériques. Le lecteur valide tout le
programme avant la première image. Une instruction inconnue, y compris dans
une branche inactive, interrompt le chargement. La limite est de 256 Kio par
fichier, 256 variables, 8 192 éléments de programme, 32 niveaux de profondeur,
30 000 opérations contrôlées et 512 commandes de dessin par image.
Aucun module externe, fichier ou accès système ne fait partie du langage.
Garde les programmes reçus au format .ricochet et crée toi-même le HTML
avec ton lecteur de confiance. La première minute reste à essayer en jouant.
