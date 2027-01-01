# La poste de poche

Milo, le lapin en uniforme rouge, son avion de papier, le chat et le guichet sont modelés par calcul. La carte, l’écriture et les timbres sont eux aussi construits en volume.

Les formes, mouvements calculés, couleurs et fiches de Ricochet sont fournis sous [licence MIT](../../../LICENSE). Le rendu et les commandes de la promenade sont assurés par l’application native.

## Refaire les formes

La fabrication demande Python 3, NumPy, SciPy et scikit-image. Depuis la racine du lot, choisir un dossier de travail vide.

```sh
python3 -B sources/escales/reconstruire.py postier atelier
```

Le dossier `atelier/postier` contient le sol et les modèles NumPy dans `reuni/postier`. Le plan emploie des mètres, avec Z vers le haut. Les poses indiquent les trois coordonnées, l’angle en degrés et l’échelle. La conversion vers le format natif relève de la chaîne de fabrication de Ricochet. Le fichier `mondes/postier/monde.bin` est fourni directement.

## Influences

Les publications ci-dessous ont servi à l’observation. Aucun de leurs médias n’entre dans la construction.

- tranmautritam — L’étude des proportions et de la douceur des volumes.
  [Publication 1](https://x.com/tranmautritam/status/1934220075172762096)
