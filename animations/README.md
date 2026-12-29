# animations/ - how the units, the weapons in their hands and the vehicles that walk move

The game reads these texts from `animations/` beside the program (a release has them in `maker/`), and no longer from the disc.

**What is in here and what is not.** The format is ours; the poses and the moves are those of the original game, number for number, and are
here by decision of the project's owner, for these files only. No model, picture or sound of the game is in them. They are all in this
folder, so that they can be changed or replaced without touching the code. This is not a precedent for other data of the disc (`AGENTS.md`).

- They were written once by `tools/animation_texts.py` from the disc. From now on these texts are what is changed.
- `game/data/animations.cpp` reads them, as the program starts; it says on which line a text is wrong.
- Online, all players need the same ones: they count in the fingerprint of the game's data. The remarks may differ.
- The animations of a Buddy pack are something else: `docs/TBBUDDY_FORMAT.md`.

## The format

Lines of whole numbers and words with spaces between; what follows a `#` is a remark.

### A file of poses, as `AGENT0.txt`

```
poses 460                    how many each bone has, from 0 on
bone bone_back               a bone, and then a line for each of its poses:
1040 16 3072 0 -90 1         how it is turned about x, y and z, 4096 a full turn; where it is, x, y and z from the middle of the unit
```

y grows downwards: the feet are near 0, the eyes of a Buddy at -354. The bones have to stay as many as they are and in their order: the
models have the same. A move that goes on after the last pose stays in that one (some do: they were made for poses the disc does not have).

- `AGENT0` is the Buddies'; the remark at the top of the others says whose they are.
- `WEAP_1` to `WEAP_14`, the ways to hold a weapon, and `MECH` and `BADDIE_BOSS`, the vehicles that walk: which of their poses are which move
  is in the code (`game/battle/models/types_poses.cpp`, `vehicles_walker.cpp`, `vehicles_boss.cpp`), so they need to keep as many.

Bones count for the rules too: where a hand is says where a crate is held and what a blow hits.

### `moves.txt`

For each type of unit, which poses its moves go through:

```
unit 0 AGENT19 buddy         the type, whose poses, and the sort of body: buddy, animal or other
walk 0 4 15 19 own 1         a walk: the first pose, the first and the last of those that come round, the last
kick 40 48 buddy 0           any other move: the first and the last pose
unit 6 like 1                a type that moves as the Buddies do
```

`own` are the poses of the unit's own file, `buddy` those of `AGENT0`. The last number adds up what else is known of the move: of a walk
16 is one of the second sort, unless it has the 1; of the others 2048 is a move that repeats. The order counts: the game asks for "the
second kick". Units have several of a sort, and one is drawn by chance.
