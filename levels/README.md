# levels/ - the game's maps and their rules

- `map_<number>.txt`, a text for each map of the game: the ground, what stands on it, the bases, the ways units go, where crates and
  power-ups fall and when.
- `rules_<number>.txt`, a text for each battle and mission: who wins and who loses, and what happens meanwhile.

The game reads them from `levels/` beside the program, or from `maker/` in a release, instead of from the disc.

**What is in here and what is not.** The format is ours; the layouts and the rules are those of the original game, number for number,
and are here by decision of the project's owner, for these files only. No picture, colour, model, sound or word of the game is in them.
What the ground shows has names of ours (`shared/ground/known_tiles.inc`), and the ground is drawn from those with colours of ours; the
things on it are only named or numbered, and what the game needs of them comes from the player's own disc (`converter/level_things.h`).
Where a rule shows a message, its text has the message's number. This is not a precedent for other data of the disc (`AGENTS.md`).

- They were written once by `tools/level_texts.py` from the disc. From now on these texts are what is changed.
- `game/data/level_text.cpp` and `rules_text.cpp` turn a text into the files that a battle reads; they say on which line a text is wrong.
- Online, all players need the same texts: they count in the fingerprint of the game's data. A change to one needs a new `PROTO`.
- The maps of the community are something else: `.tbmap` packages (`docs/TBMAP_FORMAT.md`), which keep the files of a level as they are.

## The format

Lines of words with spaces between; `#` begins a comment line.

### A map

First `TBLEVEL 1`, the `name`, the `squares` (wide, deep), then sections. One that is
missing is empty. The files say above each section what its lines are; this is what they share:

- **Places** are counted in the level's own units: `[things]` and `[vehicles]` have 8 to a square, with z from the far side; most others
  512 to a square from the middle of the map; `[ground]`, `[areas]`, `[crate zones]` and `[tunnels]` count half squares from the near corner.
- **`[pictures]`** names what the squares show, a line each: `rock_04.3` is the fourth picture of rock in the third of its colourings.
- **`[squares]`** has a word for each square, as `17c`: picture 17 of `[pictures]`, lying as the letter says. The letters a to h are the four
  turns, each as it is and mirrored (`TURNS` in `level_text.cpp`).
- **`[crate zones]`**: the order of the places counts, since one is drawn by chance.
- **`[edges]`** and **`[outlines]`** belong together: an edge names the outline round its land.

What can be worked out is not written: distances between points, the fold of a square (only the exceptions, `[folds]`), numbers that are
the same on every map.

### The rules

First `TBRULES 1`; then, when there is one, the `time` until the end in thousandths of a second, the sensor whose count is `shown` on the
screen and out of how many, and `powerups off` where none comes by itself. A map can have more than one of these files, a type of battle
each: the table below says which.

- **A sensor** measures one thing: `alive` (units of some types, or teams with somebody left), `inside` the same in its zones, `taken` a zone
  taken by the team alone in it, `goal` one of Capture's pens or Bomb Ball's goals, `health` and `temperature` zones that change those, `clock`
  thousandths of a second, `items`, `riding` units in vehicles. A `counter` has only what rules add to it. `2a` is not team 2 but its
  animals. A sensor with `switch 0` is off; rules raise and lower the switch.
- **A rule** is done once, when everything after `when` holds and its objects and vehicles are destroyed; `ready` makes a rule, itself
  too, able to be done again. `do` changes a sensor or shows a message. With `switch on`, `switch off` and `paint` its objects are not
  to be destroyed: they are what is switched on or off, or painted in the colour of the team that has the zone.
- **An object** or a crate zone is the one nearest to the place, so what is moved on the map has to be moved here too.
- **An ending** says which teams win or lose, and when. `opens` and `missions`: what a won mission opens, and after which others.
- Types of units and vehicles, toys and messages are the game's own numbers.

The level editor shows the same rules as sentences; its `docs/FORMATS.md`, "Mission script", says what each number does in the game.

## The maps

The names are those of the files on the disc. The battles read the maps that are theirs; the others are here for whoever makes a new
map from one. Story Mode has its own program, which reads them from the disc. Map 33, the lobby, is opened by nothing and
has no text; its rules are 41.

| Number | Name | Played in | Rules |
|---|---|---|---|
| 0 | BATTLEHILL | the story, Death Match | 00, 01 |
| 1 | THATSRUBBISH | the story | 02 |
| 2 | BOWWOWKAPOW | the story | 03 |
| 3 | PIGGYINTHEMIDDLE | the story | 04 |
| 4 | RONGBROS | the story | 05 |
| 5 | COUNTRYVILE | the story | 06 |
| 6 | QUARRELSOMEQUARRY | the story, Death Match | 07, 08 |
| 7 | ANILEATION | the story | 09 |
| 8 | SPHINXJINX | the story, Death Match | 10, 11 |
| 9 | CAMELSTRAIN | the story | 12 |
| 10 | WHORA | the story | 13 |
| 11 | FLOCKROCKINGBLEATS | the story, Death Match | 14, 15 |
| 12 | CAMOFLAGESABOTAGE | the story | 16 |
| 13 | NURSERYCRIMES | the story | 17 |
| 14 | EWEFIEND | the story | 18 |
| 15 | SUBZEROHERO | the story | 19 |
| 16 | HERDIEBIRDIE | the story | 20 |
| 17 | ICESCREAM | the story, Death Match | 21, 22 |
| 18 | KILLEMNSCARPA | the story | 23 |
| 19 | CHINESEBURN | the story | 24 |
| 20 | RETURNTOSENDER | the story | 25 |
| 21 | CHOCKSWAHEY | the story, Death Match | 26, 27 |
| 22 | MADMECHS | the story | 28 |
| 23 | INFLAMMABLECANNIBALS | the story | 29 |
| 24 | FUMBLEINTHEJUNGLE | the story | 30 |
| 25 | TEMPLETANTRUM | the story, Death Match | 31, 32 |
| 26 | INFORAPOUND | the story | 33 |
| 27 | ONYERBIKE | the story | 34 |
| 28 | GANGSTAR | the story | 35 |
| 29 | LAVAPALAVER | the story | 36 |
| 30 | BOSSANOVA | the story | 37 |
| 31 | SPACECITY | the story, Death Match | 38, 39 |
| 32 | TUTORIAL | the lessons | 40 |
| 34 | BOMCRAVENCOTTAGE | Bomb Ball | 42 |
| 35 | VIRTUALBRUTALITY | Domination | 43 |
| 36 | ANILEATION2 | Domination | 44 |
| 37 | CHINESEBURN2 | Domination | 45 |
| 38 | THERUNNINGLAMB | Capture | 46 |
| 39 | RADGEYGOOGOOCHOPPA | Capture | 47 |
| 40 | HOTDOGGIE | Capture | 48 |
| 41 | PORKSCRATCHIN | Capture | 49 |
| 42 | GOLFWAR | Bomb Ball | 50 |
| 43 | SLIPPERYPOP-SHOT | Bomb Ball | 51 |
| 44 | MIREMOAT | Bomb Ball | 52 |
| 45 | THATSRUBBISH2 | Domination | 53 |
