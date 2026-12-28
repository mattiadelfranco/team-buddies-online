# The .tbbuddy format (Buddy packs)

A `.tbbuddy` file changes how Buddies move and look in the **HD look** of the PC port. This page is the reference for whoever writes or
reads one: `tools/tbbuddy_pack.py` here and the game (`game/hd/buddies/buddy_pack.cpp`, `game/hd/buddies/buddy_pose.cpp`, `game/hd/buddies/buddy_skin.cpp`).

Format version: **1**.

A pack changes the picture only, unless an animation says that it [counts in the rules](#animations-that-count-in-the-rules). The
game goes on with its own poses, which its rules read too (a carried crate is where the palms are), so a battle plays out the
same with a pack and without, online too. Without the HD graphics (`hd_graphics`) such a pack does nothing. Nothing of the disc
is in one, and nothing in it runs as code.

## The archive

```
my-pack.tbbuddy                a zip archive (stored or deflated), at most 1 MB and 64 files
├── manifest.json              { "format": 1, "name": "Dancers", "author": "someone" }
├── animations.json            a list of 1 to 64 animations
├── skins.json                 a list of 1 to 32 skins
├── *.png                      the skins' pictures
└── *.tbht                     the skins' models
```

A pack has animations, skins or both. Any other file is left alone. Whatever is wrong in these refuses the whole pack, with a
line in the log (`buddies: ... not used: ...`).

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
| `rules` | `true`: it counts in the rules, not only in the picture: see below. Left out: `false` |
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

### Animations that count in the rules

With `"rules": true` an animation takes the place of the game's own move. A step of the rules goes by for each tick of its
`length`, so a Buddy is busy with a kick of 30 ticks for 30 steps, where the game's takes 5. It is seen without the HD graphics too.

- It is for `jump`, `kick`, `idle`, `order`, `brake`, `celebrate` and `victory`. It has no `loop`.
- A turn is rounded to 1/256 of a circle and a place to a whole number, as in the game's own poses.
- Parts left out go through the game's move in the same time.
- When nothing interrupts a move the game goes through it twice, its own too: the first time the Buddy is busy with it, the second
  it is free to do something else. An animation that ends where it began looks best.
- A kind of Buddy has as many different ones at once as the game has for that move: 2 for `jump`, 3 for `victory`, 4 for `idle`,
  1 for the others (a trooper's; other kinds may have fewer). They are taken in the order of the file.
- The lengths of all of them together are 700 ticks at most. In a battle there is room for 700 ticks too, and an animation with
  parts left out needs its length again for each group of kinds that move in a way of their own; what does not fit stays the
  game's move, with a line in the log.
- **Online those of the host's pack count, for everybody's Buddies.** The match starts once every player has them. Another
  player's own are only seen, on that player's team.

## A skin

```json
[
  {
    "buddies": ["trooper"],
    "picture": "clothes.png",
    "expressions": { "calm": "calm.png", "angry": "angry.png" },
    "worn": "commando"
  }
]
```

| Field | What it is |
| --- | --- |
| `buddies` | the kinds of Buddy that have it, by the names above. A kind has one skin at most |
| `picture` | what its body is painted with, over the port's own drawing |
| `expressions` | pictures of eyes and mouths, over `picture`: `calm`, `smirk`, `happy`, `focus`, `angry`, `scream`, `pain`, `sad`, `worry`, `laugh`, `cold`, `effort`, `sleep`, `ko`, and with shut eyes `calm_blink`, `smirk_blink`, `happy_blink`, `focus_blink` |
| `models` | 3D models in place of its body, hands or feet: see [Models](#models) |
| `worn` | `false`: nothing on its head and back; another kind's name: what that one wears; `true` or left out: its own |

All but `buddies` can be left out, though not all of them together. Hands and feet without a model stay the port's.

### Pictures

A PNG of 256x128, 512x256, 1024x512 or 2048x1024, 8 bits a channel, not interlaced. It is the body's surface unrolled: the
front in the middle, the back at the two sides, the top of the head along the upper edge.

- **Transparent**: the port's own drawing shows. A hole where the face is keeps the port's skin, eyes and mouth, with all
  their expressions.
- **Magenta** `#FF00FF`: the team's colour. **Dark magenta** `#800080`: the team's darker colour. Without either the Buddies of
  all teams look the same.
- Anything else is itself.

A pack's pictures, its models' too, are 16 million pixels at most together (eight of 2048x1024).

The graphics card lays the picture on the body as it is, a photo or fine writing too, in the game's light. Smooth edges are fine,
also between a team's colour and another. The larger the picture the closer one can look: on a screen of 1080 lines a Buddy is
about 100 pixels wide and shows a third of the picture's width, so 1024x512 is enough. A PNG with a palette is far smaller,
which counts online (256 KB for the whole pack).

Where the card cannot (`TB_HD_CARD=0`), a picture becomes areas of one colour, as small as 1/512 of its width: one with many
small colours loses some of them, then its small shapes.

An expression without a picture shows as `calm`'s when there is one, and one with shut eyes as the same with open eyes;
otherwise it is the port's. Where there is a picture the port's eyes and mouth are not drawn.

`python3 tools/tbbuddy_pack.py --template trooper clothes.png` writes the port's own picture of a kind, ready to paint over;
`--template trooper:angry angry.png` one of its expressions.

### Models

```json
[ { "buddies": ["cyborg"], "worn": false,
    "models": { "body": "robot.tbht", "right_hand": "claw.tbht", "left_hand": "claw.tbht", "right_foot": "boot.tbht", "left_foot": "boot.tbht" } } ]
```

A model takes the place of a part's drawing: `body`, `right_hand`, `left_hand`, `right_foot`, `left_foot`, all or some. The game
moves each part as it moves its own, so there are no bones and no animation in a model. Magenta in its picture is the team's
colour, as in a skin's.

- A body's model has no `picture` or `expressions` on it: its face is what its own picture shows. It still wears the kind's hat
  and things, unless `worn` says otherwise. In a vehicle what is below the opening is cut off.
- A hand has its fingers up and its thumb to +x, a left one is the same hand turned round; in the game a hand at rest hangs down.
- Up to 20000 triangles and a picture of up to 2048 pixels a side for each, and no point farther than 1000 from its middle (a Buddy
  is 417 high). Up to 36 Buddies are on a map: a few thousand triangles are plenty.
- A graphics card without a depth buffer for the HD look shows the skin's `picture`, or the port's drawing, instead.

`python3 tools/tbbuddy_model.py robot.glb robot.tbht body` makes one from a GLB (Blender's export) or an OBJ with a PNG, as high as the
port's own part (`--height`, `--scale`: another size). The bytes are those of a weapon's model, "A model with a picture on it" in
`docs/TBWEAPONS_FORMAT.md`; x is to the right of who looks at the Buddy's face, y up, z towards them. 0, 0, 0 is on the ground between the
feet for a body, on the ground under the ankle for a foot, in the middle of the palm for a hand.

## Using one

- `buddy_pack = <path to the file>` in `teambuddies.ini`, or the `TB_BUDDY` variable for one run.
- `python3 tools/tbbuddy_pack.py <folder> <out.tbbuddy>` packs a folder with these files; `--check <file.tbbuddy>` reads one
  back.
- Offline all Buddies show in the pack of this PC. **Online** each player's team shows in that player's pack: the packs go round
  in the waiting room, up to 256 KB each (a larger one is seen on its own PC alone). Computer teams keep the port's own looks. Who
  plays without the HD graphics neither gets nor sees them. A pack that is refused or late (15 seconds after START) is left out;
  the battle is the same. Only the host's animations that count in the rules are waited for and needed, without the HD graphics too.
