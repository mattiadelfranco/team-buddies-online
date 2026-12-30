Team Buddies - native PC port {VERSION} for Linux
=================================================

A native 64-bit Linux port of Team Buddies (PlayStation, 2000).
Online and Offline Battle need no disc. Story Mode, and the Buddies' voices in battles, need your own
copy of the European disc SCES-02986 (En/Es/It). Other discs are not supported.
This package holds no files from the disc.

EXPERIMENTAL: this Linux version has had little testing. If something goes wrong, please report it with
teambuddies.log.

START
  1. Unpack this package into a folder you can write to:
       tar xf TeamBuddies-{VERSION}-linux-x86_64.tar.xz
  2. Run ./TeamBuddiesLauncher from that folder. It asks whether you have the disc: without it, battles can be
     played at once. It also checks for updates and installs them.
  3. With the disc, choose its image (the .cue). The launcher makes the voices and Story Mode from it in the background,
     once, while no game is open: the Story Mode page shows how far it is.
     Settings: the launcher, teambuddies.ini in the same folder (written at the first
     start) and the hotkeys (PLAYING.md).
  Needs x86-64 Linux with glibc 2.35 or newer (Ubuntu 22.04, Debian 12, Fedora 36 or later) on X11 or
  Wayland. The game draws with Vulkan (Mesa, NVIDIA or AMD drivers); without it only Story Mode runs, in its
  original look.

FILES
  TeamBuddiesLauncher  disc, settings, patch notes, updates
  TeamBuddiesEU     the battles' game; the launcher starts it
  TeamBuddies       the launcher again, for older shortcuts
  maker/            what makes the voices and Story Mode from your disc, with a compiler of its own
  story/            Story Mode's game, once the launcher has made it
  libSDL3.so.0      window, sound, controllers and Vulkan (SDL 3)
  PLAYING.md        settings, controls, hotkeys, online play
  CHANGELOG.md      what changed in each version
  LICENSE, licenses/  the licences of this port and of the code it uses

  The game writes teambuddies.ini (settings), teambuddies.log, savedata/ (saves) and screenshots/ into this
  folder. The launcher updates itself and the game (signed downloads from GitHub; needs libcurl, which
  most systems have). To update by hand, unpack a new version over this one: settings and saves are kept.
  If the game crashes or stalls, the reason is in teambuddies.log (Story Mode: story/teambuddies.log); attach it to a bug report.

LEGAL
  This is a fan project. It is not made, endorsed or supported by the game's developer or
  publishers, or anyone who holds rights to the game. It contains no disc image, no
  files from the disc and none of its graphics, sounds, music or movies. What
  Story Mode and the voices need of them is made on your computer from your own disc image: the folder game_data
  and story/TeamBuddiesEU.code. Don't share those files. The project sells nothing.

  This port is free software under the GNU General Public License, version 3 or later (LICENSE).
  Source code: {SOURCE}
  SDL3: zlib licence (licenses/SDL3.txt). xBR-lv2 by Hyllian: MIT licence (licenses/xBR-lv2.txt).
  Clang and LLD (LLVM): Apache License 2.0 with LLVM exceptions (licenses/LLVM.txt).
  Launcher fonts: Lilita One, Signika and Roboto (SIL Open Font License, licenses/LilitaOne-OFL.txt,
  licenses/Signika-OFL.txt, licenses/Roboto-OFL.txt) and Material Symbols
  (Apache License 2.0, licenses/MaterialSymbols-Apache-2.0.txt), drawn with stb_truetype by Sean Barrett
  (MIT licence or public domain, licenses/stb.txt).
  Team Buddies and its data, names and trademarks belong to their owners.
