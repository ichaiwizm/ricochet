# Ricochet  ·  [English](README.en.md)

Renverse une ville en carton dans Catastrophes, cours avec Alma sur les toits ou donne une idée à ton agent pour créer ton propre jeu en 2D ou en 3D.

[![Jouer maintenant](images/jouer.svg)](https://ichaiwizm.github.io/ricochet/)

[Découvrir les jeux de la communauté](https://ricochet-jeux.pages.dev/?lang=fr) · [Publier ton jeu](https://ricochet-jeux.pages.dev/?lang=fr#publier) · [Guide pour ton agent](programmes/publier.md)

**Version d’essai · 9 jeux et 1 monde**

L’app n’a pas encore de signature officielle.

[![Télécharger pour Windows x64](images/windows.svg)](https://github.com/ichaiwizm/ricochet/releases/download/application-5/Ricochet-Public-5-Windows-x64.exe) [![Télécharger pour Mac](images/mac.svg)](https://github.com/ichaiwizm/ricochet/releases/download/application-5/Ricochet-Public-5-macOS.dmg)

<details>
<summary>Ouvrir sur Windows · EXE · 59 Mo</summary>

1. Ouvre le fichier .exe téléchargé. Ton navigateur peut te prévenir que l’installateur n’est pas signé.
2. Si SmartScreen affiche « Windows a protégé votre ordinateur », vérifie la provenance du fichier. Si tu lui fais confiance, choisis « Informations complémentaires » puis « Exécuter quand même ».
3. Clique sur « Installer », puis ouvre Ricochet Public dans le menu Démarrer. L’installateur propose WebView2 si nécessaire.

[Si Windows bloque le fichier ou si une option manque, garde les protections activées et joue en ligne.](https://ichaiwizm.github.io/ricochet/#jouer)

<details>
<summary>Détails du fichier</summary>

Les promenades demandent Direct3D 11, niveau 11.0.

SHA-256

```
52097d19872856744c178e855d8726affb14d6277de300fc20a589e6f4385037
```

</details>
</details>

<details>
<summary>Ouvrir sur Mac · DMG · 61 Mo</summary>

1. Sur macOS 15 ou ultérieur, ouvre le .dmg, fais glisser Ricochet Public dans Applications et ouvre la copie.
2. Si Apple indique ne pas pouvoir vérifier l’app, ferme l’alerte et vérifie la provenance du fichier. Si tu lui fais confiance, va dans Réglages Système → Confidentialité et sécurité. À côté de Ricochet Public, clique sur « Ouvrir » ou « Ouvrir quand même », puis confirme.
3. Le disque contient les versions Apple Silicon et Intel. Seule la version Apple Silicon a été essayée. Les promenades demandent Metal.

[Si une option manque ou si le système détecte un danger, garde ses protections et joue en ligne.](https://ichaiwizm.github.io/ricochet/#jouer)

<details>
<summary>Détails du fichier</summary>

SHA-256

```
b0033c0ec6644f0ad2b7ca14266ce1d11814f29182a0da6d431dafa315bae210
```

</details>
</details>

![Un météore traverse la tour de carton](images/tour.gif)

| Catastrophes | Le relais des toits | Le salon de soin | L’île-cube | Le marteau |
|---|---|---|---|---|
| [![Catastrophes](images/accueil.png)](https://ichaiwizm.github.io/ricochet/catastrophes/catastrophes.html) | [![Le relais des toits](images/relais.jpg)](https://ichaiwizm.github.io/ricochet/relais/relais.html) | [![Le salon de soin](images/soin.png)](https://ichaiwizm.github.io/ricochet/soin/soin.html) | [![L’île-cube](images/jardins.png)](https://ichaiwizm.github.io/ricochet/cube/cube.html) | [![Le marteau](images/marteau.jpg)](https://ichaiwizm.github.io/ricochet/marteau/marteau.html) |

| Les îles de verre | La poste de poche | Le mouvement |
|---|---|---|
| [![Les îles de verre](images/estuaire.jpg)](https://ichaiwizm.github.io/ricochet/promenades/promenade.html?lieu=estuaire) | [![La poste de poche](images/postier.jpg)](https://ichaiwizm.github.io/ricochet/promenades/promenade.html?lieu=postier) | [![Le mouvement](images/rouages.jpg)](https://ichaiwizm.github.io/ricochet/promenades/promenade.html?lieu=rouages) |

## Le Village des marées

[![Le Village des marées](images/village.jpg)](https://ichaiwizm.github.io/ricochet/village/visite.html)

Un voisin a oublié sa tasse de l’autre côté de la voie. Traverse le port à pied ou à vélo, pousse les portes, lis les carnets et reste jusqu’à la nuit. [Entrer dans le village →](https://ichaiwizm.github.io/ricochet/village/visite.html)

[Déraper en montagne](https://ichaiwizm.github.io/ricochet/exemples/col-de-braise.html) · [Retrouver les parapluies](https://ichaiwizm.github.io/ricochet/exemples/averse.html) · [Jouer à deux](https://ichaiwizm.github.io/ricochet/exemples/perles-jumelles.html)

## Un message à donner à ton agent

```text
Crée un jeu original avec un but, des commandes, une victoire et un moyen de rejouer. Mon idée est une course 3D avec dérapages. Si tu peux écrire des fichiers et lancer des commandes, télécharge https://github.com/ichaiwizm/ricochet/archive/refs/heads/main.zip dans un nouveau dossier, décompresse-le et suis programmes/agent.md du début à la fin. Fais un fichier .ricochet au format 2, le seul publiable aujourd’hui, et préviens-moi avant de commencer si mon idée en demande un autre. Joue jusqu’au bout, montre-moi le jeu, puis propose-moi de le publier dans Découvrir. Avant l’envoi, fais-moi confirmer le pseudonyme et mes droits sur toutes les ressources, et rappelle-moi que le jeu, son fichier et ce nom seront publics. Envoie une seule fois, suis le résultat sans renvoyer, donne-moi le lien pour jouer et dis-moi comment mettre à jour ou retirer le jeu. N’affiche jamais ma clé privée. En simple discussion, sans accès aux fichiers, rends un seul fichier index.html autonome à ouvrir hors ligne dans un navigateur, sans dépendance externe.
```

<details>
<summary>Jouer depuis les sources sur Mac ou Windows</summary>


1. [Télécharge le ZIP](https://github.com/ichaiwizm/ricochet/archive/refs/heads/main.zip) et décompresse-le. Installe [Node.js LTS](https://nodejs.org/fr/download) si nécessaire.
2. Sur Windows, ouvre le dossier qui contient `jouer.mjs`, tape `cmd` dans la barre d’adresse et appuie sur Entrée. Sur Mac, fais un clic droit sur ce dossier dans le Finder, puis choisis **Services → Nouveau terminal au dossier**.
3. Lance `node jouer.mjs`. Si le navigateur ne s’ouvre pas, ouvre l’adresse affichée. Les ressources se téléchargent au premier lancement.

Dans **Défis → Premier caillou**, vise la tour rouge. Maintiens le clic jusqu’à ce que la barre rouge soit pleine, puis relâche. Échap affiche les commandes. Après la partie, arrête le serveur avec Ctrl+C dans le terminal.

Pour **Le relais des toits**, lance `node jeux/relais/jouer.mjs` depuis le même dossier.

Le salon se lance avec `node jeux/soin/jouer.mjs`.

Pour **Le marteau**, lance `node jeux/marteau/jouer.mjs`.

Pour explorer les jardins, lance `node jeux/cube/jouer.mjs`.

Pour les [trois promenades](jeux/promenades/), lance `node jeux/promenades/jouer.mjs estuaire`. Remplace `estuaire` par `postier` ou `rouages` pour changer de monde.

Pour le [Village des marées](jeux/village/), lance `node jeux/village/jouer.mjs`.

</details>

[Voir le menu et ses deux modes](images/accueil.png) · [Inventer un défi](DEFIS.md) · [Créer un jeu](programmes/README.md) · [Contribuer au système](CONTRIBUTING.md) · [Crédits](ORIGINES.md)
