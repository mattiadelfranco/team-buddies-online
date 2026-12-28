Team Buddies - native PC port {VERSION}
=======================================

A native 64-bit Windows port of Team Buddies (PlayStation, 2000), for the European disc
SCES-02986 (En/Es/It). Other discs are not supported.
Bring your own disc: this package contains no game data.

START
  1. Unzip this package into a folder you can write to (not Program Files).
  2. Run TeamBuddiesLauncher.exe.
  3. Choose the .cue of your disc image. The launcher makes the game from it, once: it takes
     from half a minute to a few minutes. Nothing is downloaded or installed.
     Battles can be played then. Story Mode is a game of its own, made in the background
     after that: its page shows how far it is.
  Needs Windows 10/11 64-bit and a graphics card with Direct3D 12 or Vulkan
  (without one the game shows the original picture, no high resolution and no HD).
  The programs aren't code-signed, so Windows may show "Windows protected your PC":
  choose More info, then Run anyway.

FILES
  TeamBuddiesLauncher.exe   settings, disc choice, patch notes and Play
  TeamBuddiesEU.exe         the battles' game; the launcher starts it
  TeamBuddies.exe           the launcher again, for older shortcuts
  maker\                    what makes the games from your disc, with a compiler of its own
  story\                    Story Mode's game, once the launcher has made it
  SDL3.dll                  controllers
  PLAYING.md                settings, controls, hotkeys, online play
  CHANGELOG.md              what changed in each version
  LICENSE, licenses\        the licences of this port and of the code it uses

  The game writes teambuddies.ini (settings), teambuddies.log, savedata\ (saves) and screenshots\
  into this folder. To update, unzip a new version over this one: settings and saves are kept.
  If the game crashes or stalls, the reason is in teambuddies.log (Story Mode: story\teambuddies.log); attach it to a bug report.

LEGAL
  This is a fan project. It is not made, endorsed or supported by the game's developer or
  publishers, or anyone who holds rights to the game. It contains no game data: no disc image, no
  files from the disc, no graphics, sound, music or movies. No program here holds
  the game's code: it is made on your computer from your disc image (TeamBuddies*.code), which the game also
  reads at every start. You need your own copy of the disc. Don't share the .code files. The project sells nothing.

  This port is free software under the GNU General Public License, version 3 or later (LICENSE).
  Source code: {SOURCE}
  SDL3: zlib licence (licenses\SDL3.txt). xBR-lv2 by Hyllian: MIT licence (licenses\xBR-lv2.txt).
  Clang and LLD (LLVM): Apache License 2.0 with LLVM exceptions (licenses\LLVM.txt).
  Launcher fonts: Lilita One and Signika (SIL Open Font License, licenses\LilitaOne-OFL.txt,
  licenses\Signika-OFL.txt) and Material Symbols (Apache License 2.0, licenses\MaterialSymbols-Apache-2.0.txt).
  Team Buddies and its data, names and trademarks belong to their owners.
