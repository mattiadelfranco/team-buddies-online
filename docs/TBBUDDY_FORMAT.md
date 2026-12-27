# The .tbbuddy format (Buddy packs)

A `.tbbuddy` file changes how Buddies move in the **HD look** of the PC port. This page is the reference for whoever writes or
reads one: `tools/tbbuddy_pack.py` here and the game (`runtime/buddy_pack.cpp`, `runtime/buddy_pose.cpp`).

Format version: **1**.

A pack changes the picture only, on the PC that has it. The game goes on with its own poses, which its rules read too (a
carried crate is where the palms are), so a battle plays out the same with a pack and without, online too. Without the HD
graphics (`hd_graphics`) a pack does nothing. Nothing of the disc is in one, and nothing in it runs as code.

## The archive

```
my-pack.tbbuddy                a zip archive (stored or deflated), at most 1 MB and 64 files
├── manifest.json              { "format": 1, "name": "Dancers", "author": "someone" }
└── animations.json            a list of 1 to 64 animations
```

Any other file is left alone: room for later formats (looks, faces). Whatever is wrong in the two refuses the whole pack,
with a line in the log (`buddies: ... not used: ...`).

## An animation

```json
[
  {
    "buddies": ["trooper", "medic"],
    "for": "still",
    "length": 40,
    "parts": {
      "right_hand": [ { "at": 0, "move": [30, 220, 0] }, { "at": 20, "move": [110, 200, 0] } ],
      "body": [ { "at": 0, "turn": [0, 0, -6] }, { "at": 20, "turn": [0, 0, 6] } ]
    }
  }
]
```

| Field | What it is |
| --- | --- |
| `for` | what the Buddy does while it plays: see below |
| `buddies` | the kinds of Buddy that have it; left out: all. `trooper`, `commando`, `ninja`, `medic`, `stealth`, `super`, `cyborg`, `eskimo`, `legionnaire`, `farmer`, `shepherd`, `yeti`, `lifeguard`, `tarzan`, `hiker`, `hostage`, `scientist`, `alien` |
| `length` | how long it is, 1 to 1500 ticks, 25 a second offline |
| `loop` | `true`: it starts again at its end, going from its last keys to its first; `false`: it stays at its last keys. Left out: `true` for `still` and `walk` |
| `parts` | the keys of each part it moves: `body`, `right_hand`, `left_hand`, `right_foot`, `left_foot`. A part left out moves as in the game |

Several animations for the same move and kind: one of them is picked each time.

### Keys

1 to 64 for a part, in the order of `at`, from 0 to `length`. Between two keys the part goes smoothly from one to the
other; it slows down at each. `move` and `turn` start from where the part is on a Buddy that stands, and are `[0, 0, 0]`
when left out.

- `move`: `[to its right, up, forward]`, -1000 to 1000. A Buddy is about 420 high; a hand at rest is 190 to its side, 300 up and 35
  forward.
- `turn`: degrees, -720 to 720: `[forward, to its right, over onto its right side]`.

### Moves

| `for` | When | Its time |
| --- | --- | --- |
| `still` | it stands and does nothing | its own |
| `walk` | it walks | one length is one round of the game's steps, however fast it goes |
| `idle`, `lookout` | it has stood for a while | its own |
| `jump`, `kick`, `order`, `brake` | short moves | stretched over the game's own move |
| `celebrate`, `victory`, `defeat` | the start and the end of a battle | its own |

An animation begins and ends over 8 pictures of the game's 50 a second.

What the game decides stays the game's:

- while a Buddy holds a weapon or carries a crate its hands are where the game has them, so that what it holds stays in them;
- in a vehicle or at a turret, frozen or dying, it moves as in the game;
- the characters of maps and missions are not changed.

## Using one

- `buddy_pack = <path to the file>` in `teambuddies.ini`, or the `TB_BUDDY` variable for one run.
- `python3 tools/tbbuddy_pack.py <folder> <out.tbbuddy>` packs a folder with the two files; `--check <file.tbbuddy>` reads one
  back.
- Each player sees the pack of their own PC.
