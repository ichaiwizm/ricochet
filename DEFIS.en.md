# Creating a challenge in Catastrophes

[Version française](DEFIS.md)

Run `node jouer.mjs`, then choose **Challenges** and **First stone**.
Hold the button down on the red tower until the circle grows. Let go and wait for the pieces
to land. On a trackpad, you can also click briefly several times to throw small meteors.

## Trying a rule

1. Leave the game with Esc, close the tab and stop the server with Ctrl+C.
2. Open [the list of challenges](catastrophes/jeu/defis.js) in an editor.
   Duplicate the first entry in braces, and separate the entries with a comma.
3. Give the copy a new `id`, for example `tour-express`. Try three shots instead of five
   in `coups`.
4. Write its name, `nom`, and its instruction, `dit`, under the same id, in the `defis` part
   of [fr.js](catastrophes/langues/fr.js) and of [en.js](catastrophes/langues/en.js).
5. Restart the server and choose the new challenge. Check that the game stops if you miss
   your three shots, then start again and bring down the tower.

The first view depends on `regard`. If a building hides what the player must see, `oeil` starts
from a point other than the roof, given by its two coordinates on the map.
Every condition in `but` must be met to win. The buildings in `garde` must stay up.
A win gives one star, and each of the two conditions in `etoiles` can add one.
Look at **Not the town hall** to combine these rules.

These changes only affect your copy of the city. To invent a separate game, open
[the guide to the programmable player](programmes/README.en.md).
