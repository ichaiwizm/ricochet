# Ricochet

[![Jouer maintenant](images/jouer.svg)](https://ichaiwizm.github.io/ricochet/)

[English](README.en.md)

Renverse une ville en carton dans Catastrophes, cours avec Alma sur les toits ou donne une idée à ton agent pour créer ton propre jeu en 2D ou en 3D.

![Un météore traverse la tour de carton](images/tour.gif)

<details>
<summary>Jouer depuis les sources sur Mac ou Windows</summary>


1. [Télécharge le ZIP](https://github.com/ichaiwizm/ricochet/archive/refs/heads/main.zip) et décompresse-le. Installe [Node.js LTS](https://nodejs.org/fr/download) si nécessaire.
2. Sur Windows, ouvre le dossier qui contient `jouer.mjs`, tape `cmd` dans la barre d’adresse et appuie sur Entrée. Sur Mac, fais un clic droit sur ce dossier dans le Finder, puis choisis **Services → Nouveau terminal au dossier**.
3. Lance `node jouer.mjs`. Si le navigateur ne s’ouvre pas, ouvre l’adresse affichée. Les ressources se téléchargent au premier lancement.

Dans **Défis → Premier caillou**, vise la tour rouge. Maintiens le clic jusqu’à ce que la barre rouge soit pleine, puis relâche. Échap affiche les commandes. Après la partie, arrête le serveur avec Ctrl+C dans le terminal.

Pour **Le relais des toits**, lance `node jeux/relais/jouer.mjs` depuis le même dossier.

Le salon se lance avec `node jeux/soin/jouer.mjs`.

</details>

## Le relais des toits

Suis Alma sur les toits et rallume les lanternes du phare.

[![Départ de la tournée sur Mac](images/relais.jpg)](jeux/relais/README.md)

## Le salon de soin

Pose un masque, passe l’éponge et essaie les sept outils du comptoir.

[![Le salon de soin](images/soin.png)](jeux/soin/README.md)

## L’île-cube

Suis l’eau jusque sous les jardins suspendus. Avec `node jeux/cube/jouer.mjs --trait`, la maquette se dessine à l’encre.

[![L’île-cube](images/jardins.png)](jeux/cube/README.md)

## Un message à donner à ton agent

```text
Télécharge https://github.com/ichaiwizm/ricochet/archive/refs/heads/main.zip dans un nouveau dossier et décompresse-le. Utilise Node.js 20+ (installe la LTS officielle si besoin). Lis programmes/agent.md et programmes/README.md. Crée un jeu original selon mon idée (par défaut, une course 3D avec dérapages), vérifie-le avec programmes/lire.mjs et montre-le-moi. Sans écran, donne le HTML local. Ne publie rien.
```

[Voir le menu et ses deux modes](images/accueil.png) · [Inventer un défi](DEFIS.md) · [Créer un jeu](programmes/README.md) · [Contribuer au système](CONTRIBUTING.md) · [Crédits](ORIGINES.md)
