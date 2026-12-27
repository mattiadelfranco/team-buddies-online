<p align="center"><img src="docs/images/banner.png" width="100%" alt="Team Buddies Online: native for Windows, Linux and Mac"></p>

<p align="center">
  <a href="https://www.tbonline.it">Website</a> ·
  <a href="#online-play">Online play</a> ·
  <a href="#getting-started">Getting started</a> ·
  <a href="#controls">Controls</a> ·
  <a href="#custom-levels-and-the-level-editor">Custom levels</a> ·
  <a href="docs/PLAYING.md">Players' guide</a> ·
  <a href="docs/BUILDING.md">Building</a> ·
  <a href="CHANGELOG.md">Changes</a> ·
  <a href="https://discord.gg/WtsFn2d9ad">Discord</a> ·
  <a href="https://www.facebook.com/teambuddiesonline">Facebook</a> ·
  <a href="#credits">Credits</a>
</p>

**Team Buddies Online** brings *Team Buddies* (PlayStation, 2000) to the PC with online play at its centre: 2 to 6
players, each with a whole screen, from a launcher that finds the room, sets up the battle and starts everyone together.

It is a native 64-bit program for Windows, Linux and macOS (Apple Silicon), with no emulator and no BIOS file: the game's
own program is statically recompiled to C++, and native code takes the place of the PlayStation hardware.

It is a fork of
[LostTheCodeInside/team-buddies-revival-pc](https://github.com/LostTheCodeInside/team-buddies-revival-pc), the port that
made all of this possible. See [Credits](#credits).

**[Visit the website, tbonline.it](https://www.tbonline.it)** for the downloads, the rooms open right now and the community's newest maps.

**[Join the official Discord server](https://discord.gg/WtsFn2d9ad)** for support, bug reports and news. The launcher's
menu links to it too.

**[Follow the Facebook page](https://www.facebook.com/teambuddiesonline)** for news about the game and its level editor.

> [!IMPORTANT]
> Bring your own disc: you need a disc image of the **European** release
> ([which one](#supported-disc)). Nothing from the game is included.

<p align="center">
  <img src="docs/images/launcher-online.png" width="49%" alt="The launcher's waiting room: players, rules and chat">
  <img src="docs/images/launcher-solo.png" width="49%" alt="A battle for two players on one PC, set up in the launcher">
  <img src="docs/images/launcher-buttons.png" width="49%" alt="Keyboard and mouse buttons, with the Modern and Classic presets">
  <img src="docs/images/launcher-settings.png" width="49%" alt="Game settings, with the European disc's language">
</p>

## Features

| Feature | In this port (and on the PlayStation) |
|:---:|---|
| <img src="docs/images/tile-online.svg" width="36" alt=""><br>**Multiplayer** | [Online](#online-play) for 2–6 players with a whole screen each (experimental), or up to 4 on one PC<br><sub>PlayStation: up to 4 on one TV</sub> |
| <img src="docs/images/tile-launcher.svg" width="36" alt=""><br>**Launcher** | Online rooms and chat, battles on one PC with friends and computer teams, custom levels, the level editor, settings and saves; it recognises your disc and starts the right game |
| <img src="docs/images/tile-controllers.svg" width="36" alt=""><br>**Controls** | [WASD and mouse](#controls), or Xbox, DualSense, DualShock 4, Switch Pro and more, with rumble and analog movement; every key and button can be changed |
| <img src="docs/images/tile-picture.svg" width="36" alt=""><br>**Picture** | 16:9 from the start, 1x–8x or your screen's resolution, FXAA, MSAA and SSAA, xBR and AI texture filters; the HUD, the menus and every letter drawn at your screen's resolution, the HUD as big as you like<br><sub>PlayStation: 320×240, 4:3</sub> |
| <img src="docs/images/tile-framerate.svg" width="36" alt=""><br>**Frame&nbsp;rate** | 60 fps or more (up to 500, or your monitor's rate) at the game's own speed<br><sub>PlayStation: 30 fps in battle</sub> |
| <img src="docs/images/tile-loading.svg" width="36" alt=""><br>**Loading** | Straight to the main menu, and loading screens that run as fast as the PC allows, online too<br><sub>PlayStation: up to 12 seconds</sub> |
| <img src="docs/images/tile-saves.svg" width="36" alt=""><br>**Saves** | Files, kept apart for each disc, with the previous version of each<br><sub>PlayStation: memory card</sub> |
| <img src="docs/images/tile-discord.svg" width="36" alt=""><br>**Discord** | Your status shows what you are playing, from when the launcher opens |

The **HUD** puts health above ammo at the bottom left and the timer at the top, drawn anew at your screen's resolution.

**HD graphics (BETA)** draw the ground, the scenery, the crates, the vehicles, the weapons and the effects in a new look. They are
off at first: the switch is at the bottom of the launcher. Players with and without them can share a room.

The hardware renderer uses Direct3D 12 on Windows (Vulkan where the graphics card lacks it) and Vulkan on Linux and
macOS; a software renderer (the one used without either) draws the original picture.

## Supported disc

The European disc **SCES-02986**, in English, Spanish and Italian (the language is picked in the launcher). The launcher makes
the game from it the first time (a few minutes at most).

The USA disc (SLUS-00869) and the other European one (SCES-01923, in English, French and German) worked up to version 0.17.0
and are no longer supported. Their saves stay in `savedata`.

## Getting started

1. **Download** the file for your system from the [releases](https://github.com/mattiadelfranco/team-buddies-online/releases):
   `Team-Buddies-Online-Windows.exe`, `Team-Buddies-Online-Mac.zip` or `Team-Buddies-Online-Linux.AppImage`.
2. **Open it.** On Linux allow it to run as a program first (its Properties, or `chmod +x`).
3. **Choose the `.cue`** of your disc: the launcher makes the game from it, once. Then play **Online**, an **Offline Battle** or in **Story Mode**.

The programs are not signed with a Windows or Apple certificate, so the system may ask you to confirm the first time.

To build it yourself instead:

| System | Build with | To play |
|---|---|---|
| **Windows** | `build.bat`, Visual Studio 2022 Build Tools (C++) | Windows 10/11 64-bit, a graphics card with Direct3D 12 or Vulkan (without one, the original picture only) |
| **Linux**<br>(experimental) | `./build.sh`, GCC or Clang and SDL 3.4 | x86-64, X11 or Wayland; Vulkan drivers for the hardware renderer |
| **Mac**<br>(experimental) | `./build_mac.sh`, Apple clang, SDL 3.4 and MoltenVK | Apple Silicon (M1 or later), macOS 26 or newer |

Every step is in [docs/BUILDING.md](docs/BUILDING.md).

The launcher looks for new versions in this repository's releases and installs only those signed with this project's key.

## Online play

Open the launcher's **Online** page and pick a name:

| Choose | To |
|---|---|
| **Quick Match** | join a game with other players (up to 6) |
| **New public room** | make a room that anyone can join |
| **New private room** | make a room only for those you give its 5-letter code |
| **A room code** | join a friend's room |
| **Open rooms** | pick a public room from the list, each with its host's version and disc; the ones you can't join say what to fix |

1. **Waiting room**, in the launcher: who is there, their ping, who is ready, and a chat.
2. **Battle:** the host picks the type, map, limit and toys. Every map, battle type and toy is open, whatever your story
   progress, custom levels too: players who lack the host's level get it before the start.
3. **Rules:** the host decides what the radar shows and whether players see each other's health and buddies.
4. **Start:** every game opens straight in the battle. When it ends the room is back in the launcher, ready for the
   next one.

In the battle each player's nickname is over the buddy they steer. Opening the pause menu stops only you, not the
others. If a player leaves, the others play on; if the host leaves, the battle is played to its end and then the session
is over.

On the SCES-02986 disc a match runs in English, but each player can read the game's text in their own language.

**The server.** No port forwarding is needed: a matchmaking server connects the players and passes their data along where
a direct connection fails. The default one is this project's, `server.tbonline.it`; you can run your own
([server/](server/), the `match_server` setting) or connect by address.

**The referee.** In a room the server decides every frame's inputs, so one late player does not stop the others, a battle
can go on without its host, and with three or more players a game that goes out of step drops out alone. The host can
turn it off (*Server referee*) for players very far from the server.

> [!NOTE]
> Online play is still experimental: expect some connection problems or desyncs. Everyone needs the same disc and the same
> version of the source, so this version does not play with the original project's releases. More in the [players' guide](docs/PLAYING.md#online-play-2-6-players).

## Controls

Keyboard and mouse, as they come (*Modern*):

| Action | Keys | Mouse |
|---|---|---|
| Move | W A S D, arrows | |
| Fire, pick up, throw a crate | F | left button |
| Break a crate | Left Shift | double click of the right button, back button |
| Get in or out of a vehicle, taunt | Left Shift | back button |
| Lock on, walk without turning (hold) | E | right button |
| Switch buddy | Q | wheel, turned or pressed |
| Give orders | R | forward button |
| Jump | Space | |
| Build | B | the boxes at the top right |
| Binoculars | V | |
| Rotate the view | C | |
| Battle menu | Esc, Enter | the MENU button |

With *Mouse aim* on (it is off by default) your buddy looks where the mouse points, whatever way he walks. *Mouse aim*,
*Aim assist* and *Move towards aim* are in the battle's menu and in the launcher's Settings, Controls tab.

Two boxes at the top right choose with the mouse what your team builds, and whether it builds freely. The launcher's
Settings, **Buttons** tab changes every key and controller button, or brings back the port's first keys (*Classic*).

## Custom levels and the level editor

Custom levels are `.tbmap` files in the `maps` folder next to the game. BATTLE SELECT lists them after the game's maps,
and they work online and against the computer.

- The launcher's **Maps** page makes, adds, plays, edits and removes them. A `.tbmap` can be dragged onto the window.
- The **Community** page has the maps other players shared, each one approved before it shows, and shares yours (with a
  Discord account). Nothing of the game travels: your launcher puts each map together from your own disc.
- To make one, the page downloads the [level editor](https://github.com/mattiadelfranco/teambuddies-level-editor) with
  everything it needs and opens it in the browser. Start from one of the game's maps or from an empty one; saving puts
  the level in the page's list. It needs the SCES-02986 disc, and the launcher asks for editor v0.4.0 or newer.
- A level can bring its own battles, rules, unit stats, crate zones, textures, loading picture and **music** (a
  `music.mp3`, played in place of the game's track).
- Nothing in a level runs as code.

More: [docs/CUSTOM_LEVELS.md](docs/CUSTOM_LEVELS.md) (using them) and [docs/TBMAP_FORMAT.md](docs/TBMAP_FORMAT.md) (the
format, for tools).

## Credits

**Team Buddies Online is built on
[team-buddies-revival-pc](https://github.com/LostTheCodeInside/team-buddies-revival-pc) by
[LostTheCodeInside](https://github.com/LostTheCodeInside)**, who wrote the recompiler, the native runtime and its
renderers, the first online play with its matchmaking server, the launcher and the extra maps. This fork starts from its
version 0.13.0 and keeps its whole history.

[Mattia Del Franco](https://github.com/mattiadelfranco) maintains this fork and added the support for the SCES-02986
disc, online play and battles against the computer from the launcher, the modern HUD, the mouse controls and the new
battle menu, custom levels and the level editor. Most of this was also contributed back to the original project.

Libraries and other people's work used here (SDL3, MoltenVK, Hyllian's xBR, AMD FSR 1, Roboto and more) are in
[docs/CREDITS.md](docs/CREDITS.md). *Team Buddies* was made by Psygnosis.

## Licence and legal notice

[GPL-3.0-or-later](LICENSE), like the original project. Code adapted from other projects keeps its own notice
(`licenses/`). The original game, its data, names and trademarks belong to their owners and are not covered by this
licence.

- This is a fan project. It is not made, endorsed or supported by the game's developer or publishers, or anyone who holds
  rights to the game.
- This repository contains **no game data**: no disc image, no files from the disc, no graphics, sound, music or movies.
  A game you build holds the game's program translated to native code, and reads everything else from your disc image
  at every start.
- To play you need your own copy of the disc.
- The project sells nothing.
