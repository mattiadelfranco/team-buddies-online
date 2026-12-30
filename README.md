<p align="center">
  <a href="https://www.tbonline.it"><img src="docs/images/banner.png" width="100%" alt="Team Buddies, online and level editor: the logo on a camouflage plate and three little robots building with crates"></a>
</p>

<h3 align="center">Stack crates. Break the pile. Use whatever falls out.</h3>

<p align="center">
  <em>Team Buddies</em>, the crate-stacking brawl from 2000, now on your PC<br>
  with online battles, HD graphics and a level editor.
</p>

<p align="center">
  <a href="https://github.com/mattiadelfranco/team-buddies-online/releases/latest/download/Team-Buddies-Online-Windows.exe"><img src="docs/images/download-windows.svg" height="48" alt="Download for Windows"></a>
  <a href="https://github.com/mattiadelfranco/team-buddies-online/releases/latest/download/Team-Buddies-Online-Mac.zip"><img src="docs/images/download-macos.svg" height="48" alt="Download for macOS"></a>
  <a href="https://github.com/mattiadelfranco/team-buddies-online/releases/latest/download/Team-Buddies-Online-Linux.AppImage"><img src="docs/images/download-linux.svg" height="48" alt="Download for Linux"></a>
</p>

<p align="center">
  <a href="https://www.tbonline.it">Website</a> ·
  <a href="https://discord.gg/WtsFn2d9ad">Discord</a> ·
  <a href="https://www.youtube.com/@teambuddiesonline">YouTube</a> ·
  <a href="https://www.facebook.com/teambuddiesonline">Facebook</a> ·
  <a href="docs/PLAYING.md">Players' guide</a> ·
  <a href="CHANGELOG.md">Change log</a> ·
  <a href="#use-of-ai">Use of AI</a>
</p>

<p align="center">
  <a href="https://playported.com/ports/4482-team-buddies/"><img src="https://playported.com/badge.svg" alt="Listed on PlayPorted"></a>
</p>

> [!IMPORTANT]
> **From version 0.20 ([now in beta](https://github.com/mattiadelfranco/team-buddies-online/releases/tag/v0.20.0-beta1)), multiplayer needs no disc.** Battles, online and offline, play without the original game. The disc is only for
> **Story Mode** and for the **Buddies' voices**.
>
> **Version 0.19, the one the buttons above download, still needs the disc for everything**: an image (`.cue` and `.bin`) of your own copy of the
> European disc **SCES-02986**, the one in English, Spanish and Italian. No other disc works, in either version.
> The beta installs beside 0.19 and leaves it as it is.

## See it move

<p align="center">
  <a href="https://www.youtube.com/watch?v=Oa44ON6Heu8"><img src="https://www.tbonline.it/img/trailer.webp" width="80%" alt="Watch the trailer on YouTube: the original graphics on the left, the HD ones on the right"></a>
</p>

Crates drop from the sky and your team carries them to its pad. The shape of the pile decides what comes out: a gun,
grenades, another buddy, a tank. One blue crate in the pile makes it stronger. Then you go and knock on the other
teams' doors.

## Play in three steps

1. **Download** the one file for your system and open it. There is nothing to install.
2. **Choose your disc's `.cue`.** The launcher makes the game from it, once; it takes less than a minute on most computers.
   From 0.20 you can skip this and play battles at once: the disc adds Story Mode and the Buddies' voices.
3. **Pick a battle**: Online, Offline Battle, or the original story.

| | What you need |
|---|---|
| **Windows** | Windows 10 or 11, 64-bit. A graphics card with Direct3D 12 or Vulkan; without one only Story Mode runs, in its original look |
| **Mac** (experimental) | Apple Silicon (M1 or later), macOS 26 or newer |
| **Linux** (experimental) | 64-bit PC, Ubuntu 22.04, Debian 12 or newer, X11 or Wayland, Vulkan drivers. Allow the file to run as a program first |

The programs have no paid Windows or Apple certificate, so the system may ask you to confirm the first time.

## Online battles

<p align="center">
  <img src="docs/images/launcher-rooms.png" width="49%" alt="The Online page: Quick Match, a room of your own, a friend's code, and the list of open rooms">
  <img src="docs/images/launcher-online.png" width="49%" alt="A waiting room: four players, the battle's map and toys, and the chat">
</p>

Press **Quick Match**, type a friend's five-letter code, or open a room of your own. You wait in the launcher, talk, choose
the battle, and the game opens for everybody at once. Each player has a whole screen.

- **Up to 4 players** on the game's own maps, **up to 6** on custom maps with a base for everyone. The host can add computer
  teams, up to twelve teams in all on a map with that many bases.
- **Custom maps travel by themselves**: whoever lacks the host's map gets it before the start.
- **No ports to open.** The project's server finds the players and passes their data along where a direct connection fails.
- **A name of your own**: sign in with Discord to keep a nickname nobody else can take, or just play as a guest.
- **Someone leaves? Play on.** One slow connection does not stop the others either.

Online play is still experimental, so expect the odd hiccup. Everyone in a room needs the same version. The rest is in the
[players' guide](docs/PLAYING.md#online-play-2-6-players).

## Offline, alone or on the sofa

<p align="center">
  <img src="docs/images/launcher-solo.png" width="70%" alt="Offline Battle: two players and two computer teams, the map, and what its crates hold">
</p>

**Offline Battle** takes 1 to 4 players on a split screen, computer teams, or both. You see what the crates hold before you
start. **Story Mode** is the whole original campaign, with your saves kept as plain files; it is a game of
its own, which gets ready in the background the first time.

## Two looks, one game

<p align="center">
  <img src="https://www.tbonline.it/img/forum/01-battaglia-hd-giungla.jpg" width="49%" alt="A battle in the jungle with the HD graphics on">
  <img src="https://www.tbonline.it/img/forum/02-boss-hd.jpg" width="49%" alt="A boss mission with the HD graphics on, the boss's health at the top right">
</p>

**HD graphics (BETA)** redraw the ground, scenery, buddies, vehicles, weapons and effects. Online and Offline Battle are always
in HD. Story Mode keeps the original look until you turn on the switch on its page.

In either look, the menus, the letters and the battle display are drawn at your screen's own resolution.

| | In 2000 | Here |
|---|---|---|
| **Picture** | 320×240, 4:3 | your screen's resolution, 16:9 or wider |
| **Frames in battle** | 30 a second | 60 and more, up to 500, at the game's own speed |
| **Loading** | up to 12 seconds | as fast as your PC |
| **Players** | 4 on one TV | 6 online, 4 on one PC |
| **Controls** | one pad each | mouse and keyboard, or almost any pad, with every button yours to change |

## Make your own maps

<p align="center">
  <img src="docs/images/launcher-maps.png" width="49%" alt="The Maps page: start from a game map, from scratch or with AI, and play what you made">
  <img src="https://www.tbonline.it/img/forum/08-editor-mappa-hd.jpg" width="49%" alt="The level editor with a desert map in 3D">
</p>

The [level editor](https://github.com/mattiadelfranco/teambuddies-level-editor) opens from the launcher's **Maps** page, which
downloads it with everything it needs. Start from one of the game's maps, from flat ground, or tell an AI what you want.

- Maps up to **120×120** tiles (the game's own are 64×64), for up to 12 teams.
- You decide the crates, what they build, the rules, the turrets, the ground that burns or freezes, and the **music**.
- The **Community** page has the maps other players shared, each one checked before it shows. Yours can be there too. Only the
  changes travel: every launcher puts the map together, up to 0.19 from its owner's disc, from 0.20 without it.

A map is one `.tbmap` file and nothing in it runs as code. See [how to use custom levels](docs/CUSTOM_LEVELS.md) and
[the format](docs/TBMAP_FORMAT.md).

## Controls

<p align="center">
  <img src="docs/images/launcher-buttons.png" width="70%" alt="The Buttons tab: every key and mouse button, with the Modern and Classic presets">
</p>

| | Keys | Mouse |
|---|---|---|
| Move | `W` `A` `S` `D` or arrows | |
| Fire, pick up, throw | `F` | left button |
| Break a crate | `Left Shift` | double right click, back button |
| Get in or out of a vehicle, taunt | `Left Shift` | back button |
| Lock on (hold) | `E` | right button |
| Next buddy | `Q` | wheel |
| Give orders | `R` | forward button |
| Jump | `Space` | |
| Choose what to build | `B` | the boxes at the top right |
| Binoculars, rotate the view | `V`, `C` | |
| Menu | `Esc` | the MENU button |

Xbox, PlayStation, Switch Pro and most other controllers work as they are. Prefer to aim with the mouse? Turn on *Mouse aim*
in Settings, Controls.

## New in 0.19.0

- **New music**, composed for this project, for the menus and the story's level selection.
- **A redrawn story**: the level selection in HD, new mission screens that wait for you to read them, and mission counters that
  count again.
- **Cleverer computer teams**: their buddies find a way round trees and houses, and fill bigger teams.
- **One way of drawing on every system**: Windows now uses Direct3D 12, or Vulkan where that is missing.

Recent versions also brought the Community page, teams of up to 6 buddies, your base's health in battle, and a launcher
rebuilt around rooms.

*Already in the code, for the next version:* the launcher in Italian and Spanish, strength stars to even out a match, and
weapon sets with your own numbers. Everything is in the [change log](CHANGELOG.md).

## Good to know

<details>
<summary><b>Is it an emulator?</b></summary>
<br>

No. From 0.20 battles run on an engine of this project's own. Story Mode, and everything in 0.19, is the game's own program translated to C++
and compiled for your computer, from your disc, while native code does the work of the PlayStation's hardware. There is no BIOS file to find.
</details>

<details>
<summary><b>I have the USA disc, or SCES-01923</b></summary>
<br>

They worked up to version 0.17.0 and are no longer supported. Saves you made with them stay in `savedata`.
</details>

<details>
<summary><b>How do updates work?</b></summary>
<br>

The launcher looks at this repository's releases and installs only those signed with the project's key. Settings and saves
stay as they are.
</details>

<details>
<summary><b>It feels slow with HD on</b></summary>
<br>

Press *Recommended* in Settings, Graphics. HD needs more memory too, up to about 800 MB on the biggest maps.
</details>

<details>
<summary><b>Can I run my own online server?</b></summary>
<br>

Yes: it is in [server/](server/), and `match_server` in `teambuddies.ini` points the game at it. The default is
`server.tbonline.it`.
</details>

Something else? Ask on [Discord](https://discord.gg/WtsFn2d9ad), or open an
[issue](https://github.com/mattiadelfranco/team-buddies-online/issues).

## Build it yourself

| System | Command | Tools |
|---|---|---|
| Windows | `build.bat` | Visual Studio 2022 Build Tools (C++) |
| Linux | `./build.sh` | GCC or Clang, SDL 3.4.4 or newer |
| macOS | `./build_mac.sh` | Apple clang, SDL 3.4.4 or newer, MoltenVK |

The battles build and play without the disc. Every step is in [docs/BUILDING.md](docs/BUILDING.md), and [CONTEXT.md](CONTEXT.md) explains what
each folder is for.

## Use of AI

This project makes extensive use of generative AI. Most of the code added since the fork was written with
[Claude Code](https://claude.com/claude-code), and so were 3D models, textures and texts, this page included.
[Mattia Del Franco](https://github.com/mattiadelfranco) directs the work, makes the decisions and tests the game.

**REAL Rating: 5**, self-assessed by Mattia with the official [REAL Rating](https://www.realgoodai.org/real-rating) questionnaire.

## Credits

Team Buddies Online is maintained by [Mattia Del Franco](https://github.com/mattiadelfranco).

It is a fork of [team-buddies-revival-pc](https://github.com/LostTheCodeInside/team-buddies-revival-pc) by
[LostTheCodeInside](https://github.com/LostTheCodeInside), who made the first native port: the recompiler, the runtime and its
renderers, the first online play with its server, the first launcher and two extra maps. This project started from its version
0.13.0 and keeps its whole history.

The libraries, fonts and shaders it uses are in [docs/CREDITS.md](docs/CREDITS.md). *Team Buddies* was made by Psygnosis.

## Licence and legal notice

The code is under [GPL-3.0-or-later](LICENSE), like the project it comes from; code adapted from others keeps its own notice in
`licenses/`.

This is an unofficial fan project, not made, endorsed or supported by the game's developer, publishers or rights holders, and it
sells nothing. The repository contains no original files from the game. The battle engine has been rewritten, and the graphics, sounds and
music have been made from scratch. Only Story Mode and the original voices need your own disc: they are prepared on your computer, from
your disc, and are never included. The original game, its data, names and trademarks belong to their owners and are not covered by this licence.
