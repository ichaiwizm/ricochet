# Write a Ricochet game

[Français](README.md)

A game is one `.ricochet` file. It holds a small program made of numbers and its
starting state. The player app is separate and never runs code from the file.
Start from the example closest to your idea.

With Node.js 20 or later, run these from the folder that contains `programmes`.

```sh
node programmes/lire.mjs my-game.ricochet
node programmes/essayer.mjs my-game.ricochet
node programmes/lire.mjs my-game.ricochet try.html
```

Open `try.html` to play. R restarts and Esc shows the controls. To share the
game, [send the `.ricochet` file](publier.en.md).

## The program

Keywords are in French. Variables are numbers and keep their value from one
frame to the next. The screen is 960 by 540 and Y goes down in 2D, up in 3D.

| Instruction | Parameters in order |
|---|---|
| poser | Variable, value |
| si | Condition, instructions if true, optional instructions otherwise |
| repeter | Whole number from 1 to 128, instructions |
| fond | Background colour as an integer from 0 to 16777215 |
| camera | Position x y z, target x y z, vertical field of view in degrees |
| bloc | Centre x y z, width, height, depth, colour, rotation around Y (0 for a straight block) |
| balle | Centre x y z, radius, colour |
| rectangle | Centre x y, width, height, colour |
| disque | Centre x y, radius, colour |
| score | Number to show |
| resultat | 1 to win, −1 to lose |
| son | Pitch in hertz, duration in seconds |

Expressions use `+ - * / % min max sin cos abs racine entier < > = et ou`.
`racine` is the square root, `entier` rounds down, `et` and `ou` are and/or.
`["choix", condition, yes, no]` picks a value. Angles are in radians.

Inputs are `gauche`, `droite`, `haut`, `bas` (left, right, up, down), `action`
(Space or click), `clic` (1 for a single frame), `px`, `py`, `temps` and `dt` in seconds.

- Write `action` as a plain verb, such as "brake" or "turn the sun". The player
  shows it right after the key, as in "Space or click" then your verb.
- A click sets `clic`, and `action` with it, for one frame only. For something
  that must be held on a trackpad, read `appui`, available with `"format": 3`, or
  start with one click and stop with another.
- The player announces arrows and letters as soon as your program reads `gauche`,
  `droite`, `haut` or `bas`, but cannot tell what they do. Say it in `but`, or
  leave them out if they do nothing.

Every parameter is required unless the table says optional. An error names the
place to fix, such as `programme[3][2][0]`, counted from 0. Examples to copy are
in `programmes/exemples/`. `lanternes-du-quai-3.ricochet` is the complete one,
with tables, sounds, closing sentences, English, a recorded run, a cover and its robot.

## Images, dialogue and two players

Write `"format": 3` and add `"joueurs": 1` or `"joueurs": 2`. Two-player games
also need `"action2"`, the verb for the second player. That player uses the
arrow keys and Enter, read as `gauche2`, `droite2`, `haut2`, `bas2`, `action2`.

| Instruction or expression | Parameters in order |
|---|---|
| texte | Fixed sentence, x, y, size from 12 to 64, colour, then 0 left, 1 centred or 2 right |
| nombre | Value, x, y, size, colour, same optional alignment |
| trait | x1, y1, x2, y2, thickness, colour |
| triangle | x1, y1, x2, y2, x3, y3, colour |
| image | Name, frame number, centre x y, width, height, optional rotation |
| jouer | Sound name, volume from 0 to 1 |
| ecrire | Table name, index, value |
| `["lire", "map", index]` | Number stored in the table |
| `["angle", dy, dx]`, `["distance", dx, dy]`, `["borne", value, low, high]` | Angle, length, clamp |

`appui` is 1 while the button is held. `graine` is a number from 0 to 1 drawn
once per game.

Optional fields:

- `images`: pixel art with `largeur`, `hauteur`, a `palette` of up to 64 colours
  and `vues`. A frame is one string with one character per pixel, row by row.
  A dot is transparent, then `0-9`, `a-z`, `A-Z`, `-` and `_` pick the colour.
- `sons`: `onde` is `douce`, `ronde`, `carree`, `vive` or `souffle`. Each note is
  start, duration, first pitch, last pitch, volume.
- `tables`: lists of numbers, such as level maps.
- `fin`: closing sentences `gagne`, `perdu` and `gagne2`.
- `langue` and `langues`: the game’s own language, `fr` or `en`, and its
  sentences translated into the other one. French is the default.
- `trajet` and `couverture`: a recorded run that Discover replays, and the step
  of that run, at 60 per second, used as the cover.

To record a run, write a small robot next to the game.

```js
export default (step, values) =>
  step > 3600 ? null : values.get("x") < 480 ? "droite" : "action";
```

```sh
node programmes/essayer.mjs my-game.ricochet robot.mjs with-run.ricochet
```

It can also return `{ touches: "clic", px: 480, py: 270 }`. Visit every level
and reach the win within three minutes. `values.get` reads variables, not tables.
Copy a table number into a variable first if the robot needs it.

Add `couverture` after recording, in the new file, for example `"couverture": 600`
for the picture at ten seconds. Without a run in the same file, the game is
refused. Record again if you change the game.

## Limits

256 KiB per file. 256 variables, 8,192 program
elements, 32 levels deep, 30,000 operations and 512 drawings per frame, 24 lines
of text per frame and 100 characters per line. Up to 64 images of 256 pixels a
side, 96 frames and 262,144 pixels in all, the area of 24 full-screen images drawn per step, 32 sounds and 8,192 table numbers.
No external file, module or web address.
