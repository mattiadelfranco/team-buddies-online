# Team Buddies native port — architecture context

The game's PlayStation program is recompiled to C++ from the user's disc; native code replaces the hardware.
How the build works: `docs/BUILDING.md`.

## Parts and what each owns
- `recomp/` — the recompiler: reads the executables from the disc image, writes C++ to `generated/` (never committed).
  The port's patches to the game's code are its tables (`k_patches`).
  `make_game.cpp` runs it and a bundled clang on the player's PC: `<game>.code`, the game's code as a library.
- `converter/` — `convert_disc`, run by `make_game`: the disc's data as files of ours, once. It alone is to know the
  disc's formats; a new kind of file is a part of its own (`parts.h`). A change to what it writes raises `VERSION` in `game_data.h`.
- **Two games**: this branch's is the battles' (Online, Offline Battle). Story Mode starts the 0.19 game (branch `stable-0.19`), packed
  whole in the release and made in the background by `launcher/story_game.cpp`. A fix to the story goes to that branch.
- `runtime/module/` — what that library is compiled with; `game_module.cpp` loads it (`TB_ENGINE` builds, no game code inside).
- `runtime/` — the PlayStation's hardware and kernel in native code (`cpu`, `mem`, `gpu`, `gte`, `spu`, `cdrom`,
  `sio`, `sched`, `bios`), the renderers, input, saves, settings, online play (`netplay`, `rollback`, `battle_replay`, `online_*`, `six`).
  `rec.h` is the interface to the recompiled code; `psx.h` the one between runtime modules.
- `runtime/sdl/` — the SDL3 platform of Linux and macOS: window, audio, input, Vulkan renderer, online dialogs.
  Its renderer (`gpu_sdlgpu.cpp`, `sdl_present.cpp`) is the Windows game's too, on Direct3D 12, or else Vulkan (`platform.cpp`).
- `runtime/shaders/` — the renderers' HLSL, the one source of them all; the `.inc` files are made from it.
- `launcher/` — `TeamBuddiesLauncher`: settings, disc choice, patch notes, signed updates, the community's maps (`community*`). `launcher/linux/` is the
  SDL3 version (Linux and macOS); `launcher/boot/` the start programs of the one-file Windows and Mac releases.
- `server/` — `tbmatch`, matchmaking and relay for online play; `tbmatch_proto.h` is its protocol.
- `tools/` — scripts: checks, shaders, packaging and signing releases, disc tools.

## Hard boundaries (checked by `tools/check_arch.py`, rules in `tools/arch_policy.json`)
- `server/` includes only `server/`; the runtime shares only `server/tbmatch_proto.h` with it.
- `recomp/` includes only `recomp/`; `converter/` only `converter/`, and the others take only `game_data.h` from it.
- `launcher/` takes from `runtime/` only `settings.*`, `keys.h`, `files.h`, `platform_compat.h`, `mp3.*`, `discord_ipc.*`, `sdl/app_icon.*`; from
  `server/` only `tbmatch_proto.h` (its ONLINE page).
- Windows headers only in the Windows-only files (`runtime/platform.cpp`, `icon_atlas.cpp`,
  `netplay_ui.cpp`; `launcher/main_win.cpp`, `ui_d2d.cpp`, `update.cpp`,
  `launcher/boot/boot_win.cpp`) or behind `_WIN32`.
- Game addresses only through `ra()` (`runtime/region.h`), which takes the address a place had on the USA disc: a new place needs a
  line `{address, address}` in `runtime/region_pal.inc`, SCES-02986's on both sides (the compiler refuses one already there).

## Where new code goes
- Windows-only code: a file of its own in `runtime/` with its SDL counterpart in `runtime/sdl/`, or `#ifdef _WIN32`
  inside a shared file (`runtime/files.h`, `runtime/netplay.cpp`).
- Code the recompiler missed: a seed line in `extra_seeds_pal.txt`.
- A field of one of the game's records (unit, team, crate...): a line in `runtime/game_records.h`, read and written by
  its name there; no file keeps an offset of its own.
- A type of battle: a line in `BATTLE_TYPES` (`runtime/tbmap.h`) and its card in `runtime/battle_types.cpp`. Something the rules of a
  level can ask or do: an entry in `runtime/rule_operations.cpp`.
- A thing the HD look draws in a battle: placed in the world, not on the screen, and added to `scene::Drawing` (`runtime/scene_drawing.h`);
  which things a view shows: `runtime/scene.h`.
- A 3D shape of ours in place of the disc's (a vehicle, an animal, a tree...): a model in `tools/shapes/models/`, put in `hd/shapes_*.dat` by
  `tools/hd_shapes.py`. Seats, muzzles and sizes stay the game's: the rules read them from the disc.
- A setting: `runtime/settings.h` / `settings.cpp`, which the game and the launcher share.
- Words the launcher shows: `T(L"...")` or `TF` in the code, their Italian and Spanish in `launcher/words.inc` (`words.h`).
- A notice over the game's picture (`notice_show`): English in the code, Italian and Spanish in `runtime/notice_words.inc`.

## Reference files
- Game RAM addresses as named constants: the top of `runtime/six.cpp` and `runtime/online_view.cpp`.
- A platform split: `runtime/platform.cpp` and `runtime/sdl/platform_sdl.cpp`, shared parts in `platform_common.cpp`.
- A build script: `build.sh` (usage header, overridable variables, `set -eu`).
