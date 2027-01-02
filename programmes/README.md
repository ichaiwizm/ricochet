# Écrire un jeu de Ricochet

[English](README.en.md)

Dans ce dossier, le jeu et le lecteur sont séparés. Le fichier du jeu contient un
programme numérique et son état initial. Choisis un exemple qui ressemble à ton idée.
Dans `piste.ricochet`, la position de la voiture commande la caméra en perspective.
Dans `cible.ricochet`, la position d’un disque et l’instant du clic donnent le score.

Ces deux exemples suffisent pour un jeu d’adresse simple. Pour des phrases à l’écran,
des images, deux joueurs ou une partie longue, prends un exemple de
[la structure complète](#images-dialogues-et-jeux-à-deux). Les deux se
[publient](publier.md) de la même façon, avec le fichier `.ricochet`.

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

Le fichier contient les champs de l’exemple. Une variable est un nombre.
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
| bloc | Centre x y z, largeur, hauteur, profondeur, couleur, rotation autour de Y, 0 pour un bloc droit |
| balle | Centre x y z, rayon, couleur |
| rectangle | Centre x y, largeur, hauteur, couleur |
| disque | Centre x y, rayon, couleur |
| score | Nombre à afficher |
| resultat | 1 pour gagner, −1 pour perdre |
| son | Fréquence en hertz et durée en secondes pour un effet bref |

Les entrées en lecture seule sont `temps` et `dt` en secondes, `gauche`, `droite`,
`haut`, `bas`, `action` (espace ou clic), `clic`, `px` et `py` (pointeur dans
une surface de 960 par 540). L’axe Y monte en 3D et descend en 2D.
En 2D, la structure simple dessine des rectangles droits et des disques. Pour une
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

Déclare `a` à -0.3142 pour une pointe en haut et `k` à 0.

Quelques points utiles avant d’écrire.

- Tous les paramètres d’un tableau sont obligatoires, sauf ceux dits facultatifs.
- Écris `action` comme un verbe à l’infinitif, par exemple « freiner », car le
  lecteur le place après la touche : « Espace ou clic » puis ton verbe.
- `clic` vaut 1 pendant une seule image, et `action` aussi quand elle vient du
  clic. Pour un effet qui dure, range `temps` dans une variable à ce moment-là et
  compare ensuite. Pour un geste à maintenir au pavé tactile, lis `appui`, qui
  existe avec `"format": 3`, ou fais commencer le geste par un clic et finir par un autre.
- Le lecteur annonce les flèches et les lettres dès que ton programme lit
  `gauche`, `droite`, `haut` ou `bas`, sans savoir à quoi elles servent. Dis-le
  dans `but`, ou ne les lis pas si elles ne servent à rien.
- Un nombre au hasard se tire avec une suite, par exemple
  `["poser","h",["%",["+",["*","h",137],53],1009]]` donne un entier de 0 à 1008.
  Ajoute `["entier",["*","temps",60]]` au premier geste du joueur pour que deux
  parties diffèrent.
- Les volumes 3D d’un même groupe se cachent correctement entre eux. Un dessin 2D
  ou une nouvelle `camera` termine le groupe, et ce qui suit se dessine par-dessus.
  Au-delà de 240 faces visibles dans un groupe, leur ordre devient approximatif.
  Répète alors la même `camera` entre deux parties du décor, la plus lointaine d’abord.
- Garde la caméra hors des volumes. Le dessin par faces peut se tromper pour
  les intersections complexes.

## Images, dialogues et jeux à deux

Pour la structure complète, écris `"format": 3` et ajoute `"joueurs": 1` ou
`"joueurs": 2`. Pour deux joueurs, ajoute aussi `"action2": "servir"` en
adaptant le verbe au jeu. Tout ce qui précède reste valable.

- Le lecteur indique les directions lues par le programme. En solo, les
  flèches doublent les positions ZQSD sur AZERTY et WASD sur QWERTY.
- En duo, ZQSD ou WASD, Espace et le clic restent au premier joueur. Les flèches
  commandent `gauche2`, `droite2`, `haut2` et `bas2`. Entrée donne `action2`.
  Les touches sont indépendantes. Pour jouer au pavé tactile, utilise aussi
  `clic` et la position `px` pour séparer les deux moitiés de l’écran.

| Exemple | À modifier |
|---|---|
| `programmes/exemples/lanternes-du-quai-3.ricochet` | La place et la vitesse de chaque lanterne dans les tables. C’est l’exemple complet, avec ses sons, ses phrases de fin, son anglais, son trajet, sa couverture et son robot. |
| `programmes/exemples/averse-3.ricochet` | Les répliques des trois témoins, puis l’identité des propriétaires des parapluies. |
| `programmes/exemples/perles-jumelles-3.ricochet` | Le rythme des perles. Espace et Entrée changent la ligne des poissons. |
| `programmes/exemples/col-de-braise-3.ricochet` | Braque à gauche ou à droite pour prendre la corde. Haut accélère, bas freine. Un clic au milieu d’une bande dorée donne le meilleur élan. Au pavé tactile, tu peux aussi laisser la voiture suivre la route et cliquer pour déraper. |

Ajoute une ligne avec `["texte","Qui a vu le bus ?",60,264,24,1208168]`.
Les paramètres sont le texte fixe, le bord gauche, le centre vertical,
la taille de 12 à 64 et la couleur. Au plus 100 caractères par ligne et
24 lignes par image. Pour changer de dialogue, choisis une ligne avec `si`.
Le lecteur dessine le texte dans le canevas avec la police du système.

`["trait",x1,y1,x2,y2,épaisseur,couleur]` trace un segment arrondi et
`["triangle",x1,y1,x2,y2,x3,y3,couleur]` remplit un triangle.
Les expressions `["angle",dy,dx]` en radians, `["distance",dx,dy]` et
`["borne",vitesse,0,120]` aident à piloter une trajectoire.

Les ajouts suivants sont facultatifs.

| Instruction ou expression | Paramètres dans l’ordre |
|---|---|
| texte | Phrase fixe, x, y, taille, couleur, puis 0 à gauche, 1 au centre ou 2 à droite de x |
| nombre | Valeur, x, y, taille, couleur, même alignement facultatif. Cinq chiffres au plus |
| image | Nom, numéro de la vue, centre x y, largeur, hauteur, rotation facultative. Une taille négative la retourne |
| jouer | Nom du son, volume de 0 à 1 |
| ecrire | Nom de la table, rang, valeur |
| `["lire", "carte", rang]` | Nombre rangé dans la table, 0 hors de la table |

`appui` vaut 1 tant que le bouton est tenu et `clic` seulement au moment du
clic. `graine` est un nombre de 0 à 1, tiré une fois au début de chaque partie.

### Champs facultatifs du fichier

- `images` contient des dessins en pixels. Chacun donne `largeur`, `hauteur`,
  une `palette` de 64 couleurs au plus et ses `vues`. Une vue est une seule
  suite de caractères, un par pixel, ligne après ligne. Le point est transparent,
  puis `0` à `9`, `a` à `z`, `A` à `Z`, `-` et `_` désignent les couleurs.
- `sons` contient des bruitages. `onde` est `douce`, `ronde`, `carree`, `vive` ou
  `souffle`. Chaque note donne le début, la durée, la hauteur de départ,
  la hauteur d’arrivée et le volume.
- `tables` contient des listes de nombres, par exemple le plan de chaque niveau.
- `fin` donne les phrases `gagne`, `perdu` et `gagne2` de l’écran de fin.
- `langue` est celle du jeu, `fr` par défaut. `langues` traduit ses phrases dans
  l’autre langue. Une phrase sans traduction garde sa langue d’origine.
- `trajet` est une partie enregistrée, que Découvrir rejoue pour voir ton jeu.
  `couverture` choisit l’instant de ce trajet qui sert d’image, compté en pas de
  1/60 de seconde depuis 0.

```json
"images": { "clef": { "largeur": 4, "hauteur": 2,
                      "palette": [16765286, 8018470],
                      "vues": ["00110.1."] } }
```

### Enregistrer un trajet

Écris à côté du jeu un petit robot qui le joue, puis lance la commande. Elle
crée un nouveau fichier avec le trajet à l’intérieur. Le robot reste chez toi.
Celui de l’exemple complet est `programmes/exemples/lanternes-du-quai.robot.mjs`.

```js
export default (pas, valeurs) =>
  pas > 3600 ? null : valeurs.get("x") < 480 ? "droite" : "action";
```

```sh
node programmes/essayer.mjs mon-jeu.ricochet robot.mjs avec-trajet.ricochet
```

Le robot peut aussi renvoyer `{ touches: "clic", px: 480, py: 270 }`. Fais-le
passer par chaque niveau et aller jusqu’à la victoire, en trois minutes au plus.

`valeurs.get` lit les variables du jeu, pas ses tables. Si le robot a besoin
d’un nombre rangé dans une table, range-le d’abord dans une variable, comme
`["poser", "lx", ["lire", "places", "rang"]]` dans l’exemple complet.

Ajoute la couverture après l’enregistrement, dans le nouveau fichier. Écris par
exemple `"couverture": 600` pour l’image de la dixième seconde. Sans trajet dans
le même fichier, elle fait refuser le jeu. Si tu changes le jeu, enregistre de
nouveau avant de l’envoyer.

## Limites du lecteur expérimental

Une partie ne reçoit que des entrées numériques. Le lecteur valide tout le
programme avant la première image. Une instruction inconnue, y compris dans
une branche inactive, interrompt le chargement. La limite est de 256 Kio par
fichier, 256 variables, 8 192 éléments de programme, 32 niveaux de profondeur,
30 000 opérations contrôlées et 512 commandes de dessin par image.
La structure complète accepte en plus 64 images de 256 pixels de côté au plus,
96 vues et 262 144 pixels en tout, l’équivalent de 24 images plein cadre dessinées par pas, 32 sons de 64 notes et 8 192 nombres dans 32 tables.
Aucun module externe, fichier ou accès système ne fait partie du langage.
Garde les programmes reçus au format .ricochet et crée toi-même le HTML
avec ton lecteur de confiance. La première minute reste à essayer en jouant.
