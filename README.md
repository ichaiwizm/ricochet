# Ricochet

**Version d’essai, Windows en cours de vérification.**

[![Jouer maintenant](images/jouer.svg)](https://ichaiwizm.github.io/ricochet/)

[English](README.en.md)

Renverse une ville en carton dans Catastrophes, cours avec Alma sur les toits ou donne une idée à ton agent pour créer ton propre jeu en 2D ou en 3D.

![Un météore traverse la tour de carton](images/tour.gif)

| Catastrophes | Le relais des toits | Le salon de soin | L’île-cube |
|---|---|---|---|
| [![Catastrophes](images/accueil.png)](https://ichaiwizm.github.io/ricochet/catastrophes/catastrophes.html) | [![Le relais des toits](images/relais.jpg)](https://ichaiwizm.github.io/ricochet/relais/relais.html) | [![Le salon de soin](images/soin.png)](https://ichaiwizm.github.io/ricochet/soin/soin.html) | [![L’île-cube](images/jardins.png)](https://ichaiwizm.github.io/ricochet/cube/cube.html) |

| Les îles de verre | La poste de poche | Le mouvement |
|---|---|---|
| [![Les îles de verre](images/estuaire.jpg)](https://ichaiwizm.github.io/ricochet/promenades/promenade.html?lieu=estuaire) | [![La poste de poche](images/postier.jpg)](https://ichaiwizm.github.io/ricochet/promenades/promenade.html?lieu=postier) | [![Le mouvement](images/rouages.jpg)](https://ichaiwizm.github.io/ricochet/promenades/promenade.html?lieu=rouages) |

[Déraper en montagne](https://ichaiwizm.github.io/ricochet/exemples/col-de-braise.html) · [Retrouver les parapluies](https://ichaiwizm.github.io/ricochet/exemples/averse.html) · [Jouer à deux](https://ichaiwizm.github.io/ricochet/exemples/perles-jumelles.html)

## Un message à donner à ton agent

```text
Crée un jeu original jouable avec un but, des commandes, une victoire et un bouton pour rejouer. Mon idée est une course 3D avec dérapages. Si tu peux écrire des fichiers et lancer des commandes, télécharge https://github.com/ichaiwizm/ricochet/archive/refs/heads/essai-galerie.zip dans un nouveau dossier, décompresse-le, utilise Node.js 20+ (installe la LTS officielle si besoin), lis programmes/agent.md et programmes/README.md, crée le jeu, vérifie-le avec programmes/lire.mjs et montre-le-moi. Sans écran, donne le HTML. En simple discussion, sans accéder au dépôt, rends un seul fichier index.html autonome à ouvrir hors ligne dans un navigateur, sans dépendance externe. Ne publie rien.
```

<details>
<summary>Jouer depuis les sources sur Mac ou Windows</summary>


1. [Télécharge le ZIP](https://github.com/ichaiwizm/ricochet/archive/refs/heads/essai-galerie.zip) et décompresse-le. Installe [Node.js LTS](https://nodejs.org/fr/download) si nécessaire.
2. Sur Windows, ouvre le dossier qui contient `jouer.mjs`, tape `cmd` dans la barre d’adresse et appuie sur Entrée. Sur Mac, fais un clic droit sur ce dossier dans le Finder, puis choisis **Services → Nouveau terminal au dossier**.
3. Lance `node jouer.mjs`. Si le navigateur ne s’ouvre pas, ouvre l’adresse affichée. Les ressources se téléchargent au premier lancement.

Dans **Défis → Premier caillou**, vise la tour rouge. Maintiens le clic jusqu’à ce que la barre rouge soit pleine, puis relâche. Échap affiche les commandes. Après la partie, arrête le serveur avec Ctrl+C dans le terminal.

Pour **Le relais des toits**, lance `node jeux/relais/jouer.mjs` depuis le même dossier.

Le salon se lance avec `node jeux/soin/jouer.mjs`.

Pour explorer les jardins, lance `node jeux/cube/jouer.mjs`.

Pour les [trois mondes](jeux/promenades/), lance `node jeux/promenades/jouer.mjs estuaire`. Remplace `estuaire` par `postier` ou `rouages` pour changer de monde.

</details>

[Voir le menu et ses deux modes](images/accueil.png) · [Inventer un défi](DEFIS.md) · [Créer un jeu](programmes/README.md) · [Contribuer au système](CONTRIBUTING.md) · [Crédits](ORIGINES.md)
