# The .tbweapons format (weapon sets)

A `.tbweapons` file is one weapon set for the PC port: the author's own numbers for the game's weapons and for the
shots they fire, and for how the weapons look. It stands on its own, apart from any level: the game plays the battles the launcher starts on this PC with the set
the settings name. This page is the reference for whoever writes or reads one: `tools/tbweapons_pack.py` here and the
game (`game/battle/weapons/weapon_set.cpp`).

Format version: **1**.

Nothing of the disc is in a set: it holds only the numbers it changes, by name. The game starts from the tables on
the player's own disc (`WEAPONS.BIN` and `PROJECTILES.BIN` of the config bundle in BUDDIES.DAT) and puts the set's
numbers in their place when it reads a weapon or a shot for a battle. Nothing in a set runs as code.

## The archive

```
my-set.tbweapons               a zip archive (stored or deflated), at most 1 MB
├── manifest.json              what the set is
└── weapons.json               the numbers it changes
```

Any other file is left alone: room for later formats (icons, models, sounds).

## manifest.json

```json
{ "format": 1, "name": "Heavy bazookas", "author": "someone" }
```

`format` must be 1. `name` (at most 64 bytes are kept) is what the log shows; `author` is free.

## weapons.json

```json
{
  "weapons": { "15": { "start_ammo": 200, "ammo_per_shot": 1 } },
  "shots":   { "9":  { "damage": 30, "blast_radius": 900 } }
}
```

`weapons` is keyed by the weapon's number in `WEAPONS.BIN` (0 to 88), `shots` by the shot's number in
`PROJECTILES.BIN` (0 to 81). A weapon or a shot that is not named, and a field that is not named, stays the
game's. Every value is a whole number in the field's range; a name or a value outside this page refuses the whole
set, with a line in the log (`weapons: ... not used: ...`).

Times are in game ticks, 25 a second. Angles count 4096 to a full turn. Distances are the game's own units.

### A weapon's fields

| Field | Range | What it is |
| --- | --- | --- |
| `start_ammo` | 0 to 9999 | ammunition it comes with |
| `ammo_per_shot` | 0 to 9999 | ammunition a shot takes |
| `ticks_between_shots` | 0 to 2000 | time between two shots of a burst |
| `pause_after_burst` | 0 to 2000 | time after a burst |
| `spread` | 0 to 4096 | how far a shot may leave the aim |
| `shots_per_burst` | 0 to 1000 | shots in a burst |
| `ai_range` | 0 to 32767 | how far the computer's Buddies use it from |
| `launch_speed` | 0 to 32767 | the shot's speed as it leaves |
| `launch_elevation` | -4096 to 4096 | the angle it leaves at, upwards |
| `shot` | 0 to 85 | the shot it fires |
| `lock_min_distance`, `lock_max_distance` | 0 to 32767 | how near and how far the aim locks |
| `shots_per_trigger` | 1 to 16 | shots that leave at once (a shotgun's pellets) |
| `fire_on_release` | 0 or 1 | it fires when the button is let go |
| `recoil` | 0 to 511 | how hard it pushes its Buddy back |
| `ai_value`, `ai_distance` | 0 to 32767 | how much the computer wants it, and from how far it likes to use it |
| `sounds_like` | 0 to 88 | the weapon whose sounds this one has: its shot, the sound that lasts while it fires, its hit |
| `lasting_sound` | 0 or 1 | 1: its sound goes on while it fires and fades when it stops (a flame thrower's); 0: one sound a shot |
| `upgraded` | 0 or 1 | 1: its shots are marked as those of an upgraded weapon |
| `thrown` | 0 or 1 | 1: its shots leave the way grenades do, at the weapon's own angle (`launch_elevation`) whatever the aim's height |
| `model_folder` | 0 to 61 | the folder of the game's files it looks like: its model in hand, its Buddy's poses, its toy's files. A weapon's own is the first number of its record; the game uses no weapon for folders 1, 5 (a bow), 8, 22, 26, 57 and 61 |

### A weapon's colours

A set is played with the **HD graphics** alone (the setting `hd_graphics`): there every weapon is a drawing of the port's
own, in flat colours, and a set can give it other ones.

```json
{ "weapons": { "15": { "hd_colors": { "DE2A1E": "1E6BDE", "F6CF12": "3BE05A" } } } }
```

`hd_colors` names up to 32 colours of the weapon's drawing, each as six hex digits (`RRGGBB`), and the colour each
becomes. Every part of the drawing in that colour changes: in hand, on the back, on the ground. A colour the drawing does
not have changes nothing; the parts in a team's colour stay the team's. The colours a drawing has are in `hd/hd_arms.dat`
(`tools/hd_arms.py` packs it). They change the picture only, not the battle.

### A weapon's own model

```json
{ "weapons": { "15": { "hd_models": { "0563BC16": "FrxjBQAA..." } } } }
```

`hd_models` puts drawings of the set's own in place of the port's HD drawings of the weapon: up to 8, each named by the
hash of the game's mesh it stands for (eight hex digits, as `hd/hd_arms.dat` has it: a weapon has one mesh in hand, and may
have others on the back and for its shot) and given as base64, at most 192 KB. A drawing is a record of `hd/hd_arms.dat`
(`game/hd/models/hd_arms.cpp` reads it): flat colours, corners, and its faces in a tree that orders them from any side. It lies in
the mesh's own axes, so the game moves it as it moves the weapon. `python3 tools/hd_arm_obj.py model.obj <hash>` makes one
from a Wavefront OBJ file, a part in one colour for each material, laid where the port's drawing lies; with
`--texture picture.png` it paints the model with a picture by the OBJ's texture coordinates, its faces cut into small ones
in the picture's colours. `hd_colors` applies to it too. A drawing the game cannot read leaves the port's own, with a line in the log. Picture only, as the colours.

### A model with a picture on it

```json
{ "weapons": { "15": { "hd_textured": { "0563BC16": "VEJIVAEA..." } } } }
```

`hd_textured` gives the weapon a model with a real picture on it: up to 8, each named by the hash of the mesh as in
`hd_models` and given as base64, at most 192 KB with its picture. Its faces need no order and there is no limit on them but
that size: a round bazooka of 2424 triangles with a picture of 512 x 512 in 64 colours is 42 KB. Online the whole
`weapons.json` has to stay within 1 MB.

`python3 tools/hd_textured_obj.py model.obj picture.png <hash>` makes one from a Wavefront OBJ file with texture coordinates
and a PNG (8 bits a channel, not interlaced, 1024 pixels a side at most), laid where the port's drawing lies. What is
see-through in the picture by more than half is a hole.

A graphics card without a depth buffer for the HD look cannot draw it, nor can this game when the bytes are damaged (a line
in the log says why): then the weapon is as `hd_models` has it, if the set gives that too, or as the port draws it.
`hd_colors` does not change it, and it has no team's colour. A turret's parts do not take one.

The bytes, little-endian, without gaps (`game/hd/models/hd_textured.cpp` reads them):

| Bytes | What |
| --- | --- |
| 4 | `TBHT` |
| 2 | version: 1 |
| 2 | flags: 1 a black line around it, as the port's drawings have; the others 0 |
| 1 | how light a face is where it is turned away from the light, of 255 |
| 1 | how often the picture lies side by side, at least 1 |
| 2 | 0 |
| 4, 4, 4 | how many points, how many corners (three for each triangle), how many bytes of picture |
| 12, 12 | the lowest corner of the box it lies in and the box's size, as floats, in the mesh's own axes |
| 14 for each point | its place in the box (3 of 2 bytes, 65535 the far side), its normal (3 signed bytes, 127 is one), 0 (kept for models that bend), its place in the picture from the top left (2 signed of 2 bytes, 32767 is as many pictures as lie side by side) |
| 2 for each corner | its point's number; 4 bytes with more than 65536 points |
| the rest | the picture, a PNG |

`sounds_like`: which sound variant plays is drawn from the game's
random numbers, so a set with other sounds may play a battle out differently, the same on every machine.

### A shot's fields

| Field | Range | What it is |
| --- | --- | --- |
| `class` | 1 to 7 | 1 a beam or jet, 2 flies straight, 3 thrown with a fuse, 4 seeks its target, 6 frees other shots, 7 a patch on the ground |
| `damage` | 0 to 255 | what a hit takes |
| `blast_radius` | 0 to 32767 | how far the blast reaches; under 65 only what it hits |
| `fuse_ticks` | -30 to 32767 | time until it goes off; -30 none |
| `range` | 0 to 32767 | how far it flies |
| `acceleration`, `max_speed` | see the code | its speed |
| `gravity`, `bounce` | see the code | how it falls and bounces |
| `seek_slowdown`, `seek_turn` | 0 to 32767 | of a seeking shot: the speed it loses in a step while it follows, and the angle its path can turn by in a step. Their first names, still read, are `homing_turn` (the slowdown) and `homing_speed` (the turn) |
| `seek_distance`, `seek_cone`, `retarget_ticks` | see the code | how a seeking shot finds a target |
| `temperature` | -32768 to 32767 | above 0 it burns, below 0 it freezes |
| `knockback` | 0 to 511 | how hard it pushes what it hits |
| `child_shot`, `child_count` | 0 to 85, 0 to 8 | the shots it frees when it goes off, and how many |
| `model_like` | 0 to 81 | the game's shot whose model it is drawn as while it flies. A new shot without it has the model of the shot it is `like`. When no weapon of the battle has that model in its folder, the game adds to the battle a weapon of its own that fires that shot, which no crate gives |
| `trail_like`, `launch_effect_like`, `end_effect_like` | 0 to 81 | the shot whose effect it has: what it leaves behind as it flies, what shows where it leaves the weapon, what shows where it ends. The game picks the three by the shot's number. Without `trail_like` a shot with a `model_like` flies with the trail of that one: some of the game's shots have no model and are nothing but their light |

A shot whose children lead back to it refuses the set.

### New weapons, shots and toys

A set can add weapons of its own, which take the place of none of the game's: up to 4 new weapons (numbers 89 to 92), 4
new shots (82 to 85) and 4 new toys (180 to 183).

```json
{
  "weapons": { "89": { "like": 15, "shot": 82, "start_ammo": 40, "hd_colors": { "DE2A1E": "1E5ADE" } } },
  "shots":   { "82": { "like": 9, "damage": 40 } },
  "toys":    { "180": { "weapon": 89, "icon": 37, "name_en": "BLUE BAZOOKA", "name_it": "BAZOOKA BLU" } }
}
```

| Field | Range | What it is |
| --- | --- | --- |
| `like` (a new weapon) | 0 to 88 | the game's weapon it starts as: every number of its record, its folder of files (model in hand, poses, the model of its shot), its sounds, whether it is thrown, upgraded, and has a sound that lasts. Needed. The other fields change it from there |
| `like` (a new shot) | 0 to 81 | the game's shot it starts as: every number of its record, its class, its three effects. Needed |

- A new toy needs `weapon` (or `powerup`, or `vehicle`, below) and `name_en`; a language left out has the English name. A level gives it in its crates by
  its number (`crates` and `hidden` of [TBMAP_FORMAT.md](TBMAP_FORMAT.md)): the weapon is in the battle only when a
  toy of the battle is it.
- `shot`, `child_shot` and a toy's `weapon` can name a new one. The game keeps the new ones at places its tables have
  and no battle of the disc uses (weapons 29, 34, 35, 47; shots 35, 44, 45, 71; toys 36, 45, 49, 55): those numbers
  themselves are refused in a set.
- A new weapon that fires the game's own shot of the weapon it is like looks and sounds as that one in every way.
  A new shot does too: what the game's code ties to a shot's number (the smoke of a rocket, the line of light of a pulse
  rifle, whom a shot spares) follows the shot it is `like`, or the shot of `model_like`, `trail_like`,
  `launch_effect_like` and `end_effect_like` for what is seen of it.
- A weapon's `hd_models` and `hd_textured` are for the model of its shot too, by that mesh's hash: a rocket, a grenade
  or a shell in flight is drawn as the set has it for the weapon that fired it, in place of the shape the HD look
  draws for those (`game/hd/effects/hd_effect.cpp`). Without one the shot is that shape, whatever `hd_colors` says.
- Two weapons with one folder are told apart in a Buddy's hands, where each has its own HD look; on the ground they
  have the game's.

### New vehicles

`"vehicles"`, beside `"weapons"`: vehicles of the set's own, which take the place of none of the game's 84. Up to 64,
numbered one after the other from 84.

```json
{
  "vehicles": { "84": { "like": 0, "top_speed": 7000, "health": 300, "weapon": 89 } },
  "toys":     { "180": { "vehicle": 84, "name_en": "FAST TANK", "name_it": "CARRO VELOCE" } }
}
```

A vehicle is in a battle when a toy of the battle is it, or when a level places it
([TBMAP_FORMAT.md](TBMAP_FORMAT.md)). It starts as the game's vehicle `like` names and stays that one in all that is not a
field here: its model, seats and guns, how it moves, its other sounds, how the computer drives it.

| Field | Range | What it is |
| --- | --- | --- |
| `like` | 0 to 77, 83 | the game's vehicle it starts as, by its number in `VEHICLES.BIN`. Needed |
| `weapon`, `second_weapon` | 0 to 92 | the weapons of its two guns, by their numbers in `WEAPONS.BIN` or a new one's. Of a vehicle that has no such gun the field is left aside |
| `top_speed`, `reverse_speed` | 64 to 16383, 0 to 16383 | how fast it goes, forwards and backwards (the game's: up to 9557 and 5461) |
| `acceleration`, `reverse_acceleration` | 64 to 600000, 0 to 600000 | how soon it gets there (the game's: up to 291271) |
| `braking` | 0 to 600000 | how hard it brakes |
| `slowing` | 0 to 600000 | how soon it slows down with no button held |
| `steering`, `steering_return` | 0 to 1000000 | how fast it turns, or its wheels do; how fast the wheels go back |
| `wheel_angle` | 0 to 1024 | how far the wheels turn, 4096 to a circle |
| `turn_acceleration`, `turn_speed` | 0 to 36000, 0 to 2000000 | of hover tanks, saucers and walkers: how soon and how fast they turn |
| `health` | 1 to 9999 | how much damage it takes (the game's: 50 to 800) |
| `stealth` | 0 or 1 | 1: it goes out of sight as the stealth tanks do |
| `blast_damage`, `blast_radius` | 0 to 255, 0 to 32767 | what its explosion takes, and how far it reaches |
| `engine_like` | 0 to 77, 83 | the game's vehicle whose engine it sounds as |
| `hd_hull`, `hd_panel` | "RRGGBB" | the HD look's colour of its hull, and the second colour some vehicles have. Without `hd_panel` a hull of another colour has a darker shade of it where the picture shows no second colour. A turret, which the port draws itself, keeps its own |
| `hd_textured` | up to 8 models | models of the set's own for its parts, below |

The model of a vehicle is in parts: a hull, its wheels or tracks, its gun. `hd_textured` puts a model with a picture on it
(above, "hd_textured" of a weapon) in the place of any of them, named by the hash of the part's mesh. It moves as that part
does: wheels turn, a gun aims. The parts that are not named stay as they are, and so do all of them where the graphics card
has no depth buffer. What the vehicle bumps into, and where a shot hits it, does not change with its look.

With `TB_HD_DUMP=1` the log has a line for each part of the vehicles on screen, `hd: vehicle 14 mesh 1234ABCD box
-90,-200,-300,40,200,310`: its hash and where its mesh lies (a new vehicle's have the number of the one it is like).
`python3 tools/hd_textured_obj.py model.obj picture.png 1234ABCD --box=-90,-200,-300,40,200,310` makes the model from an OBJ
file and a PNG, or from a GLB, laid in that box.

### A toy's fields

`"toys"`, beside `"weapons"` and `"shots"`: the toys that crates make, by the toy's number (0 to 179, or a new one's).
Only a toy that is a weapon or a vehicle in the game can be changed, to another of its kind; the others are left as they are.

| Field | Range | What it is |
| --- | --- | --- |
| `weapon` | 0 to 92 | the weapon the toy is |
| `vehicle` | 0 to 77, 83, a new one's | or the vehicle it is |
| `icon` | 36 to 62, a vehicle's 8 to 35 | its picture, among the game's pictures of weapon or vehicle toys. A new toy that is a vehicle and has none gets that of the vehicle it is like |
| `icon_png` | base64 of a PNG, 64 x 64 pixels, at most 16 KB | its own picture, with its transparency: the HD look draws it wherever it draws the toy (what a pad is making, over the pad, a Buddy's stored toy). 8 bits a channel, or a palette; not interlaced |
| `powerup`, `like` | see [POWERUPS.md](POWERUPS.md) | instead of a weapon, the toy gives one of the set's power-ups (`"powerups"`), with the picture of one of the game's |
| `name_en`, `name_it`, `name_es` | 1 to 28 plain letters, digits or signs | its name in the game's three languages; a language left out keeps the game's name |


## The crates of a battle: `crates`

`"crates"` in `weapons.json` says what each pile of crates builds, and `"name"` what the launcher calls the whole: six pairs or twelve,
in this order: 1 crate, 2 side by side, 2 stacked, 4 in a square, 4 as a wall, 8 in a cube. The first of a pair is from red
crates alone, the second with a mega crate among them: a toy, 0 to 183, or -1 for what the battle would build anyway.
The six pairs after those are for the piles that only a level's pads of 3 x 3 squares hold (`pad_size`, [TBMAP_FORMAT.md](TBMAP_FORMAT.md)):
3 side by side, 3 x 1 two high, 3 x 2, 3 x 2 two high, 3 x 3, 3 x 3 two high; on other maps they are not used. The game
starts its teams with what the red piles 1, 3 and 5 build, so the first must be a weapon and the other two Buddies. The recipes
are used only in a battle set to them (toys 26 on the launcher's link), and never in a level that has a set of its own.

The launcher's **sets** are this on its own, a `.tbset` file in `weapons/` beside the `.tbweapons` it names:

```json
{"format": 1, "name": "My set", "crates": [["my-gatling-gun.tbweapons#180", 112], [39, 113], [28, 104], [40, 114], [30, 106], [2, 3]]}
```

`"file#toy"` is a toy of that file, by its number there; the game reads the files named, gives their new toys numbers that
don't meet, and makes one `weapons.json` of it all. A toy of a file that is gone counts as -1.

## Using one

- Several sets can be on at once: `weapon_set` in `teambuddies.ini` (and `TB_WEAPONS`) takes file names separated by
  `;`, and a name without a folder is a file of `weapons/` beside the game, where the launcher keeps them. The game
  makes one set of them: the new weapons, shots, toys and vehicles of each file get the next free numbers in the order
  of the list (a battle has room for four new weapons in all: a file that needs more than are left is not used, with a
  line in the log), and a number of the game's that two files change has the later file's fields over the earlier one's.
- When the set has no `crates` of its own: in a battle with the player's set, or online the host's, the new weapons come from the battle's piles of crates that
  build a weapon: the first from two crates side by side, the second from four in a square, the third and the fourth
  from those piles with a mega crate among them. One crate and the Buddies' piles stay the battle's. New
  vehicles come from the cube of eight crates: the first from the plain one, the second from the one with a mega crate
  among them, and any other has no pile.
  A level with its own set says in its `crates` what gives them.

- A set needs the HD graphics. The launcher asks to turn them on before a battle with custom weapons (a set, or a
  custom level's own), and the running game turns them on at once (`hd` on the launcher's link). Online a player who has
  them off stays in the room, marked for everyone, and the host cannot start until all have them on. A battle started
  by hand with a set and without them does not begin.
- In a room of the launcher, `weapons <stamp> <files>` on its link puts other files (`.tbset` or `.tbweapons`) in place of
  those, until the battle starts; online the players already there get them too.
- `weapon_set = <path to the file>` in `teambuddies.ini`, or the `TB_WEAPONS` variable for one run.
- To try a weapon at once: `--battle-now ... give=<weapon>` (0 to 92) starts a battle on this PC with that weapon in the
  hands of player 1's Buddies. A toy has to be that weapon, of the game's or the set's; it need not be in the crates.
- `python3 tools/tbweapons_pack.py <folder> <out.tbweapons>` packs a folder with the two files;
  `--check <file.tbweapons>` reads one back and says what it changes.
- The set is for the battles the launcher starts on this PC (Offline Battle). The story is played with the game's
  own weapons.
- Online, the host's set is the session's: its `weapons.json` (1 MB at most) goes to every player in the waiting
  room, and every machine plays with it. A player's own set stays out of a session it does not host.
- A custom level may bring its own set: the same `weapons.json` at the top of its `.tbmap`
  ([TBMAP_FORMAT.md](TBMAP_FORMAT.md)). Its battles are played with it on every machine, online too, whatever set
  the settings or the host name.
