# Building

The programs build without a disc image, and the battles are played without one: their code and all that they read is in this repository.
Of your own disc image of *Team Buddies* (Europe, SCES-02986) the battles only take the Buddies' voices, which `converter/` puts in
`game_data/` beside the game; the builds do it when they find the image. Story Mode needs the disc. What there is here of the disc's
numbers is in `AGENTS.md`, "Rules for every change".

Stack: C++17, MSVC (Visual Studio 2022 Build Tools, C++ workload + Windows SDK), Direct2D/DirectWrite
(launcher), SDL3 3.4.4 or newer for controllers, sound and the renderer (`third_party/SDL3`, zlib
licence; `SDL3.dll` is copied next to the exe).

```
build.bat            :: build everything, and game_data\ from "..\Team Buddies.cue" when it is there
build.bat launcher   :: build only the launcher
```

Set `DISC=path\to\game.cue` to use another location for the disc image. The result is in `build\`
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
tools/build_clangcl.sh            # build everything, and game_data/ from "../Team Buddies.cue" when it is there
tools/build_clangcl.sh launcher   # build only the launcher
```

`LLVM` (the LLVM release folder, default `~/toolchains/LLVM-23.1.3-Linux-X64`), `XWIN` (xwin's output, default
`~/toolchains/xwin`), `OUT` (default `build-clangcl/`), `DISC`, `GAME`, `JOBS` and
`CXX` (the host compiler, for the converter that makes `game_data/` here) can be set. It adds `-fwrapv` and `-ffp-contract=off` to build.bat's
switches, so the game runs the same as the MSVC build and plays online with it.

**Linux:** GCC or Clang (C++17) and SDL 3.4.4 or newer (`pkg-config sdl3`, or `SDL3_DIR` = its install prefix, whose
`libSDL3.so.0` is then copied next to the game). The window, sound, controllers and the Vulkan renderer (SDL
GPU) come from SDL3. The launcher (`TeamBuddiesLauncher`) draws with SDL3 too; it opens the system's libcurl
and libcrypto only when it updates.

```
./build.sh            # build everything, and game_data/ from "../Team Buddies.cue" when it is there
./build.sh launcher   # build only the launcher
```

`DISC`, `OUT` (default `build-linux/`), `GAME`, `CXX` and `JOBS` can be set. The game links its C++ runtime in and
finds `libSDL3.so.0` next to itself, so the build folder runs as it is.

**macOS (Apple Silicon):** Xcode command line tools and `brew install sdl3 molten-vk` (or `SDL3_DIR` = SDL3's
install prefix). The programs are built for macOS 26 or newer (`MACOSX_DEPLOYMENT_TARGET`).
The Vulkan renderer runs on Metal through MoltenVK. The launcher is the Linux one (SDL3);
for updates it uses the system's libcurl, CommonCrypto and Security.framework.

```
./build_mac.sh            # build everything, and game_data/ from "../Team Buddies.cue" when it is there
./build_mac.sh launcher   # build only the launcher
```

`DISC`, `OUT` (default `build-macos/`), `GAME`, `CXX` and `JOBS` can be set. `libSDL3.0.dylib` and `libMoltenVK.dylib`
are copied next to the game and everything is signed ad hoc (not notarized). It builds with `-ffp-contract=off`
so arm64 rounds floats like x86 and online play stays in step with Windows and Linux.

**Addresses.** The rules of a battle keep what they know in an image of the PlayStation's memory, at the places the game had
there. The port was born on the USA build (SLUS-00869), so the code names a place by its address on that disc and `ra(address)`
(`game/recompiled/region.h`, `region_pal.inc`) gives SCES-02986's; the USA disc itself is no longer supported. The saves go to
`savedata/SCES-02986/`, and the game runs at the PAL rate (314 lines of 2168 cycles, 49.75 Hz).

`GAME` names the game's file, `TeamBuddiesEU` unless set, and the folder of its objects (`obj-TeamBuddiesEU/`). The extra maps
are built from the disc's archive (`game/data/made_maps.cpp`: the level block starts at entry 513) but keep Quarry's loading picture.

**Shaders:** `game/renderer/shaders/*.hlsl` are the one source of all the renderers. After editing them run
`python tools/build_shaders.py`: it writes the
SPIR-V for Vulkan (`game/renderer/shaders/shaders_spirv.inc`), with DXC (SPIR-V support; `DXC` = its path), and the shaders of
Direct3D 12 (`game/renderer/shaders/shaders_d3d12.inc`). The outputs are committed, so building needs no shader compiler; the
Windows builds stop when the Direct3D 12 ones were not made from the HLSL at hand.

## Android
`ANDROID_HOME=<SDK> SDL3_SOURCE=<sources of SDL3> ./build_android.sh` makes one APK with the launcher and the battles. To play online
with the PCs of a release, build from its tag with only the phone's commits on top: the rooms compare the version, `PROTO` and the
texts, and `--online-ids` of the two builds must print the same.

`KIND=release` makes the players' package, not signed. `tools/sign_android.sh` signs it, on any computer that has the SDK's build tools,
with a key that stays offline like the one of the updates, and its password in a file beside it. Every later version has to be signed
with the same key: Android installs no update signed with another, and a lost key can't be made again.

## Layout

| Folder | What it is |
|---|---|
| `converter/` | `convert_disc`: makes files of ours of the voices on the disc (`game_data/`), once, on the player's PC; `make_game/`: what the launcher runs to have that done, and Story Mode's game made |
| `levels/`, `values/`, `animations/`, `models/`, `sounds/` | What battles are made of, texts and sounds of ours: the maps and their rules, the numbers, how things move, what they measure, what is heard (a `README.md` in each) |
| `game/battle/` | The rules of a battle, a folder for each subject (`ai`, `buddies`, `crates`, `weapons`, `vehicles`, `teams`, `rules`, `map`...) |
| `game/hd/`, `game/hud/`, `game/menus/` | How a battle looks, what is read over it, and the game's menus drawn again |
| `game/renderer/` | From triangles to the window (SDL GPU), with the HLSL in `shaders/` and what `tools/build_shaders.py` makes of it |
| `game/online/` | Rooms, the match over the network, rollback, UPnP |
| `game/platform/` | Window, audio, input: `windows/` (Win32) and `sdl/` (SDL3: Linux, macOS) |
| `game/console/`, `game/recompiled/` | What is left of the PS1: its memory, a few of its chips, and the addresses of the game's data |
| `game/tests/` | The routines of a battle, one by one, against what an earlier game did (`tools/same_routines.py`) |
| `shared/` | What the game and the launcher both need |
| `launcher/` | `TeamBuddiesLauncher`: settings, disc choice, patch notes and Play (Direct2D on Windows, SDL3 on Linux and macOS) |
| `server/` | `tbmatch`, the matchmaking and relay server for online play (Linux: `g++ -std=c++17 -O2 -static -o tbmatch tbmatch.cpp`; `sudo sh server/install.sh` runs it as a systemd service) |
| `tools/` | Small helpers (disc file lister/extractor, icon, README pictures, HD text catalogue, release package) |
| `build/` | Build output |

## How it works

1. The game reads our texts and sounds, and makes of them the files that a battle is loaded from (`game/data/disc_files.h`).
   With a disc, `convert_disc` reads it once and writes the voices to `game_data/`. They are only heard: no rule asks for them.
2. Every routine of a battle is a C++ function in `game/battle/`, written to do the same as
   the one the disc has: a comment beside it says which (`ENG 800A5EA4`, `GAME 800E939C`: the program and the address).
3. A battle comes out the same on every PC of a match: its rules use whole numbers and the shared memory image, and none of what is
   drawn, heard or set on this PC (the boundary `battle` of `tools/arch_policy.json`).

The original game's own code runs in Story Mode alone, which is a game of its own (below).

## Checks

`tools/check.sh` runs without the disc image, on Linux and macOS:

```
sh tools/check.sh fast   # seconds: nothing from the game in the repository, shell and Python syntax, shader includes up to date,
                         # AGENTS.md / CONTEXT.md / CLAUDE.md present, AGENTS.md under 4 KiB, the paths they name exist
sh tools/check.sh full   # fast, then every C++ source of the Linux and macOS builds, syntax only, warnings as errors
```

`full` also checks the boundaries between the folders in `tools/arch_policy.json` with `tools/check_arch.py` (its
tests: `python3 -m unittest discover -s tools/tests`): the server and the converter include only their own files, the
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

**The launcher with keys and a controller.** `TB_LAUNCHER_SHOTS=<folder>/ ./TeamBuddiesLauncher` draws every screen of the launcher to a
PNG there, without a window (the folder must exist; `SDL_VIDEODRIVER=dummy` where there is no display). With `TB_LAUNCHER_REACH=1` each
screen is also checked: from where the selection starts, the arrows must reach everything the screen lets you press (`ui::unreachable`,
`launcher/ui/ui.cpp`). A screen that fails is a line `unreachable: <png>: N of M` with the places, and the run ends with status 1.
`tools/check.sh` only compiles, so it cannot run this: run it after a change to a page of the launcher.
With `TB_LAUNCHER_PHONE=1` and `TB_LAUNCHER_SHOTS_SIZE=923x411` the screens are those of a phone (640x360 is the smallest).

## Release package

No package holds anything from the game. It has the game's program (`engine` mode of the build scripts) and `maker/`: the converter of
the disc's voices, with which the launcher makes `game_data/` in the background once the player has chosen a disc
(`converter/make_game/make_game.cpp`, `launcher/services/buddy_voices.cpp`), and again after an update that changes it (`VERSION` in
`converter/game_data.h`); and LLVM's clang and lld, for Story Mode alone. Players download and install nothing else.

**There are two games.** Online and Offline Battle run this branch's program. Story Mode runs the 0.19 game as it was, from the branch
`stable-0.19`, which only gets corrections and still translates the code of the disc on the player's PC; `tools/package_story.sh` there makes its archive, one for each system. The package scripts
take it in `STORY=<archive>` and put it whole in `maker/`, with its hash in `maker/story.id`. On the player's PC the launcher has
`make_game` unpack it into `story/` and make its code in the background, after `game_data/` (`launcher/services/story_game.cpp`), and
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
| Windows | `tools/package_app_win.sh 0.2.0` (`LLVM` and `XWIN` as for the build) | `%LOCALAPPDATA%\Team Buddies Online 0.20` |
| Linux | `tools/package_app_linux.sh 0.2.0` (needs `mksquashfs` with zstd) | `~/.local/share/Team Buddies Online 0.20` |
| macOS | `tools/package_app_mac.sh 0.2.0` (on a Mac) | `~/Library/Application Support/Team Buddies Online 0.20` |

Their start programs (`launcher/boot/`, `tools/appimage/AppRun`) write the files only when that folder has none, when a copy was cut
short, or when theirs are newer by `CHANGELOG.md`, then start the launcher there. The launcher updates that folder from the
archives, so a release needs both.

That folder's name (`launcher/boot/install.h`) is the line between the versions up to 0.19, in `Team Buddies Online`, and those from 0.20
on: both can be installed and open together. The first time, the launcher copies what is the player's from the folder of the older one,
which it only reads (`launcher/services/earlier_install.cpp`). Betas and definitive versions share the folder, so nothing is lost between them.

### Betas

A beta's version is `0.20.0-beta1`, in `CHANGELOG.md`'s heading, in the tag (`v0.20.0-beta1`) and for the package scripts, which give its
files to open a name of their own (`Team-Buddies-Online-Beta-...`). Publish it as a **pre-release** (`gh release create --prerelease`):
GitHub never calls one the latest, which is all that the launchers up to 0.19 look at. The launchers from 0.20 on read the list of
releases (`newest_release`): a beta is offered the newest of all, betas and definitive ones; a definitive version only the definitive ones.
The definitive 0.20.0 reaches who has a beta in any case; who has 0.19 is offered it only if it is marked as the latest. Then the
launcher of 0.19 installs it in its own folder, with the saves that are there.

The scripts write `dist/TeamBuddies-<version>-<system>` and its line in `dist/SHA256SUMS.txt`. They copy an explicit list of
files, so settings, logs, saves and anything from the disc never end up in it, and stop when a program is older than its
source or is the one for tests. They drop the old `SHA256SUMS.txt.sig`: sign after the last one.

Keep the `.pdb` files of every Windows release, and the unstripped programs of the others: the players' problem reports say where the game
stopped as `TeamBuddiesEU.exe+0x1A2B3C`, and only those files tell which routine it is.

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
