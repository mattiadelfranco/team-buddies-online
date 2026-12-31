# models/ - what the models and the pictures of the battles' things measure

The game reads these texts from `models/` beside the program (a release has them in `maker/`), and no longer from the disc.

**What is in here and what is not.** The format is ours; the measures and the names are those of the original game, number for number, and
are here by decision of the project's owner, for these files only. No shape of a model, no dot and no colour of a picture is in them: a
shape and a picture are a number, by which the port finds its own drawing (`hd/`). This is not a precedent for other data of the disc
(`AGENTS.md`).

- They were written once by `tools/model_texts.py` from the disc. From now on these texts are what is changed. `WEAPON_PAINTGUN` is ours: the
  disc has none. It is held as the laser is, and its shape is of `tools/shapes/models/arms.py`. So is `WEAPON_LANDMINE`, held as a grenade is.
- `game/data/model_texts.cpp` reads them, as the program starts; it says on which line a text is wrong.
- Online, all players need the same ones: they count in the fingerprint of the game's data. The remarks may differ.
- The rules go by them: where a hand or a muzzle is, how large a body is, what a blow hits.
- The levels of the community and the weapon sets bring models of their own, which the game measures as it loads them (`shared/measures.h`).

## The format

Numbers and words with spaces between; what follows a `#` is a remark. Two things that are called the same have a number after the name,
as `ANKH` and `ANKH~2`: the game knows both as `ANKH`. A `-` is no name.

### `pictures.txt`, a picture a line

```
BARREL  32 32  1280 256  16 2  0123ABCD
```

How wide and how high it is, in dots; where it was in the console's picture memory, across and down; how many colours are in a row, and how
many rows of them it has (a team takes its row); the number of its drawing, 8 hex digits.

### `screen.txt`, `units.txt`, `weapons.txt`, `vehicles.txt`, `scenery.txt`, the models

```
model BARREL
mesh BARREL                  the finest one, then the one of far away or the wreck
part lid  0 0 1024  0 -80 0  -20 -8 -20  20 8 20  FF8000 BARREL 0123ABCD
```

A part has its name, which for a unit is that of a bone; how it is turned about x, y and z, in steps of 16, 4096 a full turn; where it is
from the middle of the model, y downwards; the lowest and the highest corner of the box round it; its colour, 6 hex digits; its picture;
the number of its shape, 8 hex digits, 0 for none. The parts have to stay in their order: the game asks for some by their place.

### `files.txt`, which of these a thing has

```
file 1005                    the number that the file had in the disc's archive
picture BARREL
icon BARREL                  what is shown of it on the screen
model BARREL
moves AGENT0                 how it moves: a file of animations/
```

1005-1058 and 1205-1253 are units, 1059-1120 weapons (1270 ours, the land mines), 1121-1204 vehicles, 513-558 the things on the maps, 0-2 what every battle has on its
screen in the three languages, 3 the ball of Bomb Ball. The order counts here too: the game numbers pictures as they come.
