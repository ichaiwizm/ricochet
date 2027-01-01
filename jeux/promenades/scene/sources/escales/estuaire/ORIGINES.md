# Les îles de verre

Les volumes du café et de l’observatoire, la grève et le canot sont dessinés par calcul. Les objets portent leurs couleurs, leurs poses et les trajectoires des poissons et des oiseaux. La coque, le fond et les clapets partagent leurs cotes avec la simulation. Le café du quai, la coupole en cuivre et le soleil sur la voile guident la traversée.

Les formes, mouvements calculés, couleurs et fiches de Ricochet sont fournis sous [licence MIT](../../../LICENSE). Le rendu et les commandes de la promenade sont assurés par l’application native.

## Refaire les formes

La fabrication demande Python 3 et NumPy. Depuis la racine du lot, choisir un dossier de travail vide.

```sh
python3 -B sources/escales/reconstruire.py estuaire atelier
```

Le dossier `atelier/estuaire` contient le sol et les modèles NumPy dans `reuni/estuaire`. Le plan emploie des mètres, avec Z vers le haut. Les poses indiquent les trois coordonnées, l’angle en degrés et l’échelle. La conversion vers le format natif relève de la chaîne de fabrication de Ricochet. Le fichier `mondes/estuaire/monde.bin` est fourni directement.

## Influences

Les publications ci-dessous ont servi à l’observation. Aucun de leurs médias n’entre dans la construction.

- CharmerChenmeng — La coupe de la côte et les différents traits de plume.
  [Publication 1](https://x.com/CharmerChenmeng/status/2138203648018579801)
- TransientCode — L’idée de tirer une barque sur la grève.
  [Publication 1](https://x.com/TransientCode/status/2138560650159034476)

## Prises de son

Les [crédits par prise](prises.json) indiquent les auteurs, les licences et les variantes issues de chaque prise. La licence de Ricochet ne couvre pas ces enregistrements. Le jeu ne se connecte à aucun de ces sites.

