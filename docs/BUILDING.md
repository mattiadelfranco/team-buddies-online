# Building

Building needs your own disc image of *Team Buddies* (Europe, SCES-02986): the recompiler reads the game's
executables from it, and `converter/` makes `game_data/` of its data, beside the program, which reads only that
(`runtime` makes it again too, when the disc image is there). Nothing from the game is in this repository but how its
maps are laid out and their rules (`levels/README.md`).

Stack: C++17, MSVC (Visual Studio 2022 Build Tools, C++ workload + Windows SDK), XAudio2, Direct2D/DirectWrite
(launcher), SDL3 3.4.4 or newer for controllers and the renderer (`third_party/SDL3`, zlib
licence; `SDL3.dll` is copied next to the exe).

```
build.bat            :: recompile from "..\Team Buddies.cue" and build everything
build.bat runtime    :: rebuild only the runtime (and the launcher)
build.bat launcher   :: rebuild only the launcher
```

Set `DISC=path\to\game.cue` to use another location for the disc image, `GEN` for the recompiled code's folder
(default `generated\`), `RECOMP_FLAGS` (e.g. `--no-patches`) and `SEEDS` for the hand-written seeds file (default
`extra_seeds_pal.txt`). The result is in `build\`
(`TeamBuddiesLauncher.exe`, `TeamBuddiesEU.exe`, `SDL3.dll`). `build.bat sdl` makes `build\TeamBuddiesSDL.exe`,
a test build of the Linux code paths (SDL3 platform layer, Vulkan renderer) on Windows; it is not shipped.

The Windows game draws with the SDL GPU renderer of Linux and macOS (`game/renderer/gpu_sdlgpu.cpp`, `sdl_present.cpp`) in a
Win32 window; sound and input are Win32 too. It takes the first of these that starts: Direct3D 12, Vulkan. A start that died early makes the next one begin a step further for a week (`<ini>.gpu`, `platform.cpp`). On every system
a game that can't be drawn ends with a code of `shared/game_exit.h`, and the launcher tells the player: 40 when no hardware
renderer starts, 41 when the graphics card goes away or refuses every frame. The launcher asks before a battle with
`--check-graphics`, which ends with 0 or 40. On a machine without a card, tests set `TB_RENDERER=software`:
the battle runs and nothing of it is drawn (`game/renderer/undrawn.cpp`).

**Windows programs built on Linux (clang-cl), for testing:** `tools/build_clangcl.sh` builds the same Windows
game and launcher on Linux, with the same sources and switches as `build.bat`, using LLVM's `clang-cl`,
`lld-link` and `llvm-rc` (an official LLVM release) against the MSVC CRT and the Windows SDK as
[xwin](https://github.com/Jake-Shadle/xwin) lays them out (`xwin --accept-license splat --output <dir>`; this
downloads Microsoft's packages, under Microsoft's licence). Releases are still built with MSVC; this build is for
contributors without Windows and as a second compiler's check of the code.

```
tools/build_clangcl.sh            # recompile from "../Team Buddies.cue" and build everything
tools/build_clangcl.sh runtime    # rebuild only the runtime (and the launcher)
tools/build_clangcl.sh launcher   # rebuild only the launcher
```

`LLVM` (the LLVM release folder, default `~/toolchains/LLVM-23.1.3-Linux-X64`), `XWIN` (xwin's output, default
`~/toolchains/xwin`), `OUT` (default `build-clangcl/`), `DISC`, `GEN`, `RECOMP_FLAGS`, `SEEDS`, `GAME`, `JOBS` and
`CXX` (the host compiler for the recompiler) can be set. It adds `-fwrapv` and `-ffp-contract=off` to build.bat's
switches, so the game runs the same as the MSVC build and plays online with it.

**Linux:** GCC or Clang (C++17) and SDL 3.4.4 or newer (`pkg-config sdl3`, or `SDL3_DIR` = its install prefix, whose
`libSDL3.so.0` is then copied next to the game). The window, sound, controllers and the Vulkan renderer (SDL
GPU) come from SDL3. The launcher (`TeamBuddiesLauncher`) draws with SDL3 too; it opens the system's libcurl
and libcrypto only when it updates.

```
./build.sh            # recompile from "../Team Buddies.cue" and build everything
./build.sh runtime    # rebuild only the runtime (and the launcher)
./build.sh launcher   # rebuild only the launcher
```

`DISC`, `OUT` (default `build-linux/`), `GEN`, `RECOMP_FLAGS`, `SEEDS`, `GAME`, `CXX` and `JOBS` can be set. The game links its C++ runtime in and
finds `libSDL3.so.0` next to itself, so the build folder runs as it is.

**macOS (Apple Silicon):** Xcode command line tools and `brew install sdl3 molten-vk` (or `SDL3_DIR` = SDL3's
install prefix). The programs are built for macOS 26 or newer (`MACOSX_DEPLOYMENT_TARGET`).
The Vulkan renderer runs on Metal through MoltenVK. The launcher is the Linux one (SDL3);
for updates it uses the system's libcurl, CommonCrypto and Security.framework.

```
./build_mac.sh            # recompile from "../Team Buddies.cue" and build everything
./build_mac.sh runtime    # rebuild only the runtime (and the launcher)
./build_mac.sh launcher   # rebuild only the launcher
```

`DISC`, `OUT` (default `build-macos/`), `GEN` (the recompiled code, default `generated/`), `RECOMP_FLAGS`,
`SEEDS` (default `extra_seeds_pal.txt`), `GAME`, `CXX` and `JOBS` can be set. `libSDL3.0.dylib` and `libMoltenVK.dylib`
are copied next to the game and everything is signed ad hoc (not notarized). It builds with `-ffp-contract=off`
so arm64 rounds floats like x86 and online play stays in step with Windows and Linux.

**What belongs to the disc.** The port's patches and hooks in the console's libraries are in
`recomp/region_pal.inc`; the recompiler takes only the disc they are for. The runtime's RAM addresses are in
`game/recompiled/region_pal.inc`. The port was born on the USA build (SLUS-00869), so the runtime still names a place by its address
there and `ra(address)` (`game/recompiled/region.h`) gives SCES-02986's; the USA disc itself is no longer supported. The runtime takes the disc its recompiled code names (`game_exe()`, `game_code()` in `rec.h`: the saves
go to `savedata/SCES-02986/`) and runs at the PAL rate (the display mode the game sets picks 314 lines of 2168 cycles,
49.75 Hz, or NTSC's 263 of 2152).

`GAME` names the game's file, `TeamBuddiesEU` unless set, and the folders of its objects (`obj-TeamBuddiesEU/`,
`gen-TeamBuddiesEU/`). `extra_seeds_pal.txt` holds the code the recompiler misses. `RECOMP_FLAGS=--no-patches` recompiles a
disc plain, without any patch table, to study it. The battles' two
programs are not recompiled: they are code of ours, in `game/battle/`. The extra maps are built from the disc's archive (`game/data/made_maps.cpp`: the level
block starts at entry 513) but keep Quarry's loading picture.

**Shaders:** `game/renderer/shaders/*.hlsl` are the one source of all the renderers. After editing them run
`python tools/build_shaders.py`: it writes the
SPIR-V for Vulkan (`game/renderer/shaders/shaders_spirv.inc`), with DXC (SPIR-V support; `DXC` = its path), and the shaders of
Direct3D 12 (`game/renderer/shaders/shaders_d3d12.inc`). The outputs are committed, so building needs no shader compiler; the
Windows builds stop when the Direct3D 12 ones were not made from the HLSL at hand.

## Layout

| Folder | What it is |
|---|---|
| `recomp/` | The recompiler: reads the executables from the disc image and writes C++ to `generated/` |
| `converter/` | `convert_disc`: makes the game's data files (`game_data/`) from the disc, once, on the player's PC |
| `levels/` | How the game's maps are laid out and their rules, texts which the game reads beside `game_data/` (`levels/README.md`) |
| `game/battle/` | The rules of a battle, a folder for each subject (`ai`, `buddies`, `crates`, `weapons`, `vehicles`, `teams`, `rules`, `map`...) |
| `game/hd/`, `game/hud/`, `game/menus/` | How a battle looks, what is read over it, and the game's menus drawn again |
| `game/renderer/` | From triangles to the window (SDL GPU), with the HLSL in `shaders/` and what `tools/build_shaders.py` makes of it |
| `game/online/` | Rooms, the match over the network, rollback, UPnP |
| `game/platform/` | Window, audio, input: `windows/` (Win32) and `sdl/` (SDL3: Linux, macOS) |
| `game/console/`, `game/recompiled/` | Native replacement of the PS1 hardware and kernel, and the bridge to the recompiled code |
| `game/tests/` | The routines of a battle, one by one, against what an earlier game did (`tools/same_routines.py`) |
| `shared/` | What the game and the launcher both need |
| `launcher/` | `TeamBuddiesLauncher`: settings, disc choice, patch notes and Play (Direct2D on Windows, SDL3 on Linux and macOS) |
| `server/` | `tbmatch`, the matchmaking and relay server for online play (Linux: `g++ -std=c++17 -O2 -static -o tbmatch tbmatch.cpp`; `sudo sh server/install.sh` runs it as a systemd service) |
| `tools/` | Small helpers (disc file lister/extractor, icon, README pictures, HD text catalogue, release package) |
| `generated/` | Output of the recompiler: the game's code, never committed or published on its own |
| `build/` | Build output |

## How it works

1. `recomp` parses `SYSTEM.CNF` and `OVERLAY.DAT` to find the main executable and its code overlays (SYS,
   ENG, GAME, MNU, ROT, MPLR, TUTO), discovers functions (call targets, function pointers in data, jump
   tables) and emits one C++ function per MIPS function.
   The battles' programs (ENG, GAME) are left out, since their routines are functions of ours, and so are the menus,
   the story's map and the tutorial (MNU, MPLR, ROT, TUTO): the port has its own way into a battle, and the story runs on
   a game of its own.
2. Overlays that share an address are told apart at run time by checking which one is
   currently in memory.
3. Code the recompiler missed runs in a fallback interpreter and is logged to `misses.txt`. Every build feeds
   the hand-written `extra_seeds_pal.txt` back into the recompiler; `build.bat misses` (`./build.sh misses`,
   `./build_mac.sh misses`) feeds `misses.txt` in as well, so a rebuild turns that code into native code. A
   plain build leaves `misses.txt` out on purpose: online play needs the same game build on every platform, so
   move a real find into `extra_seeds_pal.txt` instead.

## Checks

`tools/check.sh` runs without the disc image, on Linux and macOS:

```
sh tools/check.sh fast   # seconds: nothing from the game in the repository, shell and Python syntax, shader includes up to date,
                         # AGENTS.md / CONTEXT.md / CLAUDE.md present, AGENTS.md under 4 KiB, the paths they name exist
sh tools/check.sh full   # fast, then every C++ source of the Linux and macOS builds, syntax only, warnings as errors
```

`full` also checks the boundaries between the folders in `tools/arch_policy.json` with `tools/check_arch.py` (its
tests: `python3 -m unittest discover -s tools/tests`): the server and the recompiler include only their own files, the
launcher nothing of the game, the rules of a battle nothing of how it is shown or sent, Windows headers sit behind `_WIN32` outside the
folders called `windows`, and the port names the game's addresses through `ra()` (`game/recompiled/region.h`). A known
exception goes in the policy's `baseline`, which may only shrink: an entry no longer found fails.

`git config --local core.hooksPath .githooks` (once per clone) runs `fast` on the staged files before each commit and
`full` before each push. CI (`.github/workflows/quality.yml`) runs `full` on Linux and compiles the Windows-only
sources with MSVC, on every pull request and push to `main`. None of them builds or plays the game: that still needs
the disc (below).

## Testing

The game runs unattended with test-only environment variables (listed in `CHANGELOG.md`): `TB_INPUT` plays a
scripted pad (`700=start;712=;...`: pressed at vblank 700, released at 712), `TB_FRAMES` quits after that many
vblanks, `TB_SHOT_AT` / `TB_SHOT_DIR` save screenshots, `TB_HIDDEN` runs without a window or sound, `TB_TURBO`
fast-forwards. On Windows `TB_GPU_API` (`d3d12`, `vulkan`, `plain`) picks what draws, and `TB_GPU_FAIL` (a list of those
names, or `renderer`) makes them fail, to see the game take the next one. With `log_level = 2` the log has a RAM fingerprint per second: emulation must stay deterministic,
so the same input gives the same fingerprints whatever the graphics settings.

**An online battle by yourself.** Build with `BOT=1` (`BOT=1 ./build_mac.sh`), open a room in that build's launcher and run
`python3 tools/online_bot.py CODE --game <build folder>/TeamBuddiesEU --disc <disc.cue>`: a player called BOT joins and plays
against you. It is the same game once more, unseen, with nobody at the pad (`game/online/online_bot.h`); `--lag` and `--loss` make its
connection a bad one. Never package a build made with `BOT=1`: in a player's hands it is a way to cheat.

## Release package

No package holds anything from the game. It has the game's program without the game's code (`engine` mode of the
build scripts, no disc needed), and `maker/`: the converter of the disc's data, the recompiler and LLVM's clang
and lld, with which the launcher makes `game_data/` and `<game>.code` from the player's own disc at the first start (`recomp/make_game.cpp`, `launcher/pages/first_start.cpp`), and again
after an update that changes them (`VERSION` in `converter/game_data.h`, `maker/id.txt`). Players download and install nothing else.

**There are two games.** Online and Offline Battle run this branch's program. Story Mode runs the 0.19 game as it was, from the branch
`stable-0.19`, which only gets corrections; `tools/package_story.sh` there makes its archive, one for each system. The package scripts
take it in `STORY=<archive>` and put it whole in `maker/`, with its hash in `maker/story.id`. On the player's PC the launcher has
`make_game` unpack it into `story/` and make its code in the background, once the battles' game is there (`launcher/services/story_game.cpp`), and
starts it as `story/TeamBuddiesEU --story <the launcher's folder>`: the settings and the saves stay where they always were. The story's
game alone writes the saves; the battles' game reads the player's options from them once, the first time (`game/app/story_options.cpp`).
From then on they are the `battle_*` lines of `teambuddies.ini`.
In a build of one's own without `maker/`, Story Mode works once that branch is built into `story/` beside the launcher
(`OUT=<build folder>/story` with `./build.sh` or `./build_mac.sh` there).

For each system, build into one folder the game's program and the launcher, then package it:

| | Program | Launcher | Package |
|---|---|---|---|
| Windows (made on Linux or macOS) | `tools/build_clangcl.sh engine` | `tools/build_clangcl.sh launcher` | `tools/package_win.sh 0.2.0 <source url>` |
| Linux | `./build.sh engine` | `./build.sh launcher` | `tools/package_linux.sh 0.2.0 <source url>` |
| macOS | `./build_mac.sh engine` | `./build_mac.sh launcher` | `tools/package_mac.sh 0.2.0 <source url>` |

`LLVM` is the folder of the clang to ship **for that system** (an official LLVM release; `LLD` if lld is elsewhere, `TOOL_LIBS`
the libraries they need beside them, which go in `maker/lib/`). For macOS `tools/fetch_llvm_mac.sh` gets one
that runs on older versions than the one it is packaged on. Use the same LLVM version for every system: online play
needs the same float results.

Then the file that players download, one to open on each system, from the archive just made:

| | Package | Holds the archive's files and puts them in |
|---|---|---|
| Windows | `tools/package_app_win.sh 0.2.0` (`LLVM` and `XWIN` as for the build) | `%LOCALAPPDATA%\Team Buddies Online` |
| Linux | `tools/package_app_linux.sh 0.2.0` (needs `mksquashfs` with zstd) | `~/.local/share/Team Buddies Online` |
| macOS | `tools/package_app_mac.sh 0.2.0` (on a Mac) | `~/Library/Application Support/Team Buddies Online` |

Their start programs (`launcher/boot/`, `tools/appimage/AppRun`) write the files only when that folder has none, when a copy was cut
short, or when theirs are newer by `CHANGELOG.md`, then start the launcher there. The launcher updates that folder from the
archives, so a release needs both.

The scripts write `dist/TeamBuddies-<version>-<system>` and its line in `dist/SHA256SUMS.txt`. They copy an explicit list of
files, so settings, logs, saves and anything from the disc never end up in it, and stop when a program is older than its
source or was built with the game's code. They drop the old `SHA256SUMS.txt.sig`: sign after the last one.

The package also holds the launcher a second time as `TeamBuddies`, once the USA disc's game: the launchers up to 0.17.0
refuse an update without a program of that name.

### Signed updates

The Windows launcher installs a newer release by itself (`launcher/windows/update.cpp`) only when the release's
`SHA256SUMS.txt` is signed with the maintainer's key: `SHA256SUMS.txt.sig`, base64 of an ECDSA P-256
signature, checked against the public key compiled into the launcher (`launcher/services/release_key.inc`). The zip's
SHA-256 must be the signed one, the zip may hold only the release's files and its `CHANGELOG.md` must name the
version of the tag; files are swapped by renaming, with every file put back if a step fails.

Team Buddies Online's key was made with openssl (`tools/sign_editor.sh key`) and signs on Linux or macOS:
`tools/sign_release.sh <private.pem>` after the last package script, on the `dist/` of every system together. A key made on
Windows uses these instead:

- `tools\release_key.ps1` makes the key once (`%USERPROFILE%\.team-buddies\release-signing.key`, or
  `TB_RELEASE_KEY`; readable by that Windows user only) and writes `launcher\services\release_key.inc`. Keep an offline
  backup of the key file: without it, launchers cannot install later releases by themselves.
- `tools\sign_release.ps1` writes `dist\SHA256SUMS.txt.sig` and checks it against `release_key.inc`.
  The package scripts delete a signature they make stale, so run it after the last one. Upload the `.sig` with the other assets.
