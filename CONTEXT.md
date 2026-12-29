# Team Buddies native port — architecture context

A battle is code of ours, which works on the tables and records of the disc's programs where the PlayStation had them. Only the
console's libraries are still recompiled to C++ from the user's disc; native code replaces the hardware.
How the build works: `docs/BUILDING.md`.

## Parts and what each owns
- `recomp/` — the recompiler: reads the libraries (`EXE`, `SYS`) from the disc image, writes C++ to `generated/` (never committed).
  The port's patches to them are the tables of `region_pal.inc`. The battles' two programs, `ENG` and `GAME`, only lend their data.
  `make_game.cpp` runs it and a bundled clang on the player's PC: `<game>.code`, the game's code as a library,
  compiled with `recomp/module/`.
- `converter/` — `convert_disc`, run by `make_game`: the disc's data as files of ours, once. It alone is to know the
  disc's formats; a new kind of file is a part of its own (`parts.h`). A change to what it writes raises `VERSION` in `game_data.h`.
  Of the models and pictures of a battle's things it writes nothing: their measures are texts of ours, and the port draws its own.
- **Two games**: this branch's is the battles' (Online, Offline Battle). Story Mode starts the 0.19 game (branch `stable-0.19`), packed
  whole in the release and made in the background by `launcher/services/story_game.cpp`. A fix to the story goes to that branch.
- `game/` — the program that plays the battles:
  - `game/battle/` — the rules, the same on every PC of a match. A folder for each subject: `ai`, `buddies`, `crates`, `items` (toys,
    power-ups, what lies on the ground), `weapons` (and their shots), `vehicles` (and turrets), `teams`, `rules` (types of battle, mission
    scripts), `map` (ground, scenery, a level's file), `physics`, `effects`, `camera`, `sounds` (which are heard), `models` (what is read from the disc of how things look
    and move), `pictures` (what those things have on them), `match` (a battle is loaded, played and ended), `input` (mouse), `maths` (angles, directions, chance), `memory`
    (the records of all of them: `game_records.h`, the lists, the places).
  - `game/hd/` — how a battle looks: `scene` (what a view shows), `ground`, `models`, `buddies`, `effects`. `game/hud/` — what is read over it.
    `game/menus/` — the game's menus drawn again. `game/audio/` — sounds and music as they are heard.
  - `game/renderer/` — from triangles to the window; `game/renderer/shaders/` the HLSL and the `.inc` files made from it.
  - `game/data/` — the disc's data as the game gets it: the converter's files, or a custom level's (`custom_levels.h`) or weapon set's in
    their place; the maps there are to choose from (`battle_maps.h`); how the game's maps are laid out, and their rules, come from our
    texts, `levels/` (`level_texts.h`); the effects and songs of battles are our own, `sounds/` (`own_sounds.h`).
    The numbers of weapons, shots, vehicles, units, toys, power-ups and recipes are ours to change, in `values/*.txt`: they take the
    place of the disc's (`battle_values.h`). A change there changes the battles: `PROTO` stays, the game compares the numbers by itself.
    How units, weapons and walking vehicles move is in `animations/*.txt` (`animations.h`), and what the models and pictures measure in
    `models/*.txt` (`model_texts.h`, `measures.h`), under the same rule.
  - `game/online/` — rooms, the match over the network, rollback. `game/app/` — `main.cpp`, the link to the launcher.
  - `game/platform/` — window, sound, pads: `game/platform/windows/`, and `game/platform/sdl/` for Linux and macOS.
  - `game/console/` — the PlayStation in native code. `game/recompiled/` — the bridge to the recompiled libraries (`rec.h`, `routines.h`, `ra()`, and `call_game`, the one way to call them).
    `game/tests/` — each routine of a battle against what an earlier game did. These three go away with the recompiled code.
- `shared/` — what the game and the launcher both need: settings, `.tbmap` packages, files, MP3, Discord.
  `shared/ground/` — what lies on a square of the ground, and its colours, ours: the game's pictures by names (`known_tiles.inc`, the palette
  `tints.inc`), a level's own by its dots.
- `launcher/` — `TeamBuddiesLauncher`: settings, disc choice, patch notes, signed updates, the community's maps (`community*`). `launcher/pages/`,
  `launcher/ui/` (drawing, words), `launcher/services/` (network, updates, making the game), `launcher/windows/`, `launcher/sdl/`
  (Linux and macOS); `launcher/boot/` the start programs of the one-file Windows and Mac releases.
- `server/` — `tbmatch`, matchmaking and relay for online play; `tbmatch_proto.h` is its protocol.
- `tools/` — scripts: checks, shaders, packaging and signing releases, disc tools.

## Hard boundaries (checked by `tools/check_arch.py`, rules in `tools/arch_policy.json`)
- `server/` includes only `server/`; the game and the launcher share only `server/tbmatch_proto.h` with it.
- `recomp/` includes only `recomp/`; `converter/` only `converter/`, and the others take only `game_data.h` from it.
- `launcher/` takes nothing from `game/`, only from `shared/`; `shared/` includes only itself and `third_party/`.
- `game/battle/` includes only itself, `game/data/`, `game/recompiled/`, `game/console/` and `shared/`: never how things are drawn, sent or shown. The exceptions
  of today are the policy's `baseline`, which only shrinks.
- Nothing includes `game/tests/`. No call by address to a routine of `ENG` or `GAME`: it is a function of ours.
- Windows headers only in the folders called `windows` and in `launcher/boot/boot_win.cpp`, or behind `_WIN32`.
- An `#include "..."` of another folder is written from the repository's root (`"game/battle/teams/teams.h"`), one of the same folder by its name.
- Game addresses only through `ra()` (`game/recompiled/region.h`), which takes the address a place had on the USA disc: a new place needs a
  line `{address, address}` in `game/recompiled/region_pal.inc`, SCES-02986's on both sides (the compiler refuses one already there).

## Where new code goes
- Windows-only code: a file of its own in `game/platform/windows/` with its SDL counterpart in `game/platform/sdl/`, or `#ifdef _WIN32`
  inside a shared file (`shared/files.h`, `game/online/netplay.cpp`).
- Code the recompiler missed: a seed line in `extra_seeds_pal.txt`.
- A routine of the port's that the recompiled code calls: declared in its family's `NAME_routines.h`, in the family's folder; a new one of these
  files is named in `game/recompiled/routines.h`. `rec.h` keeps what every family needs: registers, memory, instructions.
- A number that the disc has inside its programs, never changed in a battle: a row in `converter/program_tables.cpp` (`VERSION` goes up), its field in
  its subject's structure (as `game/data/crate_numbers.h`) and a line in `game/tests/numbers_test.cpp`. Never the number itself.
- A field of one of the game's records (unit, team, crate...): a line in `game/battle/memory/game_records.h`, read and written by
  its name there; no file keeps an offset of its own.
- What a type of thing does its own way: a class made from the one it resembles and one object of it, found from the record
  (`game/battle/memory/behaviours.h`); never the number of a routine in a table of the game. What every thing of a battle
  can be asked: `game/battle/memory/things.h`; the AI's goals: `game/battle/ai/goals.h`.
- A root, an angle, a direction or a number by chance for the rules: `game/battle/maths/calculations.h` and `random_numbers.h` (`maths::`), called
  directly. Whole numbers only.
- A type of battle: a line in `BATTLE_TYPES` (`shared/tbmap.h`) and its card in `game/battle/rules/battle_types.cpp`. Something the rules of a
  level can ask or do: an entry in `game/battle/rules/rule_operations.cpp`.
- A thing the HD look draws in a battle: placed in the world, not on the screen, and added to `scene::Drawing` (`game/hd/scene/scene_drawing.h`);
  which things a view shows: `game/hd/scene/scene.h`.
- A 3D shape of ours in place of the disc's (a vehicle, an animal, a tree...): a model in `tools/shapes/models/`, put in `hd/shapes_*.dat` by
  `tools/hd_shapes.py`. Seats, muzzles and sizes stay the game's: the rules read them from the disc.
- An effect heard in battles: its WAV in `sounds/`, put there by `tools/new_sounds.py put`. How long it lasts is part of the rules (`PROTO`).
- A setting: `shared/settings.h` / `settings.cpp`, which the game and the launcher share.
- Words the launcher shows: `T(L"...")` or `TF` in the code, their Italian and Spanish in `launcher/ui/words.inc` (`words.h`).
- A notice over the game's picture (`notice_show`) and the words of a battle (`game/hud/battle_words.cpp`, `game/menus/map_names.cpp`): English in
  the code, Italian and Spanish in `game/hud/notice_words.inc`. A message of a battle: its number in `game/battle/match/messages.h`.

## Reference files
- Game RAM addresses as named constants: the top of `game/battle/teams/six.cpp` and `game/online/online_view.cpp`.
- A platform split: `game/platform/windows/platform.cpp` and `game/platform/sdl/platform_sdl.cpp`, shared parts in `platform_common.cpp`.
- A build script: `build.sh` (usage header, overridable variables, `set -eu`).
