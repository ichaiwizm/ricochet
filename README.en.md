# Ricochet

[![Play now](images/jouer.en.svg)](https://ichaiwizm.github.io/ricochet/)

[Français](README.md)

Knock down a cardboard city in Catastrophes, race across the rooftops with Alma, or give your coding agent an idea for a new 2D or 3D game.

![A meteor hits the cardboard tower](images/tour.gif)

<details>
<summary>Run locally on Mac or Windows</summary>


1. [Download the ZIP](https://github.com/ichaiwizm/ricochet/archive/refs/heads/main.zip) and unzip it. Install [Node.js LTS](https://nodejs.org/en/download) if needed.
2. On Windows, open the folder containing `jouer.mjs`, type `cmd` in the address bar and press Enter. On Mac, right-click that folder in Finder and choose **Services → New Terminal at Folder**.
3. Run `node jouer.mjs`. If your browser stays closed, open the address shown in the terminal. Game assets download on first launch.

Choose **Défis → Premier caillou**. Aim at the red tower and hold until the red bar fills, then release. Press Escape for controls. The games are in French. After playing, stop the server with Ctrl+C in the terminal.

For **Le relais des toits**, run `node jeux/relais/jouer.mjs` from the same folder.

To open the salon, run `node jeux/soin/jouer.mjs`.

</details>

## Le relais des toits

Follow Alma across the rooftops and relight the lighthouse lanterns.

[![The start of the rooftop route on Mac](images/relais.jpg)](jeux/relais/README.md)

## Le salon de soin

Apply a face mask, rinse with the sponge and try all seven tools on the counter.

[![Le salon de soin](images/soin.png)](jeux/soin/README.md)

## L’île-cube

Follow the water under the hanging gardens. Run `node jeux/cube/jouer.mjs --trait` to see the ink drawing.

[![L’île-cube](images/jardins.png)](jeux/cube/README.md)

## Paste this into your coding agent

```text
Download https://github.com/ichaiwizm/ricochet/archive/refs/heads/main.zip into a fresh folder and unzip it. Use Node.js 20+ (install the official LTS if necessary). Read programmes/agent.md and programmes/README.md. Make an original game based on my idea (default to a 3D drifting race), check it with programmes/lire.mjs and show it to me. If you're working without a display, give me the local HTML file. Keep everything local.
```

[See both game modes](images/accueil.png) · [Design a challenge](DEFIS.md) · [Game format](programmes/README.md) · [Contributing](CONTRIBUTING.md) · [Credits](ORIGINES.md)
