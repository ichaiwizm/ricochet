# Le langage `recit`, version 1

Un récit est un fichier JSON lu par la mécanique `ecouter-et-fuir`. Il dit quoi, quand et dans quel ordre. Il n'ajoute aucune règle et n'exécute aucun code. `Traque::charger` le valide entièrement avant de commencer et refuse avec une phrase. Tout mot inconnu est refusé : une faute de frappe se voit tout de suite.

Unités du fichier : mètres, degrés, secondes. Les identifiants de pièces, portes, places, mobiles, lampes et rondes sont ceux de `lieu.json`.

Vérifier un récit : `traque/essais/verifier.sh <lieu.json> <recit.json>` (sans la grille du sol, deux pièces qui se touchent sans porte sont supposées ouvertes l'une sur l'autre).

## Le fichier

```json
{
  "langage": "recit", "version": 1, "titre": "…",
  "roles":  { "sortie": "porte-nord" },
  "depart": "place-ou-l-on-commence",
  "debut":  "premiere-etape",
  "etat":   { "lampe": false, "courant": 0, "moment": "calme",
              "verrous": ["porte-nord"], "portes": { "porte-sud": 0.3 }, "caches": ["cle"] },
  "cles":   { "porte-nord": "cle" },
  "objets": [ { "id": "cle", "mobile": "cle", "verbe": "Prendre" } ],
  "textes": { "mot-1": { "genre": "note", "contenu": "…" } },
  "gestes": [ … ], "etapes": [ … ], "regles": [ … ], "reveils": [ … ]
}
```

Obligatoires : `langage`, `version`, `debut`, `etapes`. Le reste est facultatif.

- **commentaire** : permis dans tout objet, ignoré.
- **roles** : un nom de rôle vers un identifiant du lieu. Partout ailleurs, `"@sortie"` vaut cet identifiant. C'est la seule liste à changer pour jouer le même récit ailleurs. Un objet du récit ne s'appelle pas par `@`.
- **depart** : une place. Absent : le `depart` de `lieu.json`.
- **etat** : ce qui est vrai au début. `lampe` : tient-on la lampe à manivelle, vrai ou faux ; ou `{"mobile":"id","tenue":false}` si elle existe aussi comme objet du lieu : elle s'y voit posée, et disparaît dès qu'on la tient. Sans lampe tenue, tourner la manivelle ne fait rien. `courant` : lampes du lieu, 0 à 1. `verrous` : portes fermées à clé. `portes` : ouverture de départ, 0 fermée à 1 grande ouverte ; une porte absente est fermée. `caches` : mobiles invisibles.
- **cles** : porte vers objet. Avec l'objet en main, agir sur la porte verrouillée la déverrouille. Sans lui, la poignée résiste et s'entend.
- **objets** : ce qui se ramasse. `mobile` : ce qu'on voit et qu'on prend, là où il est. `verbe` : « Prendre » par défaut. `si` : condition pour pouvoir le prendre. `actes` : joués quand il est pris. Plusieurs objets peuvent être portés ; le dernier pris est celui qu'on voit dans la main.
- **textes** : `genre` parmi `note`, `pensee`, `telephone`, `titre`. `duree` facultative, sinon 3 s plus 1 s par 14 lettres. La touche « passer » l'enlève. Un texte compte comme lu dès qu'il s'affiche.

### Geste : une chose qu'on peut faire à un endroit
```json
{ "id": "remonter", "place": "horloge", "verbe": "Remonter", "si": {…}, "duree": 6,
  "bruit": { "recette": "remontoir", "portee": 4 }, "actes": [ … ], "refus": [ … ], "fois": 1 }
```
- `place` : une place, un mobile ou une porte. Le verbe est proposé quand on est tout près (le `rayon` de la place, 1,3 m au plus court) et qu'on la regarde.
- Un mobile caché n'est jamais proposé. Entre un geste et une porte voisins, c'est ce qu'on regarde le mieux qui est proposé.
- `si` faux : rien n'est proposé, sauf si `refus` existe ; alors le verbe est proposé et agir joue `refus`.
- `duree` : on reste sur place, sans tenir la touche. Bouger l'interrompt, rien n'est perdu ni gagné. `bruit` dure pendant ce temps.
- `fois` : 1 par défaut, 0 sans limite.

### Étape : où en est l'histoire
```json
{ "id": "chercher", "entree": [ actes ], "quand": [ { "si": {…}, "actes": [ … ], "vers": "suivante" } ] }
```
Une seule étape à la fois. Les `quand` se lisent dans l'ordre ; le premier vrai qui a `vers` change d'étape. Sans `vers`, il joue ses actes une fois par passage dans l'étape.

### Règle : ce qui peut arriver pendant plusieurs étapes
```json
{ "id": "chaise", "pendant": ["chercher"], "si": {…}, "actes": [ … ], "fois": 1, "repos": 30 }
```
`pendant` absent : tout le temps. `fois` : 1 par défaut, 0 sans limite. `repos` : secondes au moins entre deux fois.

### Réveils : ce qui a changé après avoir été saisi
`"reveils": [ [actes], [actes] ]`. Première saisie : première liste, et ainsi de suite ; ensuite plus rien ne change. Joués pendant le noir : un mobile y bouge sans attendre.

## Conditions
Un objet avec **un seul mot principal** et ses précisions. Là où une liste est permise : `dans` et `rodeur.dans` veulent l'un d'eux, les autres les veulent tous.

| Condition | Vraie quand |
|---|---|
| `{"tous":[…]}` `{"un":[…]}` `{"non":{…}}` | toutes, au moins une, le contraire |
| `{"dans":"piece"}` ou liste | on est dans la pièce |
| `{"pres":"id","distance":1.5}` | on est à moins de cette distance d'une place, d'un mobile ou d'une porte (2 m par défaut) |
| `{"lu":"texte"}` ou liste | le texte s'est affiché. Avec `"au_moins":3` : trois de la liste |
| `{"tient":"objet"}` ou liste | on porte l'objet maintenant |
| `{"agi":"geste"}` ou liste | le geste a été accompli, ou l'objet a été pris (id de l'objet). `"au_moins":n` permis |
| `{"regarde":"id","distance":6,"depuis":0.5}` | on la regarde, éclairée, sans mur entre les deux, depuis ce temps. `"dans_le_noir":true` : même sans lumière |
| `{"a_vu":"id"}` | on l'a regardée au moins une demi-seconde, une fois |
| `{"quitte_des_yeux":"id","depuis":2}` | on l'a vue, et elle est hors du champ depuis ce temps |
| `{"hors_champ":"id","depuis":2}` | elle n'est pas dans le champ, vue avant ou non |
| `{"temps":20}` | secondes passées dans l'étape |
| `{"depuis":"id","temps":5}` | secondes depuis un geste accompli, un objet pris, un texte lu, une règle jouée, une étape commencée ou une marque posée. Sans `temps` : c'est arrivé |
| `{"bruit":6}` | on a fait, dans les 2 dernières secondes, un bruit qui porte à 6 m ou plus |
| `{"silence":10}` | aucun bruit portant à plus de 2 m depuis 10 s |
| `{"rodeur":{…}}` | toutes les précisions données sont vraies : `present` (vrai ou faux), `moins_de`, `plus_de` (mètres par le chemin, portes comprises), `dans` (pièces), `pres` avec `distance` (il est à moins de cette distance d'une place, d'un mobile, d'une porte ; 2 m par défaut), `allure` (`immobile`, `ecoute`, `marche`, `cherche`, `poursuit`, ou liste), `alerte` (vrai : il cherche ou poursuit), `vu` (vrai : il est dans le champ, sans mur) |
| `{"ouverte":"porte"}` `{"fermee":"porte"}` `{"verrouillee":"porte"}` | état d'une porte, ou de toutes celles d'une liste |
| `{"essaye":"porte"}` | on a tourné la poignée d'une porte verrouillée |
| `{"marque":"nom","au_moins":4}` | la marque a été posée au moins 4 fois (1 par défaut) |
| `{"lampe":true}` `{"tourne":true}` `{"accroupi":true}` `{"retient":true}` | lampe allumée, manivelle qui tourne, accroupi, souffle retenu |
| `{"manivelle":12}` | on a tourné la manivelle 12 s en tout depuis le début |
| `{"courant":true}` | les lampes du lieu sont allumées |
| `{"saisi":1}` | on a été saisi au moins une fois |
| `{"intensite":"douce"}` ou liste | `douce`, `normale`, `terrible` |

## Actes
Une liste d'actes se joue dans l'ordre, dans la même image, sauf `attendre`. Un acte est un objet avec un seul mot principal et ses précisions. Une liste commencée va jusqu'au bout, même si l'étape change pendant un `attendre` ; seule la saisie l'interrompt, en revenant à l'état du repère.

**« a » (où)** : un identifiant de place, de mobile ou de porte ; `"joueur"` ; `"rodeur"` ; `[x,y,z]` ; ou `{"de":"id","haut":2.6,"derriere":2,"decale":[dx,dy]}`. `derriere` se compte depuis le regard, avec `"joueur"` seulement.

| Acte | Effet |
|---|---|
| `{"attendre":3}` | suspend la suite de cette liste |
| `{"si":{…},"alors":[…],"sinon":[…]}` | choisit à cet instant |
| `{"au_choix":[[…],[…]]}` | une des listes, tirée selon la graine |
| `{"marquer":"nom"}` `{"effacer":"nom"}` | pose une marque de plus, ou la remet à zéro |
| `{"aller":"etape"}` | change d'étape |
| `{"bouger":"mobile","vers":OÙ,"cap":90}` | déplace **dès que ni l'ancienne ni la nouvelle place n'est dans le champ**. La suite de la liste n'attend pas. `"vu":true` : tout de suite. Avec `"en":2` et `"vu":true` : glisse en 2 s. `vers` ou `cap` peut manquer. Une porte ne se bouge pas ainsi |
| `{"pencher":"mobile","angle":70,"en":1}` | tourne autour de son axe horizontal de côté (trappe, couvercle). Angle positif : ce qui est devant (du côté du `cap`) descend. `"roulis":4` au lieu d'`angle` : autour de l'axe qui sort du mur (cadre de travers), positif : sa gauche monte. `vu` comme pour `bouger`, mais vrai par défaut |
| `{"balancer":"mobile","angle":6,"periode":2}` | bat de part et d'autre ; `"angle":0` arrête |
| `{"montrer":"mobile"}` `{"cacher":"mobile"}` | comme `bouger` : attend de ne pas être vu, sauf `"vu":true` |
| `{"ouvrir":"porte","part":1,"en":2}` | l'entrouvre ou l'ouvre, et la déverrouille. `"muet":true` : sans bruit |
| `{"fermer":"porte","claque":true}` | la ferme ; attend que personne ne soit dans l'ouverture |
| `{"verrouiller":"porte"}` `{"deverrouiller":"porte"}` | verrouiller ferme aussi. Une liste est permise |
| `{"bruit":"recette","a":OÙ,"force":1,"matiere":"bois","portee":0,"couvre":0}` | un son bref. `portee` : jusqu'où le rôdeur l'entend, 0 s'il ne le concerne pas |
| le même avec `"tenu":"nom"` | un son qui dure jusqu'à `taire`. `"dure":s` l'arrête seul. `"rythme":[2,4]` : 2 s de son, 4 s de silence (une sonnerie) |
| `{"taire":"nom"}` ou `"tout"` | arrête un son tenu, un écho ; `tout` : tous |
| `{"echo":"nom","a":OÙ,"retard":1,"dure":15,"de_plus":1,"recette":"echo-de-soi"}` | rejoue nos propres pas et notre souffle avec ce retard, depuis cet endroit. `de_plus` : quand on s'arrête 1,5 s, autant de pas que nous n'avons pas faits. La marque `nom` est posée à ce moment, ou à la fin de `dure` |
| `{"courant":1,"en":2}` | toutes les lampes du lieu, 0 à 1. Avec `"vacille":true` : tremble avant de se fixer |
| `{"lampes":"id","a":0,"en":1}` | une lampe ou une liste, en part du courant |
| `{"lampe":"donner"}` `"retirer"` `"eteindre"` `"pleine"` | la lampe à manivelle qu'on tient |
| `{"lampe":"poser","a":OÙ}` | la lampe quitte la main et se voit là (il faut `etat.lampe.mobile`). Elle garde sa lumière et faiblit |
| `{"lampe":"tourner","a":OÙ,"en":3,"dure":8}` | la manivelle de la lampe posée tourne toute seule, s'entend et l'allume, à son plein rythme après `en` secondes. `a` la pose d'abord là ; sans `a` elle reste où elle est. Sans `dure` : sans fin. `"lampe":"arreter"` l'arrête |
| `{"donner":"objet"}` `{"retirer":"objet"}` | met dans la main, ou enlève (posé, utilisé) |
| `{"texte":"id"}` | affiche un texte |
| `{"moment":"attente"}` | l'ambiance voulue par l'histoire : `calme`, `attente`, `menace`, `poursuite`, `relache`, `fin`. Le rôdeur, quand il est là et proche, l'emporte ; avec `"tenir":true`, c'est l'histoire qui l'emporte jusqu'au prochain acte `moment` |
| `{"peur":0.6,"dure":8}` | la peur ne descend pas sous cette valeur pendant ce temps |
| `{"repere":true}` | c'est ici qu'on se réveillera. `{"repere":"place"}` : on se réveillera à cette place |
| `{"noir":1,"en":2}` | assombrit ou rend l'image |
| `{"fin":true,"en":4}` | noir en 4 s, puis le jeu est fini |

### Le rôdeur
| Acte | Effet |
|---|---|
| `{"rodeur":"present","a":OÙ}` | il est là. **Attend** d'être à plus de 4 m s'il doit apparaître dans le champ, à plus de 2,5 m sinon. `"ecrit":true` : tout de suite, c'est voulu. `"immobile":true` : il se tient là sans se tourner, sans entendre et sans saisir même si on le touche ; il barre le passage. Cela dure jusqu'à l'acte suivant du rôdeur (`ronde`, `garder`, `passer` ou `attirer` le lâche). `"cap":90` : où il regarde, sinon le `cap` de la place |
| `{"rodeur":"absent"}` | il disparaît, dès qu'il n'est plus dans le champ. `"ecrit":true` : tout de suite |
| `{"rodeur":"ronde","ronde":"id"}` | il suit cette ronde quand rien ne l'attire. Sans `ronde` : il erre entre les places de sa zone |
| `{"rodeur":"passer","par":["a","b"],"puis":"absent"}` | il traverse par ces places, puis `absent`, `ronde` ou `ecoute` (reste où il est ; là où son corps coupe le passage, il reprend sa ronde après 20 s). Il entend toujours |
| `{"rodeur":"garder","a":"place"}` | il y va et y reste à écouter, y retourne après chaque alerte. Jusqu'à une nouvelle `ronde` |
| `{"rodeur":"zone","pieces":["x","y"]}` | il ne sort pas de ces pièces. `"pieces":"partout"` : lève la limite |
| `{"rodeur":"attirer","a":OÙ}` | il croit avoir entendu quelque chose là |
| `{"rodeur":"sourd","dure":10}` | il n'entend rien pendant ce temps |
| `{"rodeur":"inoffensif","actif":true}` | il ne saisit pas (première rencontre) ; `false` rend le danger |

**`"sursaut":true`** se pose sur un acte `bruit`, `fermer`, `ouvrir` ou `rodeur` qui doit faire sursauter. Le jeu entier en laisse passer 0 en intensité douce, 1 en normale, 2 en terrible ; au-delà, un `bruit` n'est pas joué, une porte se ferme sans claquer, un acte du rôdeur se fait sans `ecrit`.

## Ce que la mécanique fait seule
Ne pas l'écrire dans le récit : pas et souffle, manivelle et lampe qui faiblit, portes qu'on ouvre et leurs bruits, le rôdeur qui écoute, s'approche, cherche, renonce, le vrai repos après une alerte, la saisie, le noir et le réveil.

**Couvrir les bruits.** Un bruit s'entend s'il porte plus loin que le chemin jusqu'au rôdeur. Un son tenu avec `couvre` : tout près de lui, il faut porter `couvre` mètres de plus pour être entendu, et de moins en moins jusqu'à sa `portee`, où il ne couvre plus rien. Une horloge : `"portee":14,"couvre":8`. Un son qui couvre n'attire pas, sauf `"attire":true`. Un son avec `portee` et sans `couvre` attire.

**Portées de nos gestes**, sur parquet : accroupi 1 m, lentement 1,6 m, en marchant 4,5 m, en courant 11 m ; tapis × 0,35, terre × 0,6, carrelage × 1,15, gravier × 1,8. Manivelle 5,5 m. Porte ouverte doucement 2 m, normalement 6 m, en courant 14 m. Une porte fermée sur le chemin coûte 5 m.

## Ce que le validateur refuse
- Un mot, un identifiant, un rôle inconnu, une valeur du mauvais genre ; un identifiant donné deux fois dans la même liste, ou partagé entre un geste et un objet. Un texte et un geste peuvent porter le même nom, sauf si `depuis` le demande.
- Une étape qu'aucun chemin n'atteint, ou une histoire sans `fin` atteignable.
- Un objet nécessaire enfermé derrière lui-même, ou laissé derrière une porte que l'histoire a verrouillée : pour chaque étape, le validateur suppose qu'on n'a fait que le strict nécessaire et vérifie que la suite reste possible. Il suppose qu'on peut attendre, se taire, faire du bruit et rencontrer le rôdeur si celui-ci a été rendu présent.
- Une boucle d'étapes sans condition.

Un exemple complet, dans un autre lieu : `traque/essais/recit.json`.
