# Ricochet  ·  [Français](README.md)

Knock down a cardboard city in Catastrophes, race across the rooftops with Alma, or give your coding agent an idea for a new 2D or 3D game.

[![Play now](images/jouer.en.svg)](https://ichaiwizm.github.io/ricochet/)

[Discover community games](https://ricochet-jeux.pages.dev/?lang=en) · [Publish your game](https://ricochet-jeux.pages.dev/?lang=en#publier) · [Agent guide](programmes/publier.en.md)

**Test version · 9 games and 1 world**

The app does not have an official signature yet.

[![Download for Windows x64](images/windows.en.svg)](https://github.com/ichaiwizm/ricochet/releases/download/application-5/Ricochet-Public-5-Windows-x64.exe) [![Download for Mac](images/mac.en.svg)](https://github.com/ichaiwizm/ricochet/releases/download/application-5/Ricochet-Public-5-macOS.dmg)

<details>
<summary>Open on Windows · EXE · 59 MB</summary>

1. Open the downloaded .exe. Your browser may warn you that the installer is unsigned.
2. If SmartScreen says “Windows protected your PC”, check where the file came from. If you trust the download, choose More info, then Run anyway.
3. Click Install, then open Ricochet Public from Start. Setup offers WebView2 if needed.

[If Windows blocks the file or an option is missing, keep your protections on and play online.](https://ichaiwizm.github.io/ricochet/#jouer)

<details>
<summary>File details</summary>

The walks require Direct3D 11, feature level 11.0.

SHA-256

```
52097d19872856744c178e855d8726affb14d6277de300fc20a589e6f4385037
```

</details>
</details>

<details>
<summary>Open on Mac · DMG · 61 MB</summary>

1. On macOS 15 or later, open the .dmg, drag Ricochet Public into Applications, then open the copy.
2. If Apple cannot verify the app, dismiss the alert and check where the file came from. If you trust it, open System Settings → Privacy & Security. Next to Ricochet Public, click Open or Open Anyway and confirm.
3. The disk includes both Apple Silicon and Intel builds. Only Apple Silicon has been tested. The walks require Metal.

[If an option is missing or your system detects a threat, keep your protections on and play online.](https://ichaiwizm.github.io/ricochet/#jouer)

<details>
<summary>File details</summary>

SHA-256

```
b0033c0ec6644f0ad2b7ca14266ce1d11814f29182a0da6d431dafa315bae210
```

</details>
</details>

![A meteor hits the cardboard tower](images/tour.gif)

| Catastrophes | Le relais des toits | Le salon de soin | L’île-cube | The Hammer |
|---|---|---|---|---|
| [![Catastrophes](images/accueil.png)](https://ichaiwizm.github.io/ricochet/catastrophes/catastrophes.html) | [![Le relais des toits](images/relais.jpg)](https://ichaiwizm.github.io/ricochet/relais/relais.html) | [![Le salon de soin](images/soin.png)](https://ichaiwizm.github.io/ricochet/soin/soin.html) | [![L’île-cube](images/jardins.png)](https://ichaiwizm.github.io/ricochet/cube/cube.html) | [![The Hammer](images/marteau.jpg)](https://ichaiwizm.github.io/ricochet/marteau/marteau.html) |

| Les îles de verre | La poste de poche | Le mouvement |
|---|---|---|
| [![Les îles de verre](images/estuaire.jpg)](https://ichaiwizm.github.io/ricochet/promenades/promenade.html?lieu=estuaire) | [![La poste de poche](images/postier.jpg)](https://ichaiwizm.github.io/ricochet/promenades/promenade.html?lieu=postier) | [![Le mouvement](images/rouages.jpg)](https://ichaiwizm.github.io/ricochet/promenades/promenade.html?lieu=rouages) |

## Le Village des marées

[![Le Village des marées](images/village.jpg)](https://ichaiwizm.github.io/ricochet/village/visite.html)

A neighbour left his cup across the railway line. Walk or cycle through the harbour, open doors, read notebooks and stay until nightfall. Dialogue is in French. [Enter the village →](https://ichaiwizm.github.io/ricochet/village/visite.html)

[Drift down the pass](https://ichaiwizm.github.io/ricochet/exemples/col-de-braise.html) · [Find the umbrellas](https://ichaiwizm.github.io/ricochet/exemples/averse.html) · [Play together](https://ichaiwizm.github.io/ricochet/exemples/perles-jumelles.html)

## Paste this into your coding agent

```text
Make an original game with a clear goal, controls, a win and a restart. My idea is a 3D drifting race. If you can write files and run commands, download https://github.com/ichaiwizm/ricochet/archive/refs/heads/main.zip into a new folder, unzip it and follow programmes/agent.md from start to finish. Make a format 2 .ricochet file, the only format that can be published today, and tell me before you start if my idea needs another one. Play the game to the end, show it to me, then offer to publish it on Discover. Before sending, ask me to confirm the creator name and my rights to every asset, and remind me that the game, its file and that name will be public. Submit once, follow the result without resubmitting, give me the link to play and tell me how to update or remove the game. Never display my private key. In a plain chat with no file access, return one self-contained index.html that runs offline in a browser, with no external dependencies.
```

<details>
<summary>Run locally on Mac or Windows</summary>


1. [Download the ZIP](https://github.com/ichaiwizm/ricochet/archive/refs/heads/main.zip) and unzip it. Install [Node.js LTS](https://nodejs.org/en/download) if needed.
2. On Windows, open the folder containing `jouer.mjs`, type `cmd` in the address bar and press Enter. On Mac, right-click that folder in Finder and choose **Services → New Terminal at Folder**.
3. Run `node jouer.mjs`. If your browser stays closed, open the address shown in the terminal. Game assets download on first launch.

Choose **Défis → Premier caillou**. Aim at the red tower and hold until the red bar fills, then release. Press Escape for controls. The games are in French. After playing, stop the server with Ctrl+C in the terminal.

For **Le relais des toits**, run `node jeux/relais/jouer.mjs` from the same folder.

To open the salon, run `node jeux/soin/jouer.mjs`.

To play **The Hammer**, run `node jeux/marteau/jouer.mjs`.

To explore the gardens, run `node jeux/cube/jouer.mjs`.

To [play the three walks](jeux/promenades/), run `node jeux/promenades/jouer.mjs estuaire`. Replace `estuaire` with `postier` or `rouages` to switch worlds.

To visit the [tidal village](jeux/village/), run `node jeux/village/jouer.mjs`.

</details>

[See both game modes](images/accueil.png) · [Design a challenge](DEFIS.md) · [Game format](programmes/README.md) · [Contributing](CONTRIBUTING.md) · [Credits](ORIGINES.md)
