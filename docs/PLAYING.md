# Players' guide

## Starting

Run `TeamBuddiesLauncher.exe` (Linux and macOS: `./TeamBuddiesLauncher`) to change settings, choose the disc image
and play; it hides while the game runs. The story takes
the European disc SCES-02986. The USA disc (SLUS-00869) and the other European one (SCES-01923) worked up to version 0.17.0
and are no longer supported: their saves stay in `savedata\`, in a folder with the disc's code.

Online, Offline Battle, the maps and the weapons need no disc. **Story Mode** does: choose its `.cue` on that page, or drop it on the
window. With it the Buddies speak in battles too; without, a battle is the same but for their voices, and the two can play together.

There are two games. **Online** and **Offline Battle** run in one, `TeamBuddiesEU`, which is ready at once. **Story Mode** runs in another,
in the folder `story\`: the game as it was in version 0.19. The launcher makes it from your disc in the background, while no game is open; its
page shows how far it is. They share the settings; only the story writes the saves. Battles are always drawn in the new HD look, on a
graphics card with Direct3D 12 or Vulkan: the launcher says so when this PC can't. The story has a look of its own to pick, original or HD.

The Linux and macOS versions are experimental. On Linux battles need Vulkan drivers; without them
only Story Mode runs, with its software renderer. On macOS run `xattr -dr com.apple.quarantine .` once in Terminal in the game's folder after unpacking
(the build isn't notarized).

Everything the game writes stays in its folder: `teambuddies.ini`, `teambuddies.log` (the story's: `story\teambuddies.log`), `savedata\`,
`screenshots\`, `aicache\`. The launcher offers new versions; you can also unpack one over the old one by hand.
Settings and saves are kept.

Version 0.20, its betas too, lives beside the versions before it: it has a folder of its own (`docs/BUILDING.md` says where) and never
changes theirs. The first time it opens it copies the saves, the maps, the texture pictures, the settings and the account found there;
from then on each version keeps its own. A beta offers the next betas and then the definitive version, which goes on with the same saves.

The launcher's Death Match maps include Four Fords and The Great Flood, two maps the game builds when it starts
from the disc's own art (2-4 players). If they can't be built, the list has the game's own maps only.

## Saves

One file per save in `savedata\SCES-02986\` (card 2: `savedata\SCES-02986\card2\`), named after the save's
PlayStation file name and holding its raw 8 KB blocks. The game sees an ordinary memory card built from those
files; the previous version of a save it overwrites or deletes goes to `backup\`. Old `memcards\cardN.mcd`
images are split into files on the first start and kept as `cardN.mcd.migrated`.

The story alone uses them. What the pause menu of a battle sets (vibration, camera, sound levels) is in
`teambuddies.ini`, in the `battle_` lines; the first time, it is taken from the story's save.

## Settings (`teambuddies.ini`)

The launcher's Settings page writes these; the file can also be edited by hand.

| Key | Values |
|---|---|
| `renderer` | Story Mode only (battles are always `hardware`): `hardware` (upscaled: Direct3D 12 on Windows, or Vulkan where the PC lacks it; Vulkan on Linux and macOS) or `software` (original 1x) |
| `resolution_scale` | 1–8 (internal resolution multiplier; above the window's size it is averaged down, like supersampling), or `screen` (default): the smallest that fills the picture on your screen (in a window, the window's, as it resizes) |
| `anti_aliasing` | `off`, `fxaa`, `msaa2x`/`4x` (polygon edges), `ssaa2x`/`4x` (edges and textures; in battles and with `hd_graphics` the same as `msaa`) (hardware renderer, F1). The `8x` ones of older versions count as `4x` |
| `anti_aliasing_chosen` | `false` (default): the launcher turns `msaa` on the next time it opens if `anti_aliasing` is `off`; then `true` |
| `display` | `window`, `borderless`, `fullscreen` (exclusive) |
| `window_width`, `window_height` | window size for `display = window` (default 1600 × 900; a window larger than the screen opens smaller, in the same shape) |
| `fullscreen_resolution` | `desktop` or `WIDTHxHEIGHT` (e.g. `1920x1080`): the screen's mode for `display = fullscreen`, at the desktop's refresh rate when the monitor has it at that size; a size the monitor lacks keeps the desktop's |
| `vsync` | `true` / `false` (always on under macOS) |
| `show_fps` | `true` / `false`: an FPS counter in the top-left corner (Shift+F10), one small line like `VULKAN 144FPS 6.94MS RAM 718MB`: what draws the picture (`DX12` or `VULKAN`; in Story Mode `SOFTWARE` too), the frames shown per second (in-between frames included), the time one frame takes and the game's memory; `VRAM` where the system reports it |
| `timing_log` | `true` / `false`: a line a second in `timing.txt`, beside `teambuddies.ini`: pictures shown, the longest wait between two, the time the game worked and waited, what the HD graphics and the in-between frames cost; before them the processor, the graphics card, the window and the graphics settings. Send it with a report of a slow game: it holds no names and no paths |
| `show_ping` | `true` / `false`: online, the other players' ping in the top-right corner (see Online play) |
| `frame_rate` | `original` (gameplay runs at 30), a rate such as `60`, `120`, `144`, `240` (up to 500), or `monitor` (its refresh rate): in-between frames are drawn, the game keeps its speed; with `vsync` at most the monitor's rate (hardware renderer, F10) |
| `frame_rate_low_latency` | `true`: with in-between frames, the picture one refresh less behind (default `false`) |
| `aspect` | `4:3`, `16:9` (default), `wide` (the window's shape), `stretch`, `pixels` (whole-number scaling; `16:9` in battles and with `hd_graphics`) |
| `widescreen_hack` | widens the 3D view (to 16:9, or to the window's shape with `aspect = wide`); use it with `aspect = 16:9` or `wide`: with `stretch` in a 4:3 window the 3D looks squeezed (default `true`; the HUD stays in the screen's corners, see `widescreen_2d`) |
| `widescreen_2d` | Story Mode only: with `widescreen_hack`: screens without 3D stay 4:3, the HUD keeps its width (default `true`) |
| `hd_graphics` | BETA, Story Mode only (battles are always HD). `true`: drawn in the new HD look; `false` (default): as on the PlayStation. The switch is on the launcher's Story Mode page and in Settings, Story; the game reads it when it starts (hardware renderer) |
| `view_distance`, `view_distance_large` | from how far a battle is seen, in percent of the game's own distance: `100`, `125`, `150` or `175`. The first (default `125`) on maps up to 64 x 64, the other (default `150`) on larger ones |
| `hud_scale` | the battle HUD's size in percent, 50–100 (default `75`): every piece gets smaller towards its own corner or edge |
| `pgxp` | Story Mode only: steadier 3D: corners between pixels, textures in perspective (default `true`; hardware renderer) |
| `texture_filtering` | Story Mode only: `off` (original texels), `bilinear` (small sprites such as text stay sharp), `xbr` (pixel art redrawn with smooth edges; heavy above 4x resolution), `ai` (`xbr`, and menus, pictures and sprites redrawn by a small neural network on the CPU; `xbr` until each one is ready) (F7). For Story Mode: in battles and with `hd_graphics`, `xbr` and `ai` are drawn as `bilinear` |
| `xbr_cache_mb` | Story Mode only: MB of video memory keeping what `xbr`/`ai` redrew (default `64`; `0` = off, `ai` works as `xbr`) |
| `ai_disk_cache_mb` | Story Mode only: MB of disk for the pictures `texture_filtering = ai` has redrawn, kept in `aicache\` so they show at once next time (default `-1` = no limit, it only stops when the disk has under 1 GB free; a number = at most that many MB; `0` = off). Deleting the folder is safe; the launcher's Settings, Story show its size and empty it (Clear cache) |
| `ai_disk_cache_clear` | Story Mode only: `true`: the game empties `aicache\` once when it starts, then sets this back to `false` |
| `fmv_filter` | Story Mode only: `sharp`: movies deblocked and scaled with sharp edges (default), or `off` (hardware renderer) |
| `true_color` | render without the PS1's 15-bit dithering (always so in battles and with `hd_graphics`) |
| `smooth_output` | bilinear filtering of the final image |
| `cpu_cycles_per_instruction` | Story Mode only: 1.0 = default (less slowdown), 2.0 = original speed, lower = faster CPU |
| `multitap` | emulate a multitap on port 1 (4 players); the launcher's Offline Battle has it whatever this says |
| `volume` | 0–200 (percent): 100 is the original loudness; above it is louder, with the loudest peaks rounded off instead of crackling |
| `vibration` | controller rumble |
| `analog_stick` | `true` / `false`: the controller works as a DualShock in analog mode, so the left stick walks in any direction (default `true`); `false`: 8 directions, the stick works like the d-pad. Online the host's setting counts for every player |
| `skip_intro` | `true` / `false`: Story Mode opens at the main menu, the logos and intro movies are neither shown nor heard (default `true`; the launcher's Story Mode page has the switch, battles never show them; the European disc still asks for the language) |
| `language` | the European disc's language: `english`, `italian` or `spanish` (default `english`). Online every player's game runs in English and shows its text in this language |
| `fast_loading` | `true` / `false`: loading screens run as fast as the PC allows, online too (default `true`) |
| `check_updates` | `true` / `false`: the launcher asks GitHub for a newer release when it opens; "Update now" installs a signed one and keeps settings and saves |
| `discord_presence` | `true` / `false`: your Discord status says *Team Buddies Online* and what you are doing, from when the launcher opens (an online room and how many are in it, Offline Battle, Story Mode, the menus), with links to the website and the Discord server; needs the Discord app running on the same PC. Discord does not show you your own buttons, only your friends see them |
| `button_icons` | `auto` (prompts follow the device used last), `playstation`, `xbox`, `keyboard` |
| `key_<button>`, `pad_<button>` | what presses each PlayStation button (`up`, `down`, `left`, `right`, `cross`, `circle`, `square`, `triangle`, `l1`, `r1`, `l2`, `r2`, `start`, `select`, `l3`, `r3`) and `fast_forward`: `key_` takes up to two keys, comma-separated (`Z`, `Space`, `Escape`, `Page Down`, `Num 5`, `Left Shift`, ...; the mouse: `Mouse Left`, `Mouse Right`, `Mouse Middle`, `Mouse 4`, `Mouse 5`, `Wheel`, `Wheel Up`, `Wheel Down`; `none` = no key), `pad_` one controller button (`south`, `east`, `west`, `north`, `back`, `start`, `left_shoulder`, `right_trigger`, `dpad_up`, ...; `none`). A value the game doesn't know keeps the default. The launcher's Buttons tab (Settings) sets all but `fast_forward` |
| `mouse_aim` | `true`: in a battle your buddy looks where the mouse points, whatever way he walks; `false` (default): he looks where he walks |
| `aim_assist` | `true` (default): he turns what he shoots to a target near where he looks, as the game does; `false`: he looks for none and fires straight ahead (the lock-on button still locks on) |
| `move_to_aim` | `true`: with the mouse aiming, up walks to the pointer, down away from it, left and right are side steps; `false` (default): the directions are the screen's |
| `online_address`, `online_port` | last host joined and UDP port (F9 dialog) |
| `nickname` | the name the other online players see (up to 15 characters; empty = Player N); a registered player's comes from the account |
| `guest` | 1: play online without an account, so the others see `[GUEST]` before the nickname |
| `online_radar` | a room you host: `bases` (default: the map, every team's base and your own buddies, not the other players'), `all` (everything the game draws on it) or `off` (no radar for anyone) |
| `online_stats` | a room you host: `true` shows every player's health and buddies in the player list, `false` (default) only each player's own |
| `online_orders` | a room you host: `true` (default) lets everyone give orders with the mouse, `false` leaves only the game's own orders button |
| `match_server` | matchmaking server (`host[:port]`, default port 7847) for Quick Match and room codes; default: the project's public server; empty = direct play only |
| `log_level` | 0 = errors only, 1 = warnings (default), 2 = live status log + console window |

## Controls

Keyboard and mouse (player 1), by default (*Modern* keys):

| In a battle | PlayStation | Keys | Mouse |
|---|---|---|---|
| Move | D-pad | W A S D, arrows | |
| Fire, pick up, drop or throw a crate | □ | F | left button |
| Break a crate | ○ | Left Shift | double click of the right button, back side button |
| Get in or out of a vehicle, taunt (multiplayer) | ○ | Left Shift | back side button |
| Lock on a target, walk without turning (hold; twice: centre a tank's turret) | R1 | E | right button |
| Jump | ✕ | Space | |
| Switch buddy | △ | Q | wheel, turned or pressed |
| Give orders | L1 | R | forward side button |
| Build: tap = what to build, hold = the team builds by itself | L2 | B | the build boxes |
| Binoculars | R2 | V | |
| Rotate the view | Select | C | |
| See the battle from farther or nearer | L3 | Z | Ctrl + wheel |
| Pause | Start | Esc, Enter | |
| Fast-forward (held, offline) | | Tab | |

How far away the battle is seen from is each player's own choice, also online: Ctrl + wheel goes farther or nearer (on a Mac also
Cmd + wheel, for where Ctrl + wheel zooms the whole screen), Z or a click of the left stick goes to the next distance, and
the battle's menu and the launcher's Settings, Controls tab have it as *View distance*. 100% is the game's own; it starts at 125%,
and at 150% on maps larger than 64 x 64, whose distance is kept apart. Only the picture changes: online nobody else sees or
needs to know what you chose.

With *Mouse aim* on, in a battle your buddy looks where the mouse points, whatever way he walks: the left button fires
there, the right one locks on to the target in front of him, the wheel switches buddy. It starts when you move or click
the mouse and stops when you use a controller. The battle's menu (Esc) and the launcher's Settings, Controls tab have
three switches: *Mouse aim* (off, as it comes: he looks where he walks), *Aim assist* (off: he looks for no target and fires straight where he looks) and *Move towards aim* (on: up walks to
the pointer, down backs away, left and right are side steps; off, as they come: the directions are the screen's). In
vehicles, at the guns of a map and with the binoculars the controls are the game's; in split screen the mouse is player
1's. On the European disc the battle's menu is in the disc's language.

On the story's *Team Edit*, go down to the name and type it: letters, digits, Space and Backspace. Enter continues, Esc goes back,
and the left and right arrows change the last letter, as on a controller.

In menus WASD or the arrows move, and the prompts show the key that chooses. The mouse buttons count only over the game's
picture; each notch of the wheel is one press. *Classic* keys, the ones the game had first: arrows = D-pad, Z = ✕,
X = ○, A = □, S = △, Q/W = L1/R1, E/R = L2/R2, Enter = Start, Backspace or Right Shift = Select. The launcher's
Settings, Buttons tab switches between the two and moves any PlayStation button, on the keyboard, the mouse and
controllers (click a key slot, then press the new key or click the slot with the mouse button; Reset tab restores
the defaults); so do `key_*` / `pad_*` in `teambuddies.ini`, fast-forward only there (`key_fast_forward`,
`pad_fast_forward`). A double click of the lock-on button breaks the crate in front of your buddy; away from crates,
in a vehicle or with something in his hands it only locks on. A `teambuddies.ini` from before the *Modern* keys keeps
its own until you pick them; one with the *Modern* keys of version 0.15.0 or older (break a crate on E, orders on the
wheel's click) gets these once, unless you had changed one of the buttons that moved. *Wheel* is the wheel turned
either way or pressed, unless you put something else on its press (*Mouse Middle*); the notches it turns by itself
while you press it do not count. Button prompts show the keys you chose. The launcher's Story Mode page lists them
too.
Controllers (Xbox, DualShock 4, DualSense, Switch Pro and other SDL-supported pads,
hot-pluggable) are players 1–4; the first shares player 1 with the keyboard. Button prompts in menus switch
between PlayStation, Xbox and keyboard glyphs to match the device you last used.

Hotkeys: F1 anti-aliasing, F2/F3 internal resolution, F4 widescreen hack, F5 smooth output, F6 aspect ratio,
F7 texture filtering and F8 true color (both in Story Mode only), F9 online play, F10 frame rate (original / the configured rate),
Shift+F10 FPS counter, F11 or Alt+Enter fullscreen, F12 screenshot (`screenshots\`), hold Tab (or the key set for fast-forward) to fast-forward.
Online, T opens the chat, and Shift+F1 to F4 are quick chat (below).

### Orders with the mouse

In an Offline Battle player 1's orders button is about what the pointer is on, not about what his buddy has ahead; in an
online match every player's is, unless the host turned *Orders with the mouse* off in the room's rules, which is for
everyone and for all the battles of that session. The order is the one that fits the thing: an enemy or his vehicle is attacked, an enemy base too, your own base is defended,
a crate is fetched, an empty vehicle is got into, a tree or a bench is destroyed, the ground is a place to go to and stay
at, and a teammate, or yourself, is followed. While the button is down the order's word is at the pointer, the thing has yellow corners and the
buddies wear their numbers, the same as on their pods at the top. The one who would go has his number and his pod on
gold and, with HD graphics, a gold line around him; so has the one an order has just gone to, for a moment, and those of
a row of the panel when the pointer is on it.

| You do | What happens |
|---|---|
| Point and tap the orders button (R, forward side button) | The nearest buddy with nothing to do goes |
| Hold it for half a second, then let go | All of them go |
| Hold it and click the left button | A menu asks who goes: click a number, or ALL |
| The same on a teammate, or on his pod | His own menu: follow me, defend the base, stay there, switch to him |
| Right button, or the pause's, while it is held | The order is taken back |

Under the pods the panel ORDERS has a row for each order with the numbers of the buddies at it. The cross of a row calls
them back, FOLLOW ME, ALL calls everyone, and a click on a number opens that buddy's menu. A buddy that is called drops
what he did and comes with you. With QUEUE ticked a new order waits for its turn after what the buddy is doing, instead
of replacing it: up to three jobs that end (attack, destroy, fetch) and, after them, one order that does not (defend the
base, stay there). His row shows the signs of what comes next; the pointer on a sign says what it is and marks its thing
in the battle, and a click takes it out. While you steer a buddy yourself his orders wait, and he takes them up again
when you go on to another.

A buddy who drives a vehicle fetches crates with it: tanks and bikes hold two, planes, saucers and the rocket three. He
goes to the crate you pointed at and takes it to the pad, with whatever else he ran over on the way. With QUEUE ticked,
crates told one after the other are loaded on the same trip while the vehicle has room, and the pad comes after the last
or when it is full; a crate the full vehicle had no room for is fetched on the next trip. His row has a square for each
crate the vehicle holds, gold for those it has. (In the game as it was a driver could not be sent to a crate: he gave up
at once, and went to the pad as soon as he had run over any.)

With a controller, or with the keys alone, the binoculars point: while they are up (R2, V) the middle of the picture is
the pointer. Tap the orders button (L1) and the nearest buddy goes; hold it and the menu comes, the directions go through
it and letting the button go answers. ○ takes the order back and □ turns QUEUE. The right stick's button (R3) puts the
controller on the panel: the directions go through it, ✕ does what a click would, and a line under the panel says what
that is; ○ or R3 leaves. On a menu or on the panel the directions are not your buddy's, who stands still meanwhile; the
battle does not wait.

With the pointer at rest for six seconds, or with a controller and the binoculars down, the orders button is the game's
own again. In split screen all of this is player 1's, in his own view; the others give orders as the game has them. A
controller shakes shortly when an order goes, if *Vibration* is on.

## Offline Battle (1-4 players on one PC)

The launcher's *Offline Battle* page sets up a battle on this PC, for friends, computer teams or both. *Players*: 1 to
4, one more than the controllers plugged in at most. With fewer controllers than players, player 1 has the keyboard and
the controllers go to the others; with one for each, player 1 has both the keyboard and the first controller. *Computer
teams*: how many (*Auto* fills the map). A map has room for as many teams as it has bases, players and computer teams
together: 2 to 4 on the game's own maps, up to 12 on a custom level whose maker placed that many. Then the battle type,
map (the ones with enough bases), limit and toys (*Map's default*: the ones made for that map, or those of the
world it is from), *Max buddies* (the most a team can have: 4 as in the original, up to 12; it starts at what the
map says) and *Start battle*: the game opens
straight in it, the screen split between the players, and the page comes back when the battle ends.

The list in the bottom-right corner (with four players, in the middle below the map) has a row for each team: its colour, who
plays it and how many buddies it has now. The players at this PC are in yellow on a lighter band, the first with the nickname of
the launcher; a computer team is *CPU*; a team that is out of the battle is grey with crossed eyes. Where many teams leave no room
for the scores above it, the points are a column of the list.

## Online play (2-6 players)

Online play is still experimental: if a match stops with a connection problem or "the games diverged", please
report it with every player's `teambuddies.log`. Everyone needs exactly the same version of the game, to the
last number and the same beta: with another one you can't join, and the launcher says which version the host has.
Nobody needs the disc, and who has it plays with who has not.

### Getting into a game

Online play starts from the launcher's *Online* page (the game's own menu has no multiplayer: it is for the story):

- *Quick Match*: puts you in a game with other players looking for one (up to 6) and picks the host.
- *Open rooms*: the public rooms for your disc, each with a *Join* button.
- *New public room*: anyone can join it, from the list or Quick Match. *New private room*: only those you give the
  room code can join. Either way the waiting room shows a 5-letter room code you can send to your friends.
- *A room code*: type a friend's code to join their room.

No port forwarding is needed for room codes and Quick Match: players find each other through the matchmaking
server (`match_server`, by default the project's public one; you can run your own `server/tbmatch`). The game
connects players straight to each other where it can, and passes the moves on for those who can't. If the server
can't be reached, a private room opens without a code and says why; friends then join with your address.

In the game F9 opens a window to join or make a room too (on Linux the address is asked by `zenity` or `kdialog`).
Command line: `--quick [port]`, `--room [port]`, `--listed [port]`, `--code <CODE>`, `--host [port]`, `--join <address>[:port]`,
`--rejoin` (back to the match the game was closed in), `--server <host[:port]>` (overrides `match_server`), `--delay N` (input delay, up to 15 frames),
`--exit-after-session` (leaving the waiting room or the session closes the game instead of restarting it offline).

The waiting room shows in the launcher (the game runs it unseen): the room code, the players, quick chat, and for
the host the battle (type, map, limit, toys and the most buddies a team can have, the maps that fit the room's players), the rules (radar, the
others' health and buddies, orders with the mouse) and *Start match*. Every player's game then opens in
the battle. After the battle (and its results) the game window goes away and the launcher
shows the room again: the host picks the next battle and presses *Next battle*, and every game opens straight in
it; *Leave* ends the session.

Until the match starts the host can kick a player out with the X beside them. That player can't come back to the room by its code, the
list or Quick Match, and neither can anyone on the same internet connection. A match server that is too old for this shows no X.

### Waiting room

A room opened with F9 or the command line has its waiting room in the game's window. It shows the room
code, each player's name, ping and who is ready, and the progress while a level of the host's is sent. The host is
player 1; the others become players 2-6 in the order they join. When everyone is ready the host presses the start
button shown on screen; the screen says *STARTING* for a moment while every PC gets ready. The leave button shown
on screen leaves the waiting room.

The same window says why a session ended, and, when the game was opened without the launcher, that battles are
chosen in the launcher.

Quick chat: L1 says GG, R1 WAIT, L2 GO and R2 THANKS in the waiting room;
Shift+F1 to F4 say the same at any time, battles included.

### Chat in battle

The room's conversation goes on in the battle and back in the room after it. What the others say shows at the left of the screen,
above *MENU*, for a few seconds. T opens the chat (*Settings > Buttons* in the launcher changes the key): it shows the last lines said,
Enter sends what you write, Esc closes. While it is open your keys and controller do not move your buddy; the battle goes on for everyone.

- With a controller: Start, then *Write in the chat*; left and right choose one of the four quick chat phrases, Cross / A says it.
- Click a player's name beside *MUTE* to read them no more, until you leave the room; click it again to undo.
- A line has up to 80 letters, accented ones too. After four lines in a row, one goes out every second and a half.
- *Settings > Game > Chat in battle* in the launcher, or *Show the chat* in the battle's menu, turns it off (`online_chat`).

### Picking the battle

- The battles of a room are picked in the launcher, by its host: the battle type, map, limit and toys, the computer
  teams (as many as the map has bases for), the most buddies a team can have and the teams' strength stars. A team
  with stars takes less damage: half with one, a sixth with five. Every map, battle type and toy is open online,
  whatever your story progress (your save is not changed). The game's own menus are not in the battles' game.
- A room opened with F9 or the command line has no battle picked: it plays a Death Match on the first map with a base
  for everyone, and plays it again when it is over. The waiting room says so.
- A player who leaves turns into a computer team from the next battle (with 2 to 4 players).
- When the host leaves between two battles the session ends for everyone.
- The host's analog stick setting counts for everyone.
- After each Death Match the top of the screen says who won (the last team left) and every player's wins so
  far. Other battle types are not counted. The score starts again with a new session or when a player leaves.

### What's different online

- Every battle starts with the teams' bases shuffled.
- With 3 or more players the multitap is turned on for everyone.
- A map has room for as many players as it has bases, computer teams included: 2 on Battle Hill, 4 at most on the
  game's other maps, up to 6 on a custom level with that many (and up to 12 teams, with the computer's). A room takes a 5th and a 6th player only when its host has
  such a level, and starts only on a map with a base for everyone.
- With 5 or 6 players every battle type can be played. Players 5 and 6 have their own colours.
- The two boxes at the top right, left of your team's pods (where the game shows its build icon), give your team its
  build instructions with the mouse, as L2 does on the pad. The right one shows the game's picture of what the team
  builds now (a crate when nothing); a click opens a row of every picture the map has, and a click on one sets it
  at once, without going through the others as L2 does: the game's own picture of it floats over the stacking pad,
  as after an L2 tap (online it travels with your input, so everyone's game does the same in the same frame). The left one is the game's free build globe (L2 held), dimmed under a "no" sign
  while free build is off; a click turns it on or off (the game's globe floats over the pad, as when L2 is held),
  and picking an item turns it off. L2 on the pad works as in
  the game. While the battle's menu is
  open the boxes are hidden. The game's own build icon is never shown, and your team's pods (a
  capsule a buddy, filled as far as its health, the marker under the one you steer) are drawn again from the game's
  own pictures, crisp, at the top right by the HUD's margin.
- Over the buddy each player steers, everyone sees that player's nickname (your own in yellow; `[GUEST]` before it without an account).
- START (or the MENU button above health and ammo) in a battle does not pause the game: it opens the menu only on
  your screen (CONTINUE, EFFECTS and MUSIC for your PC's sound, LEAVE MATCH) and the battle goes on for everyone,
  your buddies standing still until you close it. The game's own options (camera, its sound levels) are
  the match's, so they are set offline. Leaving lets the others play on;
  the host's leaving ends the match for everyone. The battle against the computer started from the launcher has the
  same menu (LEAVE BATTLE goes back to the launcher).
- Each PC shows only its own player, full screen. The radar map is round and turns red while your base is under
  attack. The host picks what it shows in the launcher's waiting room (`online_radar`): the map and every team's
  base with your own buddies, not the other players' (default), everything, or no radar at all.
- The list of who plays, in the bottom-right corner (below), also shows every player's ping, and the health of your own buddy;
  the others' health and buddies too if the host allows it (`online_stats`).
- European disc: the match runs in English on every PC, so all the games stay the same; each PC shows the game's
  text in its own `language` (hardware renderer). The spoken lines and the titles drawn as
  pictures (map and battle type names) stay English, and a long translation can be cut where the game's box ends.

### Connections

- All PCs run the whole game and send only the pad input. In a battle your own buddy moves at once: the game guesses what
  the others are doing and, when their input arrives, puts right what it guessed wrong. A check every 2 seconds spots desyncs.
  In the menus, and while a battle loads, everyone's input waits a little instead, as long as the slowest connection needs.
- In a room made through the matchmaking server (room code, room list, Quick Match) the server keeps the
  clock and collects everyone's input. When one player's connection is late the others do not stop: that
  player's buddies repeat their last move for up to a quarter of a second, then stand still until its
  input arrives again. The ping lines then show every player's ping to the server, your own too, all marked
  `S`, and a line turns orange while the server has nothing from that player. A PC that cannot draw every
  frame in time skips pictures to keep up, so only its own picture gets less smooth.
- Without the referee, or in a game joined by address, the PCs send their input straight to each other: you see the others
  sooner, but a player who isn't heard stops everyone after about half a second, until it is back or 10 seconds have passed.
- Without the referee, when a player's game **falls out of step** in a battle, it gets the battle from another player and goes on,
  in a second or two: the others don't stop, that player sees the battle jump. The match that most players have counts; with two players,
  or as many on each side, the host's. After the fourth time in five minutes that player is out; if it is the host, or there are
  only two players, the match ends.
- While you play, the top-right corner shows your ping to every other player, like `P2  34 MS`, about once a
  second. One slow connection slows everyone, so this shows whose it is. `H` after it: that player reaches you
  through the host; `S`: through the matchmaking server. A line turns orange when the game just had to wait for
  that player. `--`: not known yet. A player whose version never answers (0.8.1 or older) gets no line.
  `show_ping = false` hides it.
- When the game waits over a second for a player, the screen says who it is waiting for.
- If a player leaves or drops, a short message at the top says so ("Player 3 left", "Player 3 disconnected") and
  the others play on; that player's buddies stand still.
- In a room made through the match server, a player whose **connection fails for less than two minutes** is not out: the
  others play on, and once it is back that player's game runs quickly through what it missed and plays again. While two or more others play on, the place is kept for ten minutes: who was away for longer than two gets the
  match as it is from one of the others, during a battle, and plays again.
- The same goes for a player whose **game closed by itself** (a crash, the PC switched off): the launcher
  asks whether to go back to the match, and the game (`--rejoin`) takes its place again and gets the match from one of the others. Who leaves the match or closes the
  window is out.
- With the referee, the same happens when a player's **game falls out of step** with the others' in a battle: that player waits about ten
  seconds while the match comes from another player, the others play on. After the fourth time in five minutes, that player is
  out.
- In a room code or Quick Match game, two players who lose the link to each other both stay: the host passes
  their moves on. In a game joined by address, one of them leaves.
- If the host leaves in the middle of a battle, you keep your team and camera until that battle is over; then
  the game continues offline. The same happens when only one player is left.
- Port: UDP 7845 (`online_port`). The game asks your router to open it (UPnP and other common methods) and
  closes it again when you leave. Only for games joined by address must the host's port be reachable: if the
  router won't open it, forward it by hand and allow the game through the firewall.

## Problems

If the game crashes or stalls, the reason and a stack trace are written to `teambuddies.log`; attach it (and
`teambuddies.ini`) to a bug report.
