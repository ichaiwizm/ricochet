# Ricochet

**Test version, Windows verification in progress.**

[![Play now](images/jouer.en.svg)](https://ichaiwizm.github.io/ricochet/)

[Français](README.md)

Knock down a cardboard city in Catastrophes, race across the rooftops with Alma, or give your coding agent an idea for a new 2D or 3D game.

![A meteor hits the cardboard tower](images/tour.gif)

| Catastrophes | Le relais des toits | Le salon de soin | L’île-cube |
|---|---|---|---|
| [![Catastrophes](images/accueil.png)](https://ichaiwizm.github.io/ricochet/catastrophes/catastrophes.html) | [![Le relais des toits](images/relais.jpg)](https://ichaiwizm.github.io/ricochet/relais/relais.html) | [![Le salon de soin](images/soin.png)](https://ichaiwizm.github.io/ricochet/soin/soin.html) | [![L’île-cube](images/jardins.png)](https://ichaiwizm.github.io/ricochet/cube/cube.html) |

| Les îles de verre | La poste de poche | Le mouvement |
|---|---|---|
| [![Les îles de verre](images/estuaire.jpg)](https://ichaiwizm.github.io/ricochet/promenades/promenade.html?lieu=estuaire) | [![La poste de poche](images/postier.jpg)](https://ichaiwizm.github.io/ricochet/promenades/promenade.html?lieu=postier) | [![Le mouvement](images/rouages.jpg)](https://ichaiwizm.github.io/ricochet/promenades/promenade.html?lieu=rouages) |

[Drift down the pass](https://ichaiwizm.github.io/ricochet/exemples/col-de-braise.html) · [Find the umbrellas](https://ichaiwizm.github.io/ricochet/exemples/averse.html) · [Play together](https://ichaiwizm.github.io/ricochet/exemples/perles-jumelles.html)

## Paste this into your coding agent

```text
Make an original, playable game with a clear goal, controls, a win and a restart. My idea is a 3D drifting race. If you can write files and run commands, download https://github.com/ichaiwizm/ricochet/archive/refs/heads/essai-galerie.zip into a new folder, unzip it, use Node.js 20+ (install the official LTS if needed), read programmes/agent.md and programmes/README.md, create the game, check it with programmes/lire.mjs and show it to me. Without a display, give me the HTML file. In a plain chat, skip the repository and return one self-contained index.html that runs offline in a browser, with no external dependencies. Do not publish anything.
```

<details>
<summary>Run locally on Mac or Windows</summary>


1. [Download the ZIP](https://github.com/ichaiwizm/ricochet/archive/refs/heads/essai-galerie.zip) and unzip it. Install [Node.js LTS](https://nodejs.org/en/download) if needed.
2. On Windows, open the folder containing `jouer.mjs`, type `cmd` in the address bar and press Enter. On Mac, right-click that folder in Finder and choose **Services → New Terminal at Folder**.
3. Run `node jouer.mjs`. If your browser stays closed, open the address shown in the terminal. Game assets download on first launch.

Choose **Défis → Premier caillou**. Aim at the red tower and hold until the red bar fills, then release. Press Escape for controls. The games are in French. After playing, stop the server with Ctrl+C in the terminal.

For **Le relais des toits**, run `node jeux/relais/jouer.mjs` from the same folder.

To open the salon, run `node jeux/soin/jouer.mjs`.

To explore the gardens, run `node jeux/cube/jouer.mjs`.

To [explore the three worlds](jeux/promenades/), run `node jeux/promenades/jouer.mjs estuaire`. Replace `estuaire` with `postier` or `rouages` to switch worlds.

</details>

[See both game modes](images/accueil.png) · [Design a challenge](DEFIS.md) · [Game format](programmes/README.md) · [Contributing](CONTRIBUTING.md) · [Credits](ORIGINES.md)
