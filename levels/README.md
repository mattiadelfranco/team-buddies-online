# levels/ - how the game's maps are laid out

A text for each map of the game, `map_<number>.txt`: the ground, what stands on it, the bases, where crates fall, the ways units go.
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

The names are those of the files on the disc. The battles read the maps that are theirs; the others are here for whoever makes a new
map from one. Story Mode has its own program, which reads them from the disc. Map 33, the lobby, is opened by nothing and has no text.

| Number | Name | Played in |
|---|---|---|
| 0 | BATTLEHILL | Death Match |
| 1 | THATSRUBBISH | the story |
| 2 | BOWWOWKAPOW | the story |
| 3 | PIGGYINTHEMIDDLE | the story |
| 4 | RONGBROS | the story |
| 5 | COUNTRYVILE | the story |
| 6 | QUARRELSOMEQUARRY | Death Match |
| 7 | ANILEATION | the story |
| 8 | SPHINXJINX | Death Match |
| 9 | CAMELSTRAIN | the story |
| 10 | WHORA | the story |
| 11 | FLOCKROCKINGBLEATS | Death Match |
| 12 | CAMOFLAGESABOTAGE | the story |
| 13 | NURSERYCRIMES | the story |
| 14 | EWEFIEND | the story |
| 15 | SUBZEROHERO | the story |
| 16 | HERDIEBIRDIE | the story |
| 17 | ICESCREAM | Death Match |
| 18 | KILLEMNSCARPA | the story |
| 19 | CHINESEBURN | the story |
| 20 | RETURNTOSENDER | the story |
| 21 | CHOCKSWAHEY | Death Match |
| 22 | MADMECHS | the story |
| 23 | INFLAMMABLECANNIBALS | the story |
| 24 | FUMBLEINTHEJUNGLE | the story |
| 25 | TEMPLETANTRUM | Death Match |
| 26 | INFORAPOUND | the story |
| 27 | ONYERBIKE | the story |
| 28 | GANGSTAR | the story |
| 29 | LAVAPALAVER | the story |
| 30 | BOSSANOVA | the story |
| 31 | SPACECITY | Death Match |
| 32 | TUTORIAL | the lessons |
| 34 | BOMCRAVENCOTTAGE | Bomb Ball |
| 35 | VIRTUALBRUTALITY | Domination |
| 36 | ANILEATION2 | Domination |
| 37 | CHINESEBURN2 | Domination |
| 38 | THERUNNINGLAMB | Capture |
| 39 | RADGEYGOOGOOCHOPPA | Capture |
| 40 | HOTDOGGIE | Capture |
| 41 | PORKSCRATCHIN | Capture |
| 42 | GOLFWAR | Bomb Ball |
| 43 | SLIPPERYPOP-SHOT | Bomb Ball |
| 44 | MIREMOAT | Bomb Ball |
| 45 | THATSRUBBISH2 | Domination |
