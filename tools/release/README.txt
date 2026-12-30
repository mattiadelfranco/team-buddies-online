Team Buddies - native PC port {VERSION}
=======================================

A native 64-bit Windows port of Team Buddies (PlayStation, 2000).

NO DISC NEEDED: from version 0.20, multiplayer battles, online and offline, play without the original game's
disc. The disc is only for Story Mode and for the Buddies' voices: your own copy of the European one,
SCES-02986 (En/Es/It). Other discs are not supported.

START
  1. Unzip this package into a folder you can write to (not Program Files).
  2. Run TeamBuddiesLauncher.exe. It asks whether you have the disc: without it, battles can
     be played at once.
  3. With the disc, choose the .cue of its image. The launcher makes the voices and Story Mode
     from it in the background, once, while no game is open: the Story Mode page shows
     how far it is.
  Needs Windows 10/11 64-bit and a graphics card with Direct3D 12 or Vulkan
  (without one only Story Mode runs, in its original look).
  The programs aren't code-signed, so Windows may show "Windows protected your PC":
  choose More info, then Run anyway.

FILES
  TeamBuddiesLauncher.exe   settings, disc choice, patch notes and Play
  TeamBuddiesEU.exe         the battles' game; the launcher starts it
  TeamBuddies.exe           the launcher again, for older shortcuts
  maker\                    what makes the voices and Story Mode from your disc, with a compiler of its own
  story\                    Story Mode's game, once the launcher has made it
  SDL3.dll                  sound and controllers
  PLAYING.md                settings, controls, hotkeys, online play
  CHANGELOG.md              what changed in each version
  LICENSE, licenses\        the licences of this port and of the code it uses

  The game writes teambuddies.ini (settings), teambuddies.log, savedata\ (saves) and screenshots\
  into this folder. To update, unzip a new version over this one: settings and saves are kept.
  If the game crashes or stalls, the reason is in teambuddies.log (Story Mode: story\teambuddies.log); attach it to a bug report.

LEGAL
  This is a fan project. It is not made, endorsed or supported by the game's developer or
  publishers, or anyone who holds rights to the game. The project sells nothing.
  This package contains no original files from the game. The battle engine has been rewritten, and the
  graphics, sounds and music have been made from scratch. Only Story Mode and the original voices need your
  own disc: they are prepared on your computer, from your disc, and are never included here.
  Don't share what is made from it: the folder game_data and story\TeamBuddiesEU.code.

  This port is free software under the GNU General Public License, version 3 or later (LICENSE).
  Source code: {SOURCE}
  SDL3: zlib licence (licenses\SDL3.txt). xBR-lv2 by Hyllian: MIT licence (licenses\xBR-lv2.txt).
  Clang and LLD (LLVM): Apache License 2.0 with LLVM exceptions (licenses\LLVM.txt).
  Launcher fonts: Lilita One and Signika (SIL Open Font License, licenses\LilitaOne-OFL.txt,
  licenses\Signika-OFL.txt) and Material Symbols (Apache License 2.0, licenses\MaterialSymbols-Apache-2.0.txt).
  Team Buddies and its data, names and trademarks belong to their owners.
