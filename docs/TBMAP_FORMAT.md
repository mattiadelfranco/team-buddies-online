# The .tbmap format (custom levels)

A `.tbmap` file is one custom level for the PC port: a level of the game, packed with what the port needs to show it
and to send it to other players. This page is the reference for whoever writes or reads one: the level editor
(`tools/tb_tbmap.py` in teambuddies-level-editor), `tools/tbmap_pack.py` here, the game (`shared/tbmap.cpp`,
`game/data/custom_levels.cpp`) and the launcher (`launcher/pages/app.cpp`, Maps page). How to use them is in
[CUSTOM_LEVELS.md](CUSTOM_LEVELS.md).

Format version: **2** (`tbmap::FORMAT`). Format 1 packages are read as before; format 2 adds the settings of the
base map a level may change ([Format 2](#format-2-the-levels-own-settings)).

## In short

```
my-level.tbmap                 a zip archive (stored or deflated)
├── manifest.json              what the level is: id, name, author, base map, battle types
├── level.bind                 the level as one BIND (the game's own container) ...
├── level/                     ... or its 7 files one by one
│   ├── <NAME>.TIM             ground texture atlas
│   ├── TIM.BND                more textures
│   ├── MDL.BND                3D models
│   ├── <NAME>.PLD             placements: spawns, bases, units, crates, AI paths
│   ├── <NAME>.PND             terrain: heights, tiles, objects
│   ├── <NAME>.CL2             collision
│   └── <NAME>.PTH             AI path grid
├── textures/                  optional: pictures drawn in place of the game's textures
│   └── <16 hex digits>.png
├── hd/                        optional: HD models of the level's own
│   ├── models.json            what they stand in place of, and where the others stand
│   └── <name>.tbht
│                              format 2, all optional:
├── rules/<type>.bin           a battle type's own rules (mission script)
├── units/ST<NAME>.BIN         unit stats in place of the base map's
├── weapons.json               the level's own weapon set
├── loading.png                the battle's loading picture
└── music.mp3                  the battle's own music, in place of the game's track
```

Nothing in a package runs as code: the game reads the level as one of its own, and the pictures are only drawn.

## The archive

- A zip file: each entry **stored** (method 0) or **deflated** (method 8). No encryption, no zip64, at most 4096
  entries. Folder entries are ignored. A `\` in a name counts as `/`.
- Whole file at most **32 MB** (`MAX_PACKAGE_BYTES`); one entry at most 32 MB unpacked, all entries together at most
  64 MB unpacked.
- Every entry's CRC-32 is checked.
- Pictures (`textures/*.png`, `loading.png`): at most **2048 × 2048** each (`PNG_MAX_SIDE`) and **16 million pixels**
  together (`MAX_LEVEL_PIXELS`, four such pictures): a PNG is small on disk and 4 bytes a pixel once read. The sizes
  are read from the PNG headers before any picture is; a package over either limit is not used (the game, the
  launcher, and a level that came from the host).
- The files may sit at the top of the archive or all inside one folder (a zip made from the package's folder):
  the folder that holds `manifest.json` is the package's top. Entries outside it are ignored.
- Names are compared without regard to case (`MANIFEST.JSON`, `Level/`, `Textures/` are fine).
- Any other file is left alone: room for later formats and for tools (a preview, a loading picture, notes).
- The extension is `.tbmap`; the game and the launcher look only at files with it.

## manifest.json

A UTF-8 JSON object (nesting at most 32 deep).

```json
{
  "format": 1,
  "id": "mattia.flat-quarry",
  "version": "1.0.0",
  "name": "Flat Quarry",
  "author": "Mattia",
  "description": "Quarrelsome Quarry without its cliffs",
  "base": 6,
  "modes": ["deathmatch", "capture"]
}
```

| Key | Type | Required | Meaning |
| --- | --- | --- | --- |
| `format` | number | yes | 1 or 2. A package with a newer format than the game knows is left out (with a line in the log): the player needs a newer game. |
| `id` | string | yes | The package's identity: `a-z`, `0-9`, `.`, `-`, `_`, at most 64 characters. Convention: `author.level-name`. Two packages with the same id: the second one read (by file name) is left out. A newer version of a level keeps its id. |
| `version` | string | no | Free text (at most 32), shown in the launcher. Convention: `1.0.0`. |
| `name` | string | no | The level's name (at most 64): the launcher, the waiting room, BATTLE SELECT. Missing: the id. |
| `author` | string | no | At most 64 characters. |
| `description` | string | no | At most 512 characters. |
| `base` | integer | yes | The game's BATTLE SELECT map (0 to 45) the level stands in for (below). |
| `made_from` | integer | no | The game's level (0 to 47, numbered as `base`) the level was made from, when it is not `base`: a story level or the tutorial made a battle map. Only shown by the launcher ("Made from"); a value out of range is ignored. |
| `graphics` | string | no | What the level was drawn for: `sd`, the game's own graphics, or `hd`. Missing: `sd`. A label, shown on the launcher's Community page: the level plays the same, always in the HD look. The maps server refuses any other value. |
| `ground_pictures` | object | no | Which pictures of `textures/` are grounds that the level's maker painted with, by hash ([below](#grounds-of-the-makers-own)). |
| `modes` | list of strings | no | The battle types offered: `deathmatch`, `bombball`, `domination`, `capture`. Only those the base map has count. Missing or empty: all of the base map's. An unknown name makes the package invalid. |

Control characters in the texts become spaces; longer texts are cut.

### The base map

A level does not stand alone: the game knows a map by its BATTLE SELECT number, and from that number it takes the
battles (types, most players and each one's rules), the unit stats, the loading picture and the music. `base` names
that map; the package's level replaces its files while the custom level is picked. In format 1 everything else is the
base map's; format 2 can change each of them (below). The sky and the look are the level's own files.

`base` = n is the game's BUDDIES.DAT level entry 512 + n in the level editor's numbering (the European disc,
SCES-02986; entry 513 + n in the port's own count). The level editor's `--import` puts a
package back as the edit of entry 512 + `base`.

| base | map | base | map |
| --- | --- | --- | --- |
| 0 | Battle Hill | 25 | Temple Tantrum |
| 6 | Quarrelsome Quarry | 31 | Space City |
| 8 | Sphinx Jinx | 34 | Footie Loose |
| 11 | Flock Rocking Bleats | 35-41 | Virtual Brutality ... Pork Scratchin' |
| 17 | Ice Scream | 42-45 | Flog Raw ... That's Rubbish |
| 21 | Chocks Wahay! | | (the launcher's table: `kMapNames`) |

## The level

The level is what the game reads for a map: the **BIND** of a BUDDIES.DAT level entry, 7 files in a fixed order.
A package has it either way:

**`level.bind`**: the BIND as it is.

**`level/`**: the 7 files one by one, directly in `level/` (no subfolders). The game puts them together in its own
order, by their names' endings:

| # | File | What it is |
| --- | --- | --- |
| 1 | `<NAME>.TIM` | the ground's texture atlas (PlayStation TIM, 4 bpp, 1024 x 256: 64 x 64 cells, with CLUTs) |
| 2 | `TIM.BND` | a BIND of more textures (objects, units) |
| 3 | `MDL.BND` | a BIND of the 3D models (LOD) |
| 4 | `<NAME>.PLD` | placements: spawns, bases, units, crates, turrets, AI paths |
| 5 | `<NAME>.PND` | terrain: 65 x 65 heights, 64 x 64 tiles, object instances ([or a bigger map](#bigger-maps)) |
| 6 | `<NAME>.CL2` | collision |
| 7 | `<NAME>.PTH` | AI path grid (16416 bytes on a map of 64 x 64) |

`<NAME>` is the level's internal name (`QUARRELSOMEQUARRY`); it must be the same for the four files that carry it.
Exactly one file per ending; any other file in `level/` makes the package invalid. The file formats themselves are
the game's, described in the level editor's `docs/FORMATS.md`.

One thing in them is the port's: in the PND's list of placed vehicles and turrets (20 bytes each) a last `u16` of 1,
0 in every level of the game, makes the vehicle **the one this battle's toys build** (`game/battle/vehicles/placed_tank.cpp`):
the vehicle of the TOYS row's choice, or of the package's `crates`. When those build none, and on versions of the port
before protocol 31, the record's own type is placed, so give it a vehicle's. A last `u16` of 256 + n (n 0 to 83) places
**vehicle n**, whatever the type (the model's DAT entry less 1120, on the European disc); older versions of the port
place the type. From protocol 60 n can be a new vehicle of the level's weapon set too (84 to 147,
[TBWEAPONS_FORMAT.md](TBWEAPONS_FORMAT.md)); when the set has no such vehicle the record's own type is placed.

The `u16` before it, 0 in every level of the game too, is the **team** of a placed turret or vehicle: 1 to 6, the team
that starts at that base (the n-th pad of PLD block 0). 0 is the team of the nearest base. A turret that fires by itself
spares its team and that team's allies. Before protocol 32 the port ignores the field, the allies are not spared, and the
nearest base is never team 1's: a turret beside that one is another team's and fires at team 1.

### BIND layout

```
offset  size   field
0       4      "BIND"
4       4      file count (u32, little-endian): 7
8       40 x 7 table, per file: name (32 bytes, zero-padded, upper case, no path),
               offset (u32, from the start of the BIND), size (u32)
...            the files' data, in table order
```

As the game's own BINDs are laid out (`tbmap::make_bind`): the first file starts right after the table; each next one
starts at the next multiple of 4 after the one before, plus a 4-byte gap; the BIND ends with the same alignment and
gap. The game finds files by the table, so another layout still loads, but this one is byte-identical to the disc's.

Checks: the BIND starts with `BIND`, has exactly 7 files, each inside it, and is at most **8 MB** (`MAX_LEVEL_BYTES`).

A level can come from a stranger, and the game's code trusts its own disc, so what is inside the seven files is checked too
(`shared/tbmap_level.cpp`), and each mission script of `rules/`: every count, offset, index and place the game takes from
them has to be in range (pictures inside video memory, models with an end, objects and units of the game's kinds and on the
map, lists no longer than the engine's room for them). All of the disc's levels and scripts pass. `tools/tests/level_check.cpp`
runs the checks on files, without the game. The numbers inside `units/` files are not checked, only their names and size.

While a custom level is picked, the port also runs no code but the game's own: a call that leads anywhere else in the
console's memory, such as into the level's data, is ignored with a line in the log (`game/console/cpu.cpp`).
The PC port gives the game 16 MB of RAM, so a level may be much bigger than the disc's (about 320 KB); the grid stays
64 x 64 cells.

Units: a level may place up to 24 humans and mechs (PLD block 6) and list 64 units to load; past that a unit is left
out. In battles the game places no PLD block-6 units for now.

## textures/

Optional pictures drawn by the hardware renderer in place of the game's texels while the level is picked
(`game/renderer/texpack.h`). Each is `textures/<hash>.png`:

- `<hash>`: 16 lower-case hex digits, the 64-bit hash of the texels it replaces. The renderer hashes the 64 x 64 texel
  square of the texture page that holds what a primitive draws (or the primitive's own box when it crosses squares),
  with 6 texels of its edge repeated around it, as straight RGBA8 colours after the CLUT
  (`texpack::hash`, `game/renderer/texpack.cpp`). Do not compute it by hand: run the game with
  `TB_TEXTURE_DUMP=<folder>` and it writes every square it draws as `<hash>.png`; redraw those and keep their names.
- The PNG: 8-bit grey, grey + alpha, RGB, RGBA or palette (1 to 8 bits), not interlaced, any size: it covers the same
  square, scaled (a 256 x 256 picture over a 64 x 64 square shows its detail at resolution scale 4).
- Alpha: opaque or not at 50% (the game's texels have nothing in between).
- A package's pictures win over the `textures/` folder next to the game. Other names in `textures/` are ignored; a PNG
  that cannot be read counts as none (one line in the log).

Pictures change only what is drawn, never the game's memory.

### Grounds of the maker's own

A picture that the maker painted the ground with is a tile of the level like the others, in 64 x 64 dots and sixteen colours in
`TIM` (in columns added at its right, up to 40 of 64 dots), and `textures/<hash>.png` is the whole picture, drawn in its place. The
manifest's `ground_pictures` says more about it, by the same hash:

```json
"ground_pictures": { "43a7ecbf4f0df6ce": { "name": "Bricks", "ground": "plain", "edges": "soft" } }
```

- `edges`: `soft`, the picture ends in a wavy line a little inside its squares, and the ground beside goes on up to there; `straight`,
  or missing, it fills its squares. Only how the ground looks.
- `name` and `ground` (`plain`, `lava`, `poison`, `water`, `ice`, `snow`, `mud`) are the level editor's: the game does not read them.
  What the ground does is in `PTH`, as everywhere.

What the game does not know there is left out, and never makes a package invalid.

## hd/

Optional 3D models with a picture on them, as round and detailed as their maker likes, for the HD look (`game/hd/models/hd_scene.h`). A
model stands in place of one of the level's own objects, or decorates. **They change what is seen and nothing else**: an object
is walked into, shot at and burnt as the original that is hidden there, and a decoration is walked through. Where a model
cannot be drawn, the level's own object is seen, and a decoration is not. Versions of the game that do not know this folder leave it alone.

`hd/models.json`:

```json
{
  "instead_of": [
    {"object": "FRN_Tree_RoundLarge", "model": "candy-tree", "size": 1.4}
  ],
  "placed": [
    {"model": "tower", "at": [41.5, 33.5], "turn": 30, "shadow": 1},
    {"model": "candy-tree", "at": [36.5, 34], "size": 0.7}
  ]
}
```

| Key | Meaning |
| --- | --- |
| `object` | in `instead_of`: the name of an object in the level's PND, capitals or not. All objects of that name change. Of a tree only as long as it stands: a burnt one leaves the game's stump |
| `model` | the file `hd/<model>.tbht`, in small letters |
| `at` | in `placed`: where, in squares from the map's corner: the two numbers the PND has for an object, divided by 8 |
| `size` | times the size the model was made in, 0.01 to 64; missing: 1 |
| `turn` | degrees, -360 to 360, beside how the object it stands for is turned; missing: 0 |
| `up` | squares above the ground, -64 to 64; missing: 0, its foot on the ground |
| `shadow` | in `placed`: how large a shadow it throws on the ground, 0 to 1, 1 as a tree's; missing: none |

An object keeps the shadow the game's has. The game draws an object only while its own shape is in the picture: a model much
larger than what it stands for goes away too early at the picture's edge.

`tools/hd_scene_model.py` makes the `.tbht` from a GLB (as Blender exports it) or an OBJ with its PNG:

```
python tools/hd_scene_model.py tower.glb my-level/hd/tower.tbht --height 2.6
```

It is the record of a weapon's `hd_textured` ([TBWEAPONS_FORMAT.md](TBWEAPONS_FORMAT.md)), in the game's units (512 a square) and axes
(down is more), its origin on the ground.

Limits: 256 files of at most 8 MB each (more: the package is not used); a picture of at most 2048 x 2048; 8192 decorations. The tool
makes models of up to 100,000 triangles. A model or an entry the game cannot use is left out with a line in the log, and the level
plays without it.

The game makes simpler versions of a model of more than 1,000 triangles itself, and draws those where the model is seen so small that
they differ by less than a pixel: there is no need to bring any. If all models together are too much for the graphics card's memory,
the pictures and shapes that take most of it are made half as fine until they fit; none is left out.

## Format 2: the level's own settings

`"format": 2` and any of these; whatever is left out stays the base map's.

```json
{
  "format": 2, "id": "mattia.quarry-wars", "name": "Quarry Wars", "author": "Mattia", "base": 6,
  "battles": [
    {"type": "deathmatch", "players": 6},
    {"type": "capture", "players": 4, "rules": 38}
  ],
  "music": 5,
  "crates": [[38, 112], [39, 113], [28, 104], [40, 114], [30, 106], [2, 3]]
}
```

| Key / file | Meaning |
| --- | --- |
| `battles` | The battles BATTLE SELECT offers on the level: 1 to 4, one per `type` (`deathmatch`, `bombball`, `domination`, `capture`). `players`: the most teams, players and computer teams together, 2 to 12 (default 4; builds that know up to 6 refuse a level with more). The teams start at the level's own bases (PLD block 0), up to 12, and a battle never has more teams than those: a higher number counts as the bases. `rules`: the game's map (0 to 45) whose battle of that type gives the rules (its mission script: teams, alliances, win conditions, spawns); default the base map's, else the first of the game's maps with that type. With `battles`, `modes` is not used. |
| `music` | The battle music: one of the game's 8 tracks, 0 to 7 (the channels of `TEAMBUDG.XA`; Battle Hill plays 0, Space City 7). |
| `buddies` | The most buddies a team can have, 4 to 12 (builds before protocol 108 know up to 6 and turn a level with more down). It is what the launcher proposes for a battle on the level, for the one who starts it to change, and what counts when the battle is picked in the game's own menus. Missing: 4, as on the game's maps. Builds of the port that don't know it play with 4. |
| `crates` | The 6 crates' toys: 6 pairs `[normal, mega]`, toy numbers 0 to 179 (`TOYS.BIN`'s order; the level editor's toy list names them), or 180 to 183 for a new toy of the level's own weapon set (PROTO 47). A turret (PROTO 33, European disc) comes out small in the player's hands, to put down and break where it is to stand. The teams begin with the Buddies of the third pair's normal toy, or with plain ones when that is no Buddy. The pairs are the level's default toys: the launcher's *Map's default*, and whatever BATTLE SELECT's TOYS row says when the battle is picked there. When the host chooses other toys in the launcher, those are used. Missing: the default is the toys of the base map's world. |
| `pad_size` | `3`, on the European disc (PROTO 33): the level's pads are 3 x 3 squares of crates instead of the game's 2 x 2 (`2`, or missing). `crates` is then needed, with 12 pairs: the 6 of today, then what the piles three crates long give, in this order: 3x1 one crate high, 3x1 two high, 3x2 one high, 3x2 two high, 3x3 one high, 3x3 two high. Those 6 stay the level's when the host chooses other toys. A battle has room for 32 vehicles and turrets in all (those of the crates, placed on the map and in hidden crates; 8 before protocol 48), for 32 toys of weapons (12 before it) and 12 of buddies: a new pile's toy past that is left out, with a line in the log, and the pile gives what 2x2x2 crates do. The pad's low corner in PLD block 0 must be 384 more than a multiple of 512 on both axes, so that the pad is centred on a tile, and its picture is the level's own ground: 3 x 3 tiles around that one, plain and level. |
| `zones` | The crate zones' own settings: a list of rows, one per crate zone in the order of the level's PLD block 3 (zones past the list run with the game's default: a crate every 61 ticks of each kind, at most 5). A row is 10 integers `[init0, init1, start0, start1, end0, end1, rate0, rate1, max0, max1]`, stream 0 the normal crates, 1 the mega ones, times in game ticks (25 a second): `init` crates dropped at the start (both values drop normal crates), `start` the first timed crate, `end` when the stream stops (below 0 never, 0 no timed crates), a crate every `rate` + 1 ticks, `max` the most of that stream lying in the zone (0: none). With PROTO 32 and later (`game/battle/crates/crate_zones.cpp`) a crate that finds no room (`max` waiting, or 40 crates on the map) waits and falls as soon as there is some, blue (mega) ones before red ones when the map is full, and `end` is only a time; the game's own rule, on its maps and in older versions, loses that crate until the next interval and with an `end` above 0 drops at most (`end` - `start`) / `rate` crates, `init` included, the last ones slower. A `rate` of 0 with an `end` that is not 0 makes the package invalid (the game would divide by zero). Missing: the base map's settings. |
| `powerups` | The timed power-ups: a list of at most 32, one per point of the level's PLD block 12, in its order (a point past the list drops nothing): `{"once": bool, "every": s, "start": s, "end": s, "items": [toys]}`. `items`: 1 to 15 toy numbers, 0 to 179 (180 to 183: a new toy of the level's weapon set, PROTO 57), one of them at random each time (the game's own maps use 64 to 83). `start` the first drop, `end` when it stops (0 never), a drop every `every` + 16 seconds (European disc); `once` a single drop that stays until taken, with a `start` of at least 1. Seconds 0 to 36000. Missing: the base map's. |
| `starts` | `"fixed"`: team n starts at the level's base n (the n-th pad of PLD block 0) in every battle, on one PC and online, so player 1's base and the allies' places are the maker's. `"shuffled"` or missing: as on the game's maps, drawn for every battle online and for Death Match and Domination on one PC. |
| `hidden` | What lies at the points of the level's PLD block 8 when a battle starts (Bomb Ball and story missions only), one per point in its order: a toy, 0 to 179 (180 to 183: a new toy of the level's weapon set), or -1 what the point's own record says. No buddies, at most 32 vehicles in the battle, those the crates build and those placed on the map included, and 32 weapons; the battle's list holds 64 toys. Before protocol 48: at most 6 different toys that the crates don't build (4 when a point picks one of the base map's own two or, from protocol 33, when a rule of the battle's script drops a crate with one) and 8 vehicles. Past those limits a point has what its record says. Builds of the port that don't know it go by the records. |
| `rules/<type>.bin` | A battle type's own mission script (`deathmatch.bin`, `bombball.bin`, `domination.bin`, `capture.bin`; the level editor's `tb_mission.py` reads and writes them), in place of the one `battles` (or the base map) gives that type. 56 bytes to 256 KB. The lists of its rules and sensors (all but a sensor's teams, 16) and the conditions of its endings can have up to 120 items (protocol 71); an older build refuses a script with more than the game's own room, 2 to 10. From protocol 73 its rules can send units in every battle type: before, one that sent a type of unit the level doesn't place stopped the game, and only `capture` places any. Such a unit joins the level's first group, which every team has as an enemy unless the script's alliances say otherwise; at most 24 units that no crate made are alive at once, and the game can't send types 2 and 36 to 40. They come with the weapon and the vehicle of their type, and a rule can bring any vehicle of the disc or of the level's weapon set, whether the crates give it or not; before protocol 119 those units were unarmed and such a vehicle did not come. From protocol 74 a condition of the script can have four operations that the game doesn't have: 32 gives points to a team (an action; below 0 takes them), 33, 34 and 35 hold when a team's points are equal to, below or above a number. Their value is `points + team * 65536`: `points` 16 bits, signed, `team` from 0, or 65535 for the team that owns the zone of sensor A. Sensor A is needed only for that, and stops them while it is off; there is no sensor B. |
| `weapons.json` | The level's own weapon set: the `weapons.json` of a `.tbweapons` file ([TBWEAPONS_FORMAT.md](TBWEAPONS_FORMAT.md)), the numbers its battles are played with, online too. At most 1 MB. A set the game refuses (a name or a value outside that page) leaves the game's weapons, with a line in the log. |
| `units/ST<NAME>.BIN` | Unit stats (`STCOMMANDO.BIN`, `STPIG.BIN` ...): each file replaces the one of the same name in the base map's unit stats; the others stay. A name the game does not have is left out (a line in the log). At most 64 KB each. |
| `loading.png` | The battle's loading picture, any size: shown 4:3 as high as the window, with the bar over it, in place of the port's own. 640 x 512, the size of the game's, looks as drawn; a larger one is sharper. |
| `music.mp3` | The battle's own music: an MP3 file (any bit rate, mono or stereo, 8 to 48 kHz), played over and over in place of the game's track (`music` is then not used). A file that is not an MP3 leaves the package out; one the decoder cannot read plays the game's track (a line in the log). Older builds of the port ignore it and play `music`. |

How the port does it (`game/data/custom_levels.cpp`, `game/data/level_files.cpp`):

- **battles**: BATTLE SELECT's map table (MNU file 2; per map a list of records: most players, battle type, mission)
  is copied to the port's RAM (`MAPS_TABLE`) with records of the level's own (`maps_table`). The mission of a record
  picks the script: BUDDIES.DAT entry levels + 46 + mission (559 + mission).
- **crates**: the config bundle (file 954, whose first part is `TOYS.BIN`) is served with every `*_BT_*.BIN` recipe
  (the TOYS row's 25 choices) replaced: `u32 6`, then 6 `u16` pairs. Not when the host chose other toys (`battle_maps::toys_of`).
- **pad_size**: the pads' own list of crates has room for 3 x 3 squares, so the game's code goes on with the size changed;
  the toys of the new piles are places 18 to 30 of the battle's list, kept in the port's RAM (`game/battle/crates/big_pad.cpp`).
- **zones**: the game reads every map's settings from `LEVELS.BIN`, a resource of its own (SYS `8003C378`,
  resource 454). Where it sets up a battle's crate zones (ENG
  `800702F4`: a0 the map's record, a1 `LEVELS.BIN`) the port hands it a copy (`LEVELS_COPY` in the port's
  RAM) whose record for the base map points at the package's rows, appended after the game's own (`zones_levels`). The same routine reads the
  timed power-ups, so `powerups` go in that copy too.
- **hidden**: once the battle's toys are known, and before the models are loaded, the toys get free places in the game's
  list of 18, then more after it in the port's RAM (`game/battle/items/battle_toys.cpp`), and the reader of block 8 takes them
  from there (`game/battle/items/hidden_toys.cpp`).
- **many vehicles and toys**: what runs out first is the room for the models' pictures in the PlayStation's video memory,
  about 20 different vehicles with few other toys. A model past it wears a picture of another one (a line in the log);
  the HD look does not use those pictures.
- **rules, units**: served in place of the battle's mission script and of the base map's unit stats BIND (file 959 is map 0's, map
  n's is n files after it).
- **loading.png**: `game/menus/loading_screen.cpp` draws it over the window in place of its own picture, and the bar over it.
- **music, music.mp3**: `game/audio/battle_music.cpp` plays them in place of the song that the rules ask for (`shared/mp3.cpp`,
  dr_mp3, decodes the file). The rules count by themselves when a song ends, so online play does not depend on it.

All of it is in place while the level is picked; nothing else
of the game changes. Online every player has the same package (its hash), so the same settings.

## How the port uses a package

1. **At start** the game reads every `.tbmap` in `maps/` next to it (`TB_MAPS`: another folder), sorted by file name.
   A package that fails a check above is left out with a line in the log (`cd: custom level ... left out: <why>`).
2. **BATTLE SELECT** lists them after the game's maps: the first package is file 48, the next 49 and so on. The
   name shows when the game's map-label letters have it (A D E F G H I L M N O P R S T U), else the base map's name.
3. **When one is picked**, the game gets the package's BIND for the base map's level file (`replace_disc_file`,
   `game/data/disc_files.h`). Its pictures go to the renderer. Nothing is written to the disc image or to `game_data/`.
4. **The launcher** (Maps page) lists the same folder: name, version, author, base map, battle types, level size,
   pictures; Add from file copies a package in as `<id>.tbmap` (replacing one with the same id), Remove deletes it,
   Play opens it against the computer, Edit opens it in the level editor.

## Online

- A package is known by the **FNV-1a 64-bit hash of the whole `.tbmap` file** (`tbmap::fnv`): two files are the same
  level only if they are byte-identical. Pictures are part of the file, so they are part of the hash.
- The host picks a custom level in the launcher's waiting room. Every player whose `maps/` lacks that hash asks the
  host for it (`P_PACKNEED`) and gets it in 1 KB chunks (`P_PACK`, through the match server's relay when needed); it
  is saved as `maps/<id>-<hash>.tbmap` (16 hex digits), so it never replaces a level of your own with that id; it is
  written as `<name>.part` first and renamed once all of it is on disk. Of two levels with one id, your own is the one
  BATTLE SELECT shows (the host's copy is then left out, and sent again if that host plays it). Start waits until every player has it.
  A level that fails the checks above is refused in the waiting room: that player leaves it, with the reason.
- During the session BATTLE SELECT offers that level alone, at file 48 and at the same sectors on every machine, so
  every game computes the same. Afterwards each machine has its own levels again.
- The disc check that decides who can play together does not include `maps/`: players with different custom levels
  meet in the same rooms.

## Making one

- **The level editor**: Save, then Export .tbmap (`tools/tb_tbmap.py <entry> <out.tbmap> --name ... --author ...`).
  It writes `level/`, takes the edited level (`mods/<entry>/`) and its `textures/`, and `base` = entry - 512. A level
  brought in with `--import` (the launcher's Edit) keeps its id, name and author, so the export replaces it.
- **By hand**: `python tools/tbmap_pack.py <folder> <file.tbmap>` packs a folder holding `manifest.json`, `level/` or
  `level.bind`, and `textures/`, `rules/`, `units/`, `loading.png`; `--show <file.tbmap>` lists what one holds.
- Format 2 in the level editor: `battles`, `crates` and `music` in the level's `mods/<entry>/tbmap.json`, and its
  `rules/`, `units/` and `loading.png` next to it; Export puts them in the package, `--import` puts them back.

## Bigger maps

A level's map is 64 x 64 tiles in the game. A package may hold a square map of another size: N tiles a side, a multiple
of 8 from 16 to 120. The size is the terrain's own: the two numbers at bytes 8 and 10 of the `.PND` are N + 1, the
corners of a row and the rows of them. Everything follows from it:

- `.PND`: (N + 1) x (N + 1) heights, N x N tiles of 28 bytes, then 2N x 2N bytes of ground kinds (so the tables of the
  moving tiles start N x N x 32 bytes after the tiles), a tile's number is z x N + x.
- `.PTH`: 2N x 2N half-tiles, then its tail. A half-tile's number, in the crate zones too, is z x 2N + x.
- `.CL2`: one list of edges for each square of 8 x 8 tiles, N / 8 of them a row.
- The map is centred on the world's 0, 512 units a tile: places go from -256 N to 256 N. 120 is the most the game's
  16-bit places hold.

The ground's atlas stays 1024 x 256, so a bigger map has no more pictures than a small one. A game older than the one
that brought bigger maps leaves such a package out ("not a map of 64 x 64"). Online, every player needs a game that
knows them, as for any other change of the game.

## Not yet

Room left for later formats (a game that knows an older format leaves newer packages out rather than misreading
them): maps bigger than 120 x 120 cells, new battle types, a preview picture, units placed in battles, and custom
logic.
