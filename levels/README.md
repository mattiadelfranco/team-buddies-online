# levels/ - how the maps of the battles are laid out

A text for each of the game's maps that has battles, `map_<number>.txt`: the ground, what stands on it, the bases, where crates fall, the ways units go.
The game reads them from `levels/` beside the program, or from `maker/` in a release, instead of from the disc.

**What is in here and what is not.** The format is ours; the layouts are those of the original maps, number for number, and are here by
decision of the project's owner, for these files only. No picture, colour, model, sound, script or text of the game is in them: a map's
pictures and models are only named or numbered, and come from the player's own disc (`converter/level_pictures.h`). The rules of a
mission and the times at which crates fall are not here either. This is not a precedent for other data of the disc (`AGENTS.md`).

- They were written once by `tools/level_texts.py` from the disc. From now on these texts are what is changed.
- `game/data/level_text.cpp` turns a text into the files that a battle reads; it says on which line a text is wrong.
- Online, all players need the same texts: they count in the fingerprint of the game's data. A change to one needs a new `PROTO`.
- The maps of the community are something else: `.tbmap` packages (`docs/TBMAP_FORMAT.md`), which keep the files of a level as they are.

## The format

Lines of words with spaces between; `#` begins a comment line. First `TBLEVEL 1`, the `name`, the `squares` (wide, deep), then sections. One that is
missing is empty. The files say above each section what its lines are; this is what they share:

- **Places** are counted in the level's own units: `[things]` and `[vehicles]` have 8 to a square, with z from the far side; most others
  512 to a square from the middle of the map; `[ground]`, `[areas]`, `[crate zones]` and `[tunnels]` count half squares from the near corner.
- **`[squares]`** has a word for each square, as `17c`: picture 17 of `[pictures]`, lying as the letter says. The letters a to h are the four
  turns, each as it is and mirrored (`TURNS` in `level_text.cpp`).
- **`[crate zones]`**: the order of the places counts, since one is drawn by chance.
- **`[edges]`** and **`[outlines]`** belong together: an edge names the outline round its land.

What can be worked out is not written: distances between points, the fold of a square (only the exceptions, `[folds]`), numbers that are
the same on every map.

## The maps

Those with battles, 20 of the disc's 46 (`BATTLE_MAPS` in `converter/game_data.h`). The others are the story's alone and are not here. The names
are those of the files on the disc.

| Number | Name |
|---|---|
| 0 | BATTLEHILL |
| 6 | QUARRELSOMEQUARRY |
| 8 | SPHINXJINX |
| 11 | FLOCKROCKINGBLEATS |
| 17 | ICESCREAM |
| 21 | CHOCKSWAHEY |
| 25 | TEMPLETANTRUM |
| 31 | SPACECITY |
| 34 | BOMCRAVENCOTTAGE |
| 35 | VIRTUALBRUTALITY |
| 36 | ANILEATION2 |
| 37 | CHINESEBURN2 |
| 38 | THERUNNINGLAMB |
| 39 | RADGEYGOOGOOCHOPPA |
| 40 | HOTDOGGIE |
| 41 | PORKSCRATCHIN |
| 42 | GOLFWAR |
| 43 | SLIPPERYPOP-SHOT |
| 44 | MIREMOAT |
| 45 | THATSRUBBISH2 |
