Team Buddies - native PC port {VERSION} for macOS
=================================================

A native 64-bit macOS port of Team Buddies (PlayStation, 2000), for the European disc
SCES-02986 (En/Es/It). Other discs are not supported.
Bring your own disc: this package contains no game data.
Needs a Mac with Apple Silicon (M1 or later) and macOS 26 or newer.

EXPERIMENTAL: this Mac version is new. The game plays, but it has had little testing. Online play with
a Windows PC works (tested both direct and through the server's relay); with a Linux PC it has not been
tested yet. If something goes wrong, please report it with teambuddies.log.

START
  1. Unpack this package into a folder you can write to:
       tar xf TeamBuddies-{VERSION}-macos-arm64.tar.xz
  2. macOS blocks programs it has not checked. This one is signed only locally (not notarized), so once, in
     Terminal, in that folder:
       xattr -dr com.apple.quarantine .
  3. Run ./TeamBuddiesLauncher from Terminal in that folder and choose your disc image (the .cue).
     The launcher makes the game from it, once: it takes a minute or less, and nothing is downloaded or installed. It also checks for updates and installs them.
  4. Battles can be played then. Story Mode is a game of its own, made in the background after that: its page in the
     launcher shows how far it is. Settings: the launcher, teambuddies.ini in the same folder (written at the first
     start) and the hotkeys (PLAYING.md).
  Needs a Mac with Apple silicon (M1 or later) and macOS 26 or newer; tested only on macOS 27.2. The hardware renderer
  draws with Vulkan through MoltenVK (included); the original 1x software renderer is the fallback.
  Keys: F11 is taken by macOS (Show Desktop), so toggle fullscreen with Option+Return. On a MacBook keyboard
  hold Fn for the F-key hotkeys (F9 = online play) unless "Use F1, F2, etc. keys as standard function keys" is on.

FILES
  TeamBuddiesLauncher disc, settings, patch notes, updates
  TeamBuddiesEU       the battles' game; the launcher starts it
  TeamBuddies         the launcher again, for older shortcuts
  maker/              what makes the games from your disc, with a compiler of its own
  story/              Story Mode's game, once the launcher has made it
  libSDL3.0.dylib     window, sound, controllers and Vulkan (SDL 3)
  libMoltenVK.dylib   Vulkan on top of Metal (MoltenVK)
  PLAYING.md          settings, controls, hotkeys, online play
  CHANGELOG.md        what changed in each version
  LICENSE, licenses/  the licences of this port and of the code it uses

  The game writes teambuddies.ini (settings), teambuddies.log, savedata/ (saves) and screenshots/ into this
  folder. The launcher updates itself and the game (signed downloads from GitHub). To update by hand,
  unpack a new version over this one: settings and saves are kept.
  If the game crashes or stalls, the reason is in teambuddies.log (Story Mode: story/teambuddies.log); attach it to a bug report.

LEGAL
  This is a fan project. It is not made, endorsed or supported by the game's developer or
  publishers, or anyone who holds rights to the game. It contains no game data: no disc image, no
  files from the disc, no graphics, sound, music or movies. TeamBuddiesEU
  holds none of the game's code: it is made on your computer from your disc image (TeamBuddies*.code), which the
  game also reads at every start. You need your own copy of the disc. Don't share the .code files. The project sells nothing.

  This port is free software under the GNU General Public License, version 3 or later (LICENSE).
  Source code: {SOURCE}
  SDL3: zlib licence (licenses/SDL3.txt). MoltenVK: Apache 2.0 licence (licenses/MoltenVK.txt).
  The compiler's own libraries: licenses/mac-compiler-libraries.txt.
  xBR-lv2 by Hyllian: MIT licence (licenses/xBR-lv2.txt).
  Clang and LLD (LLVM): Apache License 2.0 with LLVM exceptions (licenses/LLVM.txt).
  Launcher fonts: Lilita One, Signika and Roboto (SIL Open Font License, licenses/LilitaOne-OFL.txt,
  licenses/Signika-OFL.txt, licenses/Roboto-OFL.txt) and Material Symbols
  (Apache License 2.0, licenses/MaterialSymbols-Apache-2.0.txt), drawn with stb_truetype by Sean Barrett
  (MIT licence or public domain, licenses/stb.txt).
  Team Buddies and its data, names and trademarks belong to their owners.
