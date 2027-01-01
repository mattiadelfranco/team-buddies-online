# Team Buddies native port — architecture context

A battle is code of ours, which works on the game's tables and records where the PlayStation had them in its memory. What it
reads is ours too, texts and sounds of this repository. The disc is for Story Mode, and gives battles the Buddies' voices if it is there.
How the build works: `docs/BUILDING.md`.

## Parts and what each owns
- `converter/` — `convert_disc`, run by `make_game`: the disc's voices as files of ours, once. It alone is to know the
  disc's formats; a new kind of file is a part of its own (`parts.h`). A change to what it writes raises `VERSION` in `game_data.h`.
  `converter/make_game/` is what the launcher starts to have a game made: the Buddies' voices, or Story Mode's game, which has a recompiler of its own
  and the compiler that comes in the packages.
- **Two games**: this branch's is the battles' (Online, Offline Battle). Story Mode starts the 0.19 game (branch `stable-0.19`), packed
  whole in the release and made in the background by `launcher/services/story_game.cpp`. A fix to the story goes to that branch.
- `game/` — the program that plays the battles:
  - `game/battle/` — the rules, the same on every PC of a match. A folder for each subject: `ai`, `buddies`, `crates`, `items` (toys,
    power-ups, what lies on the ground), `weapons` (and their shots), `vehicles` (and turrets), `teams`, `rules` (types of battle, mission
    scripts), `map` (ground, scenery, a level's file), `physics`, `effects`, `camera`, `sounds` (which are heard), `models` (what things measure
    and how they move), `pictures` (what those things have on them), `match` (a battle is loaded, played and ended), `input` (mouse), `maths` (angles, directions, chance), `memory`
    (the records of all of them: `game_records.h`, the lists, the places).
  - `game/hd/` — how a battle looks: `scene` (what a view shows), `ground`, `models`, `buddies`, `effects`. `game/hud/` — what is read over it.
    `game/menus/` — the game's menus drawn again. `game/audio/` — sounds and music as they are heard.
  - `game/renderer/` — from triangles to the window; `game/renderer/shaders/` the HLSL and the `.inc` files made from it.
  - `game/data/` — what a battle is loaded from, by the numbers the disc had for it (`disc_files.h`): our texts, or a custom level's files (`custom_levels.h`) or weapon set's in
    their place; the maps there are to choose from (`battle_maps.h`); how the game's maps are laid out, and their rules, come from our
    texts, `levels/` (`level_texts.h`); the effects and songs of battles are our own, `sounds/` (`own_sounds.h`).
    The numbers and tables of the battles are texts of ours, in `values/*.txt` (`battle_values.h`, `table_texts.h`, `numbers.h`), of which
    `table_files.h` makes the archive's files. A change there changes the battles: `PROTO` stays, the game compares the texts by itself.
    Of the disc there are only the voices (`disc_voices.h`), which may not be there: no rule may ask for them, nor for anything else of the disc.
    How units, weapons and walking vehicles move is in `animations/*.txt` (`animations.h`), and what the models and pictures measure in
    `models/*.txt` (`model_texts.h`, `shared/measures.h`), under the same rule.
  - `game/online/` — rooms, the match over the network, rollback. `game/app/` — `main.cpp`, the link to the launcher, and
    `session_watch.cpp`: how the session goes (framerate, ping, the PC), left in `session.txt` for the launcher's reports.
  - `game/platform/` — window, sound, pads: `game/platform/windows/`, and `game/platform/sdl/` for Linux and macOS.
  - `game/console/` — what is left of the PlayStation: its memory and a few chips. `game/recompiled/` — `rec.h` (memory, and the registers through which
    some routines still take their arguments) and `ra()`. `game/tests/` — each routine of a battle against what an earlier game did.
- `shared/` — what the game and the launcher both need: settings, `.tbmap` packages, files, MP3, Discord.
  `shared/ground/` — what lies on a square of the ground, and its colours, ours: the game's pictures by names (`known_tiles.inc`, the palette
  `tints.inc`), a level's own by its dots. `shared/level_of_ours.h` makes a level that has the disc's files into one with nothing of them,
  to be given to anybody.
- `launcher/` — `TeamBuddiesLauncher`: settings, disc choice, patch notes, signed updates, the community's maps (`community*`). `launcher/pages/`,
  `launcher/ui/` (drawing, words), `launcher/services/` (network, updates, making the game), `launcher/windows/`, `launcher/sdl/`
  (Linux and macOS); `launcher/boot/` the start programs of the one-file Windows and Mac releases, with the folder they install in (`install.h`) and how versions compare (`version.h`).
- **Phones**: the same launcher, laid out by `launcher/ui/frame.h` (`frame::phone()`), with its `main` in `launcher/phone/` and what each system does its
  own way in a folder there (`launcher/phone/android/`); `launcher/sdl/sdl_system.h` is what computers and phones share. What is built for a phone
  asks `ON_PHONE` (`shared/phone.h`, with the app's name there). Words that differ there: `PHONE`
  lines of `words.inc`. `android/` is the Android app, launcher and battle each in a process of its own; `game/platform/sdl/battle_activity.h` is the
  battle's side of it. A phone plays online only with PCs of its own version: its package is built from that version's tag.
- `server/` — `tbmatch`, matchmaking and relay for online play; `tbmatch_proto.h` is its protocol.
- `tools/` — scripts: checks, shaders, packaging and signing releases, disc tools.

- **Problem reports**: only the launcher makes and sends them, and only for who said yes (`launcher/services/problem_reports.h`), from
  `session.txt` (`shared/session_facts.h`) and the log. `problem_text.cpp` lets through only the lines of the log it knows: a new kind of
  line worth having goes in its list, never with a name, a path, an address or a room's code. The server refuses fields it doesn't know.

## Hard boundaries (checked by `tools/check_arch.py`, rules in `tools/arch_policy.json`)
- `server/` includes only `server/`; the game and the launcher share only `server/tbmatch_proto.h` with it.
- `converter/` includes only `converter/`, and the others take only `game_data.h` from it.
- `launcher/` takes nothing from `game/`, only from `shared/`; `shared/` includes only itself and `third_party/`.
- `game/battle/` includes only itself, `game/data/`, `game/recompiled/`, `game/console/` and `shared/`: never how things are drawn, sent or shown. The exceptions
  of today are the policy's `baseline`, which only shrinks.
- Nothing includes `game/tests/`.
- Windows headers only in the folders called `windows` and in `launcher/boot/boot_win.cpp`, or behind `_WIN32`.
- An `#include "..."` of another folder is written from the repository's root (`"game/battle/teams/teams.h"`), one of the same folder by its name.
- Game addresses only through `ra()` (`game/recompiled/region.h`), which takes the address a place had on the USA disc: a new place needs a
  line `{address, address}` in `game/recompiled/region_pal.inc`, SCES-02986's on both sides (the compiler refuses one already there).

## Where new code goes
- Windows-only code: a file of its own in `game/platform/windows/` with its SDL counterpart in `game/platform/sdl/`, or `#ifdef _WIN32`
  inside a shared file (`shared/files.h`, `game/online/netplay.cpp`).
- A routine that other folders call: declared in its family's `NAME_routines.h`, in the family's folder, or in a header of its subject.
- A number of the battles that is no record's: a line in `values/numbers_*.txt` and its field in its subject's structure (as `game/data/crate_numbers.h`).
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
- Something new that a custom level can have: a line in `launcher/services/map_needs.cpp` too, with the version that brings it.
- A thing the launcher lets you click: through `ui::clicked` (or a widget made from it), a list that scrolls through `ui::scroll_area`; a page never
  reads the mouse (`tools/check_arch.py`), so that mouse, keyboard and controller all reach it. `TB_LAUNCHER_REACH=1` checks it (`docs/BUILDING.md`).
- Words the launcher shows: `T(L"...")` or `TF` in the code, their Italian and Spanish in `launcher/ui/words.inc` (`words.h`).
- A notice over the game's picture (`notice_show`) and the words of a battle (`game/hud/battle_words.cpp`, `game/menus/map_names.cpp`): English in
  the code, Italian and Spanish in `game/hud/notice_words.inc`. A message of a battle: its number in `game/battle/match/messages.h`.

## Reference files
- Game RAM addresses as named constants: the top of `game/battle/teams/six.cpp` and `game/online/online_view.cpp`.
- A platform split: `game/platform/windows/platform.cpp` and `game/platform/sdl/platform_sdl.cpp`, shared parts in `platform_common.cpp`.
- A build script: `build.sh` (usage header, overridable variables, `set -eu`).
