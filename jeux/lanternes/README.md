# La descente aux lanternes

Le soleil se couche. Descends la montagne à ski, passe sous les 21 guirlandes pour allumer leurs lanternes, et arrive en bas avant la lueur.

Depuis ce dossier, lance `node jouer.mjs`. Rien ne se télécharge.

| Geste | Ce qu’il fait |
| --- | --- |
| Q et D, ou ← et → | Tourner. Un appui bref tourne un peu, un appui tenu prend toute la carre. |
| Z ou ↑ | Se baisser pour aller plus vite |
| S ou ↓ | Freiner en travers |
| Espace, tenir puis lâcher | Sauter |
| R | Repartir du haut |
| Échap | Pause et commandes |

Les légendes suivent le clavier. Un clic pour partir permet de tourner à la souris, et une manette marche aussi. Une lanterne manquée coûte deux secondes. Ton meilleur passage devient la lueur à battre.

Le jeu est en français et en anglais, selon la langue du navigateur.

`node --test verification.mjs` contrôle la piste, la glisse et les textes. `node essais/navigateur.mjs` joue une descente entière dans Chrome, et `essais/safari.swift` dans le moteur de Safari sur Mac.

[Origines et licences](ORIGINES.md)
