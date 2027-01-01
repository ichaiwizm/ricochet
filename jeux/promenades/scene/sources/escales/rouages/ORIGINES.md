# Le mouvement

Le cadran astronomique, la terrasse et les cinq roues sont construits par calcul. Le nombre de dents fixe la phase et la vitesse des roues. Au revers, le balancier inverse la course des constellations.

Les formes, mouvements calculés, couleurs et fiches de Ricochet sont fournis sous [licence MIT](../../../LICENSE). Le rendu et les commandes de la promenade sont assurés par l’application native.

## Refaire les formes

La fabrication demande Python 3 et NumPy. Depuis la racine du lot, choisir un dossier de travail vide.

```sh
python3 -B sources/escales/reconstruire.py rouages atelier
```

Le dossier `atelier/rouages` contient le sol et les modèles NumPy dans `reuni/rouages`. Le plan emploie des mètres, avec Z vers le haut. Les poses indiquent les trois coordonnées, l’angle en degrés et l’échelle. La conversion vers le format natif relève de la chaîne de fabrication de Ricochet. Le fichier `mondes/rouages/monde.bin` est fourni directement.

## Influences

Les publications ci-dessous ont servi à l’observation. Aucun de leurs médias n’entre dans la construction.

- gokayfem — L’observation des dents d’un engrenage en gros plan.
  [Publication 1](https://x.com/gokayfem/status/2132155118778757339)
