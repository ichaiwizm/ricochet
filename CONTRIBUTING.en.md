# Changing Ricochet

[Version française](CONTRIBUTING.md)

To change the player or the tools, create a branch in your copy. Run
`node --test programmes/essais.test.mjs verification.mjs`, then try the game with the
keyboard and with a trackpad. Check the pause menu and the way out. If you change the
graphics, add before and after screenshots. List what you reused and its license.

Open a pull request to the main branch. The maintainer compares the changes and checks
where they come from before deciding. The automatic checks merge nothing and deploy nothing.

On Linux, from a copy you trust, prepare a new folder with `git archive` of the revision to
check. Run `bash controle/isoler folder`. You need Node.js 20 or later, Bubblewrap and Linux
namespaces. The tests get no token and no network access. They write to temporary memory.
The proposed code stays read-only.

## Translating a game

Catastrophes, The Rooftop Relay, The Spa, The Cube Island and The Harbour Lane keep all
their text in a `langues/` folder, with one file per language. To fix a sentence, change it
in the file for its language. Words in braces, such as `{nom}`, are filled in by the game.

To add a language, copy `en.js` under your language code, for example `es.js`, and replace
`en` with that code at the top of the file. Translate what is to the right of the colons. Then
add the file just before `langue.js` in the game page and in `sortie.html`, and in
`fichiers.json`. Run `node --test vitrine/langues.test.mjs`, which names any missing text. To
see the result, add `?lang=es` to the game address.

The other games only have French and English, stored differently.

- Hush: every sentence is in `jeux/chut/chut/textes.js`.
- Lantern Run: `jeux/lanternes/scene/langue.js`.
- The Workshop: `jeux/atelier/atelier/textes.js`, and `commandes.js` for the pause menu.
- The Convoy: every sentence is in `jeux/convoi/convoi/textes.js`.
- The Hammer: in `jeux/marteau/marteau/commandes.js` and `main.js`.
- The Village and the Tide House: French sentences in `gestes.json` and their translation in
  `anglais.json`, side by side in `jeux/village/scene/mondes/`. The words on the page are in
  `jeux/village/scene/langue.js`.
- The little worlds: one `anglais.json` per world in `jeux/petits-mondes/scene/mondes/`.
- The walks: `jeux/promenades/scene/langue.js`.

## Submitting a game

To submit a game, use [Discover](programmes/publier.en.md). Pull requests are only for changes to Ricochet itself.
