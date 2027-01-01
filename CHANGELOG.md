# Changelog

## 0.20.0-beta4 - 2027-01-02

### Added
- **TB Online, the app for Android phones**, the first: the same launcher laid out for a phone, and the battles, offline and online with the
  PCs of this version. A controller is drawn on the screen while no real one is connected (Settings can keep it always or never there). Android 8
  or newer, with Vulkan. It has no Story Mode, Level Editor or updates of its own.
- **Without the server's referee your own buddy moves at once too**, however far the others are, and you see them sooner: with 300 ms
  between two players, everyone's moves used to wait about 180 ms. The game guesses what the others do and puts it right when their moves
  arrive, as it did with the referee only. Online: every player needs this version.
- **Without the referee a match no longer ends when a player's game falls out of step in a battle**: that game gets the battle from
  another player and goes on, while the others keep playing. The match that most players have is the good one; with two players, or as
  many on each side, the host's.
- **The room says when the referee is worth turning off, or on**: the launcher measures how far the players are from each other and from the
  match server, and tells the host above the chat when the other choice would clearly play better, with how much would be gained. One
  button does it, the X closes the advice for that room. It is measured again when somebody comes or goes. Online: every player needs
  this version.
- **One red crate of your own set can build anything**, a tank too: it could be a weapon only. In Bomb Ball and Capture, where the Buddies
  begin with the weapon of that crate, they have the map's own if you put something else there. Online: every player needs this version.
- **Land mines**, a new weapon: a Buddy throws one a short way, it lies there, and it goes off when an enemy walks or drives over it. Your own
  side can walk over it, but keep away when it blows: the explosion hurts whoever is near. A rim in the colour of its team says whose it is,
  and its red light blinks once it is ready, a second after it lands. It waits until the battle ends; a team can have 50 of them, and with one
  more its oldest goes up in smoke. The computer's Buddies lay them in advance, on the ways to their base, where these are narrow and where
  crates fall, and in front of an enemy that comes near, then get away. Choose *Land Mines* for a crate of a set of your own, on the *Weapons*
  page: the game's own crates stay as they are. Online: every player needs this version.
- **The open rooms say how far their host is**, before you go in: near, not far, or far, when the match may lag. Your country's flag can be there too,
  beside your name, in the public rooms you open: only if you turn it on, in *Online*, above the list. Both need the match server's update.
- **Who plays on a PC and who on a phone**: the room says it beside each player, and the list of open rooms of who opened them.

### Changed
- The launcher's sounds of moving, choosing and going back are the three first chosen for it, in place of the notes of beta 3.

### Fixed
- **With a ping of about 300 ms or more, your own moves no longer come late with the referee on.** The game took the time it spends
  putting the others' moves right for a wait, and never got far enough ahead of the match server for your moves to be there in time.
- **The game no longer stops when a pile of your set builds the Frozen Scientist.** He is only in the story's missions and no crate can give him:
  the choice of a set's toys no longer shows him, and a set or a level that has him gives a plain Buddy. Online: every player needs this version.
- **The longbow, the snowball, the pistol and the paint gun can be seen**, in a Buddy's hands and as they fly: arrows, snowballs and balls of
  paint. They could be chosen for a set, and worked, but nothing was drawn. The mine machine's mines can be seen too. Online: every
  player needs this version.
- **The launcher's question of how to play no longer looks as if somebody were already signed in.** It showed a name with a tick, and no
  longer does: the page says that you are not signed in yet, and each of the two ways, with an account or as a guest, lists what it
  gives. The guest's side shows how the others will see the name once you type one, and says why its button is off before that.
- **An order leaves the ORDERS panel when it is done.** The row of *Attack the base* stayed after the base was destroyed, for seconds or
  for as long as that Buddy went on fighting nearby, and so did *Defend the base* with your own base gone, the row of an enemy who had
  died, of a tree that had fallen and of a crate already on the pad. What waited behind it in the queue now begins at once, and that
  Buddy is free again for the next order. A Buddy who is dying can no longer be pointed at for an order.

## 0.20.0-beta3 - 2026-12-31

### Added
- **The launcher with a controller**: everything in the launcher can be done from the sofa. The d-pad or the stick moves a ring from
  one thing to the next, A chooses, B goes back, LB and RB change section, Menu starts the battle; a row at the bottom says which
  button does what, with the signs of your controller. A text is typed on a keyboard on the screen, with ready phrases for the chat.
  The arrows, Enter and Esc do the same from the keyboard. *Settings > Display > Launcher size* draws everything larger for a TV, by
  itself when the launcher fills a big screen; F11 is full screen on Linux and macOS. The Level Editor still needs a mouse.
- **Sounds in the launcher**: a short sound when you move, choose and go back, with the mouse, the keyboard or a controller.
  *Settings > Game > Launcher sounds* makes them quieter, louder or silent.
- **The host can kick a player out of the room**: in the waiting room of the launcher, the X beside each player, which asks before it
  does. Whoever is kicked is told so and can't come back to that room, and neither can anyone on the same internet connection.
- **Problem reports, if you want them**: the first time, the launcher asks whether it may send us a report when the game closes by
  itself, stops, runs slowly or loses an online match. A report says what went wrong, the framerate, the ping and what the PC is made of
  (processor, memory, graphics card), never who you are, your files or your chat. Nothing is sent unless you say yes. *Settings* has
  the switch, and shows you the last report as it was sent.
- **The room's chat is in the battle too**: press T, write, Enter. What the others say shows for a few seconds above *MENU*, and the
  conversation goes on in the room after the battle. With a controller: Start, *Write in the chat*, and one of the four phrases. You can
  mute a player, change the key, or turn it off (*Settings > Game > Chat in battle*). Accented letters work, in the launcher too. Online:
  every player needs this version.
- **See more of the battlefield, or see it from nearer**: Ctrl + wheel while you play, Z, or a click of the left stick on a controller. It is
  each player's own choice, also online: only your picture changes. *View distance* is in the battle's menu and in *Settings > Controls* too,
  with one for the maps larger than 64 x 64. Online: every player needs this version.
- **Orders with the mouse**: point at something and press the orders button (R or Mouse 5). The word at the pointer says the order for it,
  and who would go: attack, destroy, fetch the crate, get in, defend the base, follow me, or go there on the ground. A tap sends the nearest
  Buddy with nothing to do, held it sends them all, held with a left click it asks *WHO GOES?*. On a teammate it speaks to him. The panel
  *ORDERS* under the Buddies says who is at what and calls them back; with *QUEUE* ticked a Buddy keeps up to three jobs for later. With a
  controller the same through the binoculars. With the mouse at rest the button is the game's own, as before.
- **Online, the host says whether orders with the mouse can be given**: *Orders with the mouse* in the room's rules, on at first. Each player
  orders the Buddies of their own team. Online: every player needs this version.

- **Search by name** when you choose what a pile of a set builds: type part of a name in the launcher's language, accents or not.
- **What a thing is good at, before you choose it** (*Weapons*, a set of your own): point at a weapon, a vehicle or a Buddy and the bottom
  of the list says how it does beside the others of its kind, with bars for damage, rate of fire and range, or life, speed and strength,
  how many shots or seats it has, and what is special about it: it burns, freezes, seeks, heals...
- **Each thing beside its super version** in that list, and a *Super* button on each pile of the set, which changes one into the other.

### Changed
- **Your maps are listed with the newest first**, and each says when it was made or downloaded. *Order by* puts first those you updated or played
  last instead, or lists them by name, on the *Maps* page and where you choose a map for a battle. The launcher remembers it.
- **Battles are seen from a little farther**: 125% of the original's distance, and 150% on the maps larger than 64 x 64. 100% is as it was.
- **Online, everyone in a room needs exactly the same version**, betas too: 0.20.0-beta3 plays with 0.20.0-beta3 only. A room you can't join
  says which version its host has, with the beta's number. When yours is the older one and an update is out, *Update* is beside the room.
- A battle begins sooner: its ground is worked out in about half the time. The picture takes over a third less video memory, which
  helps PCs without a graphics card of their own most, above all with MSAA.
- **The seats of a room say what is going on**: one for each base of the map, with who has it: a player, a computer team, or nobody yet.
  A line under them counts them. The open rooms say the same, once the match server is updated.
- **Computer teams are never more than the bases left**: the choice stops at what the map has room for and says why, online and in
  Offline Battle. When someone comes in, or the map changes, the teams too many go by themselves and the launcher says so.
- **A match no longer starts when you are more than the map's bases**, and the map is no longer changed behind your back: everyone in the room reads why
  nothing starts. The map picker says how many bases each map has and which ones are too small for you.
- Quick Match looks for a room whose map has a base for you.
- The others in a room see the match's rules too, and what the host changes has a mark for a few seconds.
- The battle's menu no longer has *Controls: Type A, B or C*, which swapped jump, fire and break crate whatever the keys chosen in the launcher.
  What each key and button does is chosen in *Settings*, *Buttons* alone. Online: every player needs this version.

### Fixed
- **Every weapon, vehicle and Buddy has its own picture** in the launcher, the level editor and the battle's display. Seven turrets, the
  Super Shotgun and Laser Eyes had a Buddy's head, many tanks the plain tank's, and four grenades a mine's. The better version of a thing has a
  white rim. A turret that the crates build shows in the build boxes too, instead of a number.
- When you choose what a pile of a set builds, the names are written in full.
- **A set of yours can have any Buddy in any of its piles**: up to eleven types in the same battle, each with its own life, speed and strength. Those that
  the battle's own crates don't give had none of these, and a battle with them could stop. Online: every player needs this version.
- **After a battle, the others in the room see what the host picks for the next one**: map, type, limit, everything. It stayed at the battle before.
- A map that you do not have shows with its own name while the host picks it, not with another map's. After a battle on a custom map, the host is offered only
  the maps that everyone in the match can play.
- In the battle's menu a volume that is dragged with the mouse no longer changes the ones above and below it.
- **The Death Ray turret goes quiet when it stops shooting.** Every shot left behind a hum that never ended, and after a dozen of them other sounds
  went missing. The same goes for every turret, vehicle and weapon that sounds for as long as it shoots: the sound ends when whoever
  shoots lets go, gets out, dies or runs out of ammunition, and when the turret is destroyed. Story Mode has the same fix: it is 0.19.2's game.
- The effects and speech volumes of a battle count at once for the sounds that are playing too, not only for the next ones: at zero they are silent.
- **A Buddy that drives can be told to fetch a crate.** He gave the order up at once, and went home with the first crate he ran over. He now
  brings the crate he was sent for, and with jobs in a queue he loads the next one while the vehicle has room. The computer's drivers too.
- A set of your own with the pistol, the longbow, the paint gun or the snowball is played: the battle used the map's toys instead, and
  did not say so. They can't be in a set with new weapons, and the launcher tells you.

## 0.20.0-beta2 - 2026-12-30

### Added
- **Random maps**: on the *Maps* page, *Random* has the level editor make a whole map from a seed, without AI and without a connection. A
  slider goes from calm to crazy, and each map has a code: whoever types it gets the same map.
- **Community maps say which version they are for**. One that needs a newer game is shown with *Update to play it*.
- **Update for 0.20**, for who shared a map from 0.19: one button on *Share yours* makes it a map that needs no disc and sends it. Whoever still
  has 0.19 keeps the one before.

### Changed
- The **weapon workshop has a page of its own**, apart from the level editor: *Weapons* opens it, and a map you have open stays open.
  In the level editor, *Crates* still puts your weapons in the crates, and *Make a new weapon* opens the workshop beside the map.
  The launcher gets level editor 0.6.0 by itself.
- The *Maps* page shows in one block the ways to make a map by hand and, beside them, those that generate it: *Random* and *With AI*, each
  saying what it takes. It asks for version 0.6.0 of the level editor, which the launcher downloads by itself.
- Story settings: the texture filter that uses a neural network says that it runs on this PC and sends nothing.
- A Community map shared from 0.19 can be downloaded with 0.20 only once its author has updated it, with the disc too. Until then it is in the list and says so.
- **Battles always have the larger limits**: the *Battle limits* choice of Offline Battle and of the rooms online is gone. Every battle has room for
  up to 200 crates on the map, 64 vehicles and turrets, 256 shots in the air and 192 things on the ground to pick up, at the same speed as before.
  On the fullest maps crates no longer stop falling at 40, and big explosions keep all their smoke and sparks. Online: every player
  needs this version.

### Fixed
- **The launcher installs updates by itself again**. In beta 1 it stops with *the package holds something other than files*: download
  this version and open it once. It installs over beta 1 and keeps your saves, maps and settings.
- **Story Mode no longer closes as it starts** with a disc whose `.cue` doesn't say where its track begins.
- The framerate no longer drops when many planes, tanks or Buddies that hide are in sight: they look the same and cost the graphics card much less.
- Battles with many Buddies, planes and explosions are smoother: shadows are simpler where the ground is level, and marks and effects outside the picture are no longer drawn.
- **Buddies that have lost their base go on the attack**: a computer's team without its base used to stand about and wave. Now they all go for
  the nearest enemies and their bases. Whoever has no weapon takes one from the ground if there is one near, and fights with bare hands
  if not. Your own team does the same while it builds by itself (*AUTO*).

## 0.20.0-beta1 - 2026-12-30

### Added
- **It lives beside 0.19**: this version has a folder of its own, so the one you had stays as it was and both can be opened. The first
  time, your saves, maps, settings and account are copied from it. A beta offers the next betas and then the definitive version.
- **Online and Offline Battle need no disc**: install the game and play. The maps, the rules, the look, the effects and the songs are ours.
  With your European disc the Buddies speak too: choose it on the *Story Mode* page, which is the only part that still needs it, and the
  launcher takes their voices from it in the background. Who has the disc and who has not play online together, in the same battle.
- **With the CD or without?** The first time it opens, the launcher asks, and says what each way gives. It helps to find the CD's copy among
  your files, and says what to do when the file isn't the right one. Whoever had chosen the CD already only reads that it is still in use.
- **New 3D models of our own** for the HD look, as simple as the originals but with round edges: all the tanks, the motorbike, the jeep,
  the bicycle, the laser bike, the snowmobile, the golf cart, the moon buggy, the bulldozer, the bus,
  the hovers, the saucers, the walkers, the big boss, the planes, the microlite, the jump jets, the helicopter and both stealth bombers,
  with the missiles and bombs they carry. They are as large as before and drive the same,
  but now their wheels roll and their tracks run as they go.
  The animals, the ghost and the other characters are ours too, in flat comic tones like the Buddies. The **trees, palms, cactuses, rocks,
  snow and the moon's mushrooms** have them as well, and so do the **houses, the church, the post office, the farm, the windmill, the dog house, the tent and the
  mechs' hall**: all stand where they stood, and a map full of trees is drawn faster.
  The statues, the temples, what is Japanese, the furniture and the small things have them too.
  So do the pair of Buddies in the biplane, the four glass towers, the mittens of who throws snowballs,
  the hangar, the house of cake, the building with the sphere, the generator, the charger, and the pillars, doors
  and ruins of the story's square. The frozen scientist is round like the Buddies and wears the drawing he had.
- **Story Mode is a game of its own**: it opens the game as it was in 0.19, with its menus, its look and your saves, while Online and
  Offline Battle run in the new one. The first time, battles are ready first and the story gets ready in the background: its page
  shows how far it is. Custom weapons and Buddy packs are for battles only. It takes about 80 MB more on the disk.
- The **launcher in Italian and Spanish**: *Language* (Settings, Game) is now one setting for the launcher and the game, and the
  launcher changes at once. During online play the port's notices and the match's menu are in it too. *Ask every time* is gone
  from it. The names of the weapons, vehicles and Buddies that crates can hold are translated too. The patch notes, the names of maps
  and the level editor stay in English.
- **Strength stars** in the launcher, for Offline Battle and rooms online: a handicap to even out a match. Each team gets 0 to 5, and
  the pop-up says what each number does, from full damage down to a sixth. The host gives them and everyone in the room sees them. All
  teams start with none. Online: every player needs this version.
- **Battles of up to twelve teams**, players and computer teams together, in every type of battle, on custom levels with that many
  bases (*Computer teams* in Offline Battle and in rooms online; six of them people). More than 36 Buddies in all bring the
  extended limits. Online: every player needs this version.
- **Battle limits** in the launcher, for Offline Battle and rooms online: *Original* keeps the game's own, *Extended* leaves room
  for up to 200 crates on the map instead of 45, 64 vehicles and turrets instead of 18, 256 shots in the air instead of 70, 192
  things on the ground to pick up instead of 48, and more smoke and sparks, without slowing the battle down. The host picks. How
  much of it there is stays up to the map: the game's own maps have as many crates and vehicles as before. Online: every player
  needs this version.
- **Weapon sets** (`.tbweapons`, docs/TBWEAPONS_FORMAT.md): a file with your own numbers for the game's weapons and their shots
  (ammo, rate of fire, damage, blast, range), another weapon's sounds and another shot's effects; a toy can become another
  weapon with a name of its own, and a weapon can look like another one or like one the game never used. For Offline Battle
  (`weapon_set` in `teambuddies.ini`); a custom level can bring its own in its `.tbmap`; online the host's set is everyone's. A set can
  also give a weapon **its own colours** and **its own 3D model** (`tools/hd_arm_obj.py` makes one from an OBJ file, `tools/hd_textured_obj.py` one with a **picture on it**, as round and detailed as you like), and add up to four
  **new weapons** that replace none of the game's, for the crates of a custom level; a weapon can fire a shot that is seen as another weapon's (a Gatling that throws grenades), and what it fires can have a look of its own in flight too. A new weapon can have a **picture of its own** in the HUD. Several sets can be on at once, and their new weapons come from the crates of any battle: two crates side by side, four in a square. A set can also have
  **new power-ups** made of effects that combine (docs/POWERUPS.md). The launcher has a **Weapons** page: every weapon you made or added (also by dropping a `.tbweapons` file on the window), with an *Edit* button that opens the weapon workshop of the level editor on it.
  You bring them into battles with **sets of your own**: a set says what each pile of crates builds, the bigger piles of the 3 x 3 pads too, from your weapons and the game's weapons, vehicles and Buddies, and starts from any of the game's sets. Yours are on top of the *Toys* of Offline Battle and of the rooms you host, where everyone plays with it. Online: every player needs
  this version.
- **HD models in custom levels** (docs/TBMAP_FORMAT.md, `hd/`): a level can bring 3D models of its own with a picture on them, made in
  Blender or another program (`tools/hd_scene_model.py` reads GLB and OBJ), in place of its trees, houses and rocks or as
  decorations, up to 8192 of them. Seen with the **HD graphics**; they change the picture only, so they are not solid. The level editor does not
  show them yet.
- **Buddy packs** (`.tbbuddy`, docs/TBBUDDY_FORMAT.md): a file with animations of your own for how Buddies stand, walk, jump, kick or
  celebrate, for all kinds or some, seen with the **HD graphics** (`buddy_pack` in `teambuddies.ini`). They change the picture only, on
  your PC, unless one says otherwise: battles play out the same, also online. No page in the launcher yet. A pack can also give a kind of Buddy a **look of its
  own**: a PNG for its clothes, as detailed as a photo, which keep each team's colour where the picture says so, others for its expressions, and what it wears
  (`tools/tbbuddy_pack.py --template` writes a picture to start from). Its body, hands and feet can also be **3D models of your own** with a picture
  on them, made in Blender or another program (`tools/tbbuddy_model.py`). Online each player's team shows in that player's own pack, which
  the waiting room passes round (up to 256 KB). An animation can also **count in the rules** (`"rules": true`): a jump, a kick or another
  move then takes as long as it does, with and without the HD graphics; online the host's count for everyone. Online: every player
  needs this version.

- Online, a player whose **connection fails for less than two minutes** keeps the place in the match: the others play on, and
  once it is back that player's game catches up in a few seconds and plays again. Both sides are told on the screen. The game
  must stay open, and the room be made through the match server. Before, ten seconds were enough to be out. Online: every
  player needs this version.
- Online, a player whose **game falls out of step** with the others' gets the match again from one of them, in about ten seconds,
  and plays on: before, that ended the match for that player, or for both when only two played. With three or more players the
  same brings back who had no connection for up to ten minutes. During a battle, in a room made through the match server.
  Online: every player needs this version.
- Online, a player whose **game closed by itself** in the middle of a match (a crash, the PC switched off) can come back to it: the
  launcher asks, and the game takes its place again and gets the match from one of the others. The place is kept for two minutes, for ten
  while two or more others play on. In a room made through the match server, with a battle picked in the launcher.

### Changed
- Launcher: **its music has a volume**. At the top right the speaker switches it off and on, and the slider beside it says how loud. The
  launcher remembers both, and it starts as loud as before. It no longer follows the game's *Volume*.
- **Online and Offline Battle start at once**, the first time and after an update: the game no longer has to be made on your PC. Story Mode's
  still is, in the background. Online: every player needs this version.
- **The Buddies' voices** are ordinary sound files now, which the launcher makes from your disc, in every language; they take about 150 MB.
  The songs of some maps no longer run on into a piece of another one at their end, and a custom level's own music goes round without a gap.
- **Online and Offline Battle are always in HD**, on a graphics card with Direct3D 12 or Vulkan. Where neither starts, the launcher says so
  before you play and what to do about it; if the graphics card stops during a battle, the game closes and the launcher tells you
  why. **Story Mode** keeps its choice between the original look and HD: the switch is on its page, and the renderer, the texture
  filters and the rest of the original look are in Settings, *Story*. Online: every player needs this version.
- **A battle loads sooner**, and the loading screen stays until the ground is there, with a bar that goes to its end. A custom level's own
  `loading.png` is shown as sharp as it was drawn, no longer cut down to the console's colours and size.
- **Offline Battle** opens at once: the page shows the battles without the game waiting unseen behind it, and *Start battle* opens
  the game straight on the one you picked. *Set up battle* is gone: the choices are there as soon as you open the page.
- **HD graphics know how far away things are**: what is nearer hides what is behind it, also when the game draws them the other way
  round (a hand over a boot, a laser behind a machine). It takes some more memory on the graphics card.
- **Discord status**: it says *Team Buddies Online*, starts when the launcher opens and tells an online room, Offline Battle and Story
  Mode apart, with links to the website and the Discord server. The time goes on from the launcher to the game and back.
- **Online matches count which maps are played**: the match server hears a battle's map, its type, how many play it and how long it
  lasts, for a list of the most played maps. It hears nothing else of the battle, and the game plays the same without it.
- **The computer builds with more sense**, for its own teams and for yours when it builds by itself: teams of every size make Buddies of 2
  crates, Buddies of 4 and weapons side by side for the whole battle, more of the first while they are few. More of the team builds what was
  ordered: whoever is free joins in until seven in ten do, also one that is a little hurt, which used to look for something to heal it.
  Online: every player needs this version.

### Fixed
- A battle whose end came while a pad was throwing a **Superbuddy** no longer stops the game for ever. Online: every player needs this
  version.
- **Your Buddies fight back** when they are hit near the one you play, instead of going back to follow you. **Superbuddies** no longer
  stand still for minutes, over a weapon they cannot take or when their team is full. A Buddy of any team that is hit on its way to more
  rounds, or with a crate in its hands, turns on who hit it if it is armed and well. Online: every player needs this version.
- **A room without a time limit** (*Infinite*) got battles of five minutes, which also left out the host's own set of weapons.
- **Trees, rocks and flying shots of large custom levels** are drawn in HD like those of the game's own maps: they had kept the game's
  look, and the trees no shadow.
- **The HD ground's shapes are drawn whole** however many points they have: on some maps those of more than 32 lost a corner.
- **Custom levels with many animals and units**: a Capture level with ten animals stayed black or stood still at the start, and with
  more than 44 buddies, animals and other units together the game closed. A level can now have 32 animals; one more is left out. A
  group of more than six units is whole again. Online: every player needs this version.
- **Weapons do all their damage again** in Offline Battle and online: every team was given the game's five strength stars, which
  divide by six what hits its buddies, so most bullets took a single point. Teams 5 and 6 had no stars and fell six times as fast as
  the others. Online: every player needs this version.
- The game starts in the **language chosen in the launcher**, also with a story saved in another one: the save's language took its
  place. With three or four local players it no longer goes to English either. Online: every player needs this version.
- **Offline Battle** no longer waits for ever when the intro movies are on: only Story Mode has them, and their switch, *Intro movies*,
  is on its page.
- HD graphics: a buddy in a vehicle or at a turret is in HD, at the wheel, at the gun and on the other seats, and comes out of the
  opening as far as its rim. In the robots they were still the original's, and in the others the body hung over the hull.
- HD graphics: pads of 3 x 3 crates have their arrows, squares and lamps in HD, crates 3 long are in HD on every side, and so are the
  pictures of what only those pads make.
- Linux: when nothing was drawn for 3 seconds, as in a long loading on a busy PC, the check that notes it in the log could **stop the
  game for ever**. The same went for a crash, which could leave the game standing instead of closing it.
- HD graphics: a buddy's **weapon is no longer covered** by its body or its boots when it is before them, and does not show through when
  it is behind. The same goes for its hands, and for what it has on its back or belt.

## 0.19.0 - 2026-12-27

### Added
- Story: the **loading screen of a mission** is redrawn, in English, Italian and Spanish, and waits with a *Continue* button, so that
  its objectives can be read however fast the mission loads.
- HD graphics: the story's **level selection** is in HD: round islands, medals, the scenery and the training's crate, over a sky
  with a sea of clouds.
- New pictures on the home screen's buttons, rendered in 3D after the original ones: the story's world, two buddies, one behind the pad.
- HD graphics: the level selection's islands have their hole, and the hill with its trees comes down into it.
- HD graphics: the ground of those eight hills is redrawn, round and soft, with ponds, dunes and icing that drips down its side.
- The story's first screens (home, game select, team edit) and the loading pictures are on black.
- HD graphics: the frame round the level selection's chosen crate is new, and follows it without a jump; the stars that burst from
  a crate when it is chosen are in HD, light and see-through.
- Story: a **mission's words** are on black, with an empty line between their paragraphs and lines as wide as their window.
- The training's nine lessons, the numbers of a finished mission and their frame have new pictures, also with the HD graphics off.
- HD graphics: what was still low resolution is in HD: hidden buddies and vehicles, animals, the characters of maps and missions, the
  pieces of an explosion and the missions' objects. Weapons and power-ups on the ground lie in a ring of light.
- Story: the name in **TEAM EDIT** can be typed on the keyboard, up to 8 characters.

### Changed
- **New music**, composed for this project by mattiadelfranco: one song for the menus, which the launcher plays too, and one for the
  story's level selection. They start again without a pause, where the disc's stopped for seven seconds, and follow the same volumes.
- HD graphics: weapon beams are see-through trails of light in the original's colours: the laser is red, the wave white and magenta.
- Launcher: the website's logo, and the buddies as they are in HD now: the original faces, the game's team colours, new shoes.
- Windows: the game always draws with **SDL on Direct3D 12** now, the same way of drawing as on Mac and Linux; the Direct3D 11
  renderer and the *Graphics system* choice in the launcher are gone. Where Direct3D 12 does not start the game goes on by itself with
  Vulkan, with the same picture and HD. A PC with neither shows the original picture, without high resolution and HD, and says so.
- Windows: on a graphics card with little memory the resolution and the anti-aliasing are lowered to what fits, as Direct3D 11 did.
- `timing.txt` and the FPS counter no longer have the graphics card's own time, which SDL does not report.
- Boss missions: the boss's health is a larger bar with a skull and the word *BOSS*, and in *Mad Mechs* the mechs' own are smaller below
  it. It was a thin upright bar that nothing told apart.
- Tutorial: the instructions' letters are smaller, with air between the lines, and the button at the end stays inside the box.

### Fixed
- **Offline Battle**: the game that waits unseen for its battle no longer takes more and more memory on Linux, which could end it. When
  it does not answer, the launcher says so after 20 seconds and *Back* closes it. On some Linux PCs the page waited for ever; this may
  be the cure, but it could not be tried on one of them.
- Textures and 3D models no longer tremble while the camera moves.
- Story: in TEAM EDIT the name's box no longer moves to the right, and the letter being chosen is marked again.
- HD graphics: the shoes, the characters' faces, the hills of *Piggy in the Middle*, the caves of *Country Vile*, the stars round a
  stunned buddy, the smoke of damaged vehicles, the Ninja's trails and the electro gun look like the original's again.
- The computer's buddies no longer walk for ever against a tree or a house, most of all on big maps: they look for a way round
  what is in front of them. One with a long-range weapon no longer stands still on its way to attack, either.
  Everyone in an online room needs this version.
- **Max buddies** at 5 or 6: the computer's teams, and yours when it builds by itself, fill up about as often as they do with 4.
  From three buddies on they hardly built any more, a buddy on guard in a vehicle never went back to building, and a weapon
  nobody finished could hold a team up for minutes. With 4 nothing changes. Online everyone needs this version.
- Story: on a wide screen the level selection's sky no longer turns into black bars now and then, and the frame round the chosen
  crate and the lessons' pictures stay still.
- The battle's menu in the story and in local battles was shown at less than half the screen's rate, so moving through it
  looked choppy on any PC; it now follows the screen, and a change no longer paints its whole panel again.
- Story: the missions that count something (*That's Rubbish* and seven more) show their counter again, with a picture of what they
  count. Its number was written over the ammunition's, which looked as if it never ran down.
- The gold medal with the spade no longer has angry eyes, on the medals of the park and on the awards after a mission.
- HD graphics: the rubbish of *That's Rubbish* is four different things again, as in the original, instead of four bells.
- HD graphics: a buddy who gives an order flashes in the order's colour again, as in the original: red to attack, green to defend,
  yellow to build. It was always white, like a hit.
- Going from the controller to the mouse in the middle of a battle: moving the mouse is enough for the buttons on the screen to become
  the mouse's and the keyboard's, and for the mouse to aim steadily. A key had to be pressed first.

## 0.18.2 - 2026-12-26

### Added
- **Max buddies**: a team can have up to 5 or 6 buddies instead of 4. Offline Battle has the choice, and so does the host of a room
  online; a custom level can propose its own number. The computer's teams build up to it too. It stays 4 unless you change it.
- The battle's HUD shows how much health your base has left, below your buddy's health and ammo. The little house pulses while the
  base is being hit. Where there is no base to lose, as in the missions, it is not there.
- Mouse: a click on a buddy's bar, at the top right, steers that buddy at once, instead of going through them one by one. The bar
  under the pointer is outlined in yellow, and the click does not shoot.
- Launcher: the window opens taller, can be resized from its borders and maximized, and keeps its size. On a small screen, or with
  Windows' text enlarged, everything is drawn a little smaller so that it fits.
- Launcher: links to the website and to the code on GitHub, the game's and the level editor's, in the menu at the left.
- Launcher: a map of yours can be sent to the Community from the Maps page (*Share*).
- Windows: the game can draw with **SDL on Direct3D 12** (BETA), the same way of drawing as on Mac and Linux. Direct3D 11 stays the
  default: switch in the launcher's Graphics tab, Graphics system (Windows 10 or later). If it does not start, the game goes
  back to Direct3D 11 by itself.
- Launcher: a song of its own plays while it is open. *Music on* at the top right switches it off, and the launcher remembers it.
  It stops by itself when a battle or the story begins, and comes back when you do.

### Changed
- Online: everyone needs this version, older ones cannot join it (PROTO 36).
- The buddies' bars at the top right are closer to each other.
- Launcher: the waiting room online is in sections with icons: the players on top with their buddies, the battle and the match's
  rules in two tabs, a larger chat beside them, the way out and Start always at the top right. **Offline Battle** has the same order, and
  shows what the crates hold.
- Launcher: the Online page's ways to play are three cards, and the rooms in the list have a row each.
- Launcher: **Maps** keeps the ways to make a map together, and lists your maps apart from the downloaded ones. **Community** is now
  *Get maps*, *Downloaded* (play, update or remove what you got) and *Share yours*, with the steps to share a map and what was
  already sent apart from what was not.
- HD graphics: the buddies' faces follow the original artwork: a shorter window, and the mouth beside the eyes instead of below them.
- HD graphics: the ground is kept in the graphics card's memory and worked out there, instead of on the processor for every
  picture. Battles with much ground on the screen, four views and high frame rates gain the most.
- HD graphics: the buddies' bodies are kept there too and turned and lit by the graphics card, and weapons, vehicles, bases and
  effects are sent to it in less than half the space. Battles with many buddies on the screen gain the most.
- HD graphics: weapons, turrets, bases, power-ups, the buddies' hands, feet and hats and the backdrop are kept there as well; for a
  picture only how they are seen is worked out on the processor.
- Fewer late pictures in a battle: the graphics card's programs, its memory for the ground and the buddies' faces are made ready before
  it begins, and the big words (READY, GO, YOU WIN) are painted on a thread of their own.

### Fixed
- HD graphics with a frame rate above the original: hanging trees (Japanese maps) turned black in every other picture, and the line
  around the crowns of trees changed its colour.
- Online, between two battles: the host's *Next battle* in the launcher did nothing, the room stayed where it was. The battle picked
  there starts again for everyone.
- Launcher, Community: the text of the sign-in was cut at its end.

## 0.18.1 - 2026-12-25

### Added
- `timing_log = true` in `teambuddies.ini` writes a line a second to `timing.txt`: the pictures shown, the waits and what the
  graphics cost, with the PC's processor, graphics card and settings. For a report of a slow game; nothing personal is in it.
- Launcher: the battle's **toys** are shown, not only named: Offline Battle draws the weapons, vehicles and buddies the crates will make,
  and the Toys choice, there and for the host of a room, opens all 25 sets side by side. "Map's default" shows what the chosen map uses.
- Launcher: the battle's **limit** says how long it is (SHORT 5:00, MEDIUM 10:00, LONG 15:00) or how many points it takes. POINTS is no
  longer offered for a Death Match, where the game played it as SHORT.

### Changed
- Online: everyone needs this version, older ones cannot join it (PROTO 35).
- HD graphics are faster, with the same picture: the ground is worked out on several processor threads, and a picture between
  two of the game's (frame rate above the original) takes less than half the time it did.
- The HD menus are painted about five times faster at high resolutions, where every move of the selection took a moment.
- Windows: the graphics card gets a picture's triangles in a few large pieces, as on Linux and macOS, not in hundreds of small
  ones each with a buffer of its own.
- **Recommended** in the launcher's Graphics tab is balanced, not all at the top: with HD graphics a part of the monitor's frame rate
  between 60 and 90, without them the monitor's up to 165; MSAA 4x, or 2x above 6x; Smooth textures.
- With HD graphics on, the options made for the original's pixels are not offered and do not count: the xBR and AI texture
  filters, SSAA, 15-bit color and the "Pixels" aspect. What you had chosen comes back when HD is off.
- The first time you turn HD graphics on, MSAA comes on with them if anti-aliasing is off. It stays as you set it from then on.
- MSAA 8x and SSAA 8x are gone: full-screen the game already drew them with 4 samples. Settings with them now say 4x.

### Fixed
- Frame rate 60 on a screen faster than 60 Hz showed about 50 pictures a second, unevenly: now 60.
- Launcher: Start battle shows only once the game's battles are loaded. Pressed before, it started Battle Hill whatever you wanted.
- Custom levels with many things on them: a turret could be drawn as another vehicle, and the computer's teams stood still. The game
  has places for 290 models and never looks whether one is left; a custom level now has 2304, more than a map can use.
- Custom levels with more than 18 vehicles and turrets, all that a battle holds: those past the 18th are left out, and no longer
  damage the game's memory.
- The empty car on skis no longer makes the sound of its gun turning for ever.
- HD graphics: virtual reality maps larger than 64 x 64 tiles keep their grid of light, and are no longer painted as grass and rock.

## 0.18.0 - 2026-12-24

### Added
- **HD graphics (BETA)**: the ground, the scenery, the crates, the vehicles, the weapons and the effects drawn in a new look, on every
  map. Off at first; the switch is at the bottom of every page of the launcher, and turning it on picks the hardware renderer.
  Only the picture changes, so players with and without them can share a room. They need more memory (about 600 MB, up to
  800 MB on the biggest maps), and a slow PC can lose some speed.
- Custom levels up to **120 x 120** tiles, against the game's 64 x 64 (PROTO 34).
- Level editor 0.4.0, which the launcher now asks for: bigger maps, by hand or with AI, and maps made for the HD graphics, with the
  ground, the pads and the things on them shown in the page as the game draws them.
- Launcher: a link to the Facebook page (news) in the menu, beside the Discord one.
- Launcher: a **Community** page with the maps other players shared. Look for one, get it, play it, and share yours after
  signing in with Discord. Each map is checked before it shows, and is put together from your own disc. An **SD** or **HD**
  label says which graphics it was made for, and you can list only one of the two; it plays with either.
- Launcher: your **account** is at the bottom of the menu. Sign in with Discord and pick a nickname that nobody else can take: the
  rooms and the open rooms' list mark you as a registered player. Without an account you choose a name once, the first time you
  open Online, and the others see it as **[GUEST]Name**, in the battle too.

### Changed
- Online: everyone needs this version, older ones cannot join it (PROTO 34).
- Launcher: a new look, the web site's. Each section is a piece of ground of its own, with the new logo, fonts and icons, and in
  a room every player has their buddy over their seat. Everything is where it was.
- The battle's **HUD**, the **menus** and the game's **letters** are drawn anew at your screen's own resolution, for everyone, HD graphics or
  not, on one PC (split screen too) and online: icons, radar, buddies, orders and speech bubbles, in English, Italian and Spanish. The
  original HUD and the pixel font are gone, and `hud_style`, `hud_asked`, `font` and `hd_text` in `teambuddies.ini` are ignored. The HUD's
  size is now 75% unless you had picked another one (Settings, HUD size).
- Launcher: the HUD style and Text choices are gone from Settings, and so is the question about the new HUD at the first start.

### Removed
- The USA disc (SLUS-00869) and the European one in English, French and German (SCES-01923) are no longer supported: this
  version needs the European disc in English, Spanish and Italian (SCES-02986). With one of the others chosen the launcher
  says so and asks for another. Their saves are left where they are, in `savedata`.

### Fixed
- Launcher: closing it with a battle's room open ends the game that waited behind it, which kept running unseen.

## 0.17.0 - 2026-12-23

### Added
- Custom levels, European disc (SCES-02986): a turret can be built from crates and placed. It comes out small, in your
  buddy's hands: put it down where you want it and break it, and the turret stands there and fights for your team. The
  computer's teams set theirs around their pad, three at most (PROTO 33).
- Custom levels, European disc (SCES-02986): a level can have pads of 3 x 3 crates (`pad_size`), with six new piles and up
  to twelve more things to build. The computer's teams build them too (PROTO 33).
- Level editor 0.3.0, which the launcher now asks for: 3 x 3 pads, the black crates and the switches that drop them shown on
  the map, a copy that turns before you paste it, lava, ice and mud to paint, areas that hurt, heal or freeze drawn in
  Ground, and special events made a step at a time.

### Changed
- Online: everyone needs this version, older ones cannot join it (PROTO 33). The matchmaking server stays as it is.

### Fixed
- Custom levels with items at the start of their own: a black crate that a rule of the battle drops gives the toy it should
  again. On Sphinx Jinx it gave a small tank instead of the Plane (PROTO 33).

## 0.16.0 - 2026-12-23

### Added
- Custom levels: up to 6 bases, played by up to 6 teams, on one PC and online, in every battle type. Levels made from the
  two-team maps can have more than 2 teams too.
- Offline Battle: up to 6 teams on such a level, 1 to 4 players and computer teams.
- Online: the host picks the computer teams in the room, beside any number of players.
- Launcher, Maps: *Create with AI* opens the Level Editor where you say in words what map you want.
- Level editor 0.2.0, which the launcher now asks for: a rebuilt page with each thing's settings beside it, maps for up to 6
  teams, every vehicle and weapon to place, and maps made with AI (your own Claude API key or your AI app) or at random.
- Mouse: a double click of the right button breaks the crate in front of your buddy, also while he walks.
- Mouse aim, off by default: your buddy looks and fires where the mouse points, whatever way he walks (PROTO 32). *Aim
  assist* off: he looks for no target and fires straight. *Move towards aim* on: up walks to the pointer, left and right are side steps. All
  three are in the battle's menu and in the launcher's Settings, Controls tab.
- Custom levels: any vehicle can wait on the map from the start (Microlite, Golf Cart, Bus...), and the items that lie there
  in Bomb Ball can be any weapon, vehicle or power-up, whatever the crates build (PROTO 32).
- Launcher: *Map's default* in the battle's Toys, chosen from the start: a custom level's own toys, or those of the world the
  map is from. Any other choice now counts on a custom level with toys of its own too (PROTO 32).

### Changed
- A map has room for as many teams as it has bases, and the game adds none any more: the game's own maps are for 4 players
  at most online too (Battle Hill for 2), and 5 or 6 play on custom levels with a base for everyone.
- Online: everyone needs this version, older ones cannot join it (PROTO 32).
- European disc: the battle's menu is in the disc's language, Italian and Spanish too.
- Modern keys: breaking a crate is on Left Shift and the mouse's back button, lock on is on E and the right button, orders
  are on R and the forward button. Build and binoculars keep B and V. Settings with the old Modern keys get the new ones
  once; keys you changed, and the Classic ones, stay as they are.
- Online: every open room says which version and which disc its host has. The rooms you can't join are in the list too, with
  what to fix: who has to update, or which disc it takes. A room code, Quick Match and an address say the same. The list needs
  the matchmaking server of this version; with an older one it is as before.
- Mouse: pressing the wheel switches buddy as turning it does, and the notches it turns while it is pressed no longer count.
- Custom levels with crate zones of their own: crates fall as often as set. One that finds no room waits instead of being
  lost, blue ones go first when the map is full, and a stop time no longer limits how many fall before it. Online play
  needs this version on every side (PROTO 32).

### Fixed
- Custom levels: a turret that fires by itself next to player 1's base defends it, as beside any other base; it was another
  team's and fired at player 1. The team picked for a turret in the Level Editor, which did nothing, now counts: it is the
  one that starts at that base. The allies' buddies are spared too (PROTO 32).
- The MENU button and the build boxes go away when the battle ends (YOU WIN, YOU LOSE, time up) and take no more clicks; they
  are back in the next battle. Where the game asks for CROSS to go on, a click does it too.
- The ring on the enemy you lock on to stays on that enemy, wherever it is in the picture, in widescreen and with any HUD
  size and style (USA disc and the English, Spanish and Italian European disc).
- Widescreen: the words of an award at the end of a battle (CRATE HOG!) are no longer pulled apart.

## 0.15.0 - 2026-12-22

### Added
- Custom levels: the maker can fix where each team starts, so player 1 and the allies get their own base (PROTO 31).
- Custom levels: a tank placed on the map can be the one the battle's toys build, whatever toys are picked.
- Custom levels: their own timed power-ups work in the battle (what drops, when and how often).
- Level editor 0.1.7, which the launcher now asks for: teams and alliances, goals and rules in words, crate zones, power-ups,
  crate recipes with pictures, and pads that always keep their picture.

### Changed
- Launcher: Offline Battle, a page of its own right under Online, takes the place of Battle vs computer: 1 to 4 players on
  one PC with the screen split, computer teams or both. Player 1 can use the keyboard, the others their controllers.
- The game's main menu has no MULTI and no ONLINE any more: battles on one PC and online play start from the launcher.
- Online: everyone needs this version, older ones cannot join it.

## 0.14.1 - 2026-12-22

### Added
- One file to download and open on each system: a Windows program, a Mac app (no Terminal window) and a Linux AppImage. They
  put the game in the player's data folder, where the updates change it. The archives stay, for the updates.

### Changed
- Launcher: opened a second time on Linux and macOS, the window already open comes to the front, as on Windows.

## 0.14.0 - 2026-12-22

### Added
- Launcher: a link to the official Discord server (support, bug reports, news) in the menu.
- Launcher: a guided first start: choose your disc and the launcher makes the game from it, with everything it needs included.
- Packages hold no game code: `engine` builds, `tools/package_maker.sh`, `tools/package_win.sh` (docs/BUILDING.md).

### Changed
- Launcher: a .bin can be chosen instead of its .cue, and a lost .cue is made again for a disc in one .bin.
- Linux and macOS packages are .tar.xz; the Linux kit that built the game from source is gone.
- Launcher: it opens on Online; Maps and Editor are one page, and Play and the battle vs computer are in Story Mode.
- Launcher: the bottom bar is for the disc alone. A .tbmap or .cue can be dragged onto the window on Windows too.
- The project is now Team Buddies Online: the launcher gets its updates from github.com/mattiadelfranco/team-buddies-online.
- Online: the default match server is server.tbonline.it. Settings that held the original project's change to it once.
- Online: the server's input referee is turned on once for everyone; the host can still turn it off.
- server/install.sh sets up your own match server on a Linux machine.

### Fixed
- Windows launcher: the maps' pictures show again (Maps page, map picker).
- Level editor: its page no longer opens black on Windows (the launcher runs level editor v0.1.6 or newer).
- Launcher: a new room says when the match server gave it no code, instead of waiting for players who can't come.
- Launcher: map names and pings are no longer cut in the room; new maps get names of their own and show their battle type.

## 0.13.0 - 2026-12-14

### Added
- Online: the launcher says when players are waiting on another version or disc, so Quick Match can't find them.

### Changed
- Editor page: runs level editor v0.1.5 or newer, opened with a key good once (no token in the address).
- Maps folder: one copy of a host's level an id; a package whose id another one has shows as left out.
- Custom levels are listed in the order of their file names on every system (Windows too).

### Fixed
- Editor page: on Linux and Mac the file with the page's keys is readable by you alone from the start.
- Custom levels: the crate zones' copy of LEVELS.BIN is checked for room before it is made.

## 0.12.0 - 2026-12-11

### Added
- Modern HUD (optional): health above ammo bottom left and the timer on top, crisp pixel art; the launcher asks once.
- HUD size setting: the battle HUD shrinks towards its corners.
- Pixel font for the game's letters (optional, Pixel Operator, CC0).
- Online page in the launcher: open rooms, Quick Match, room codes and the waiting room, where the host picks the battle.
- One launcher for the USA and the European disc; the European language is picked in the launcher.
- Online nicknames, shown with each player's ping.
- Online: a player list in battle (modern HUD) with every player's team colour, nickname and ping.
- Online: the host picks the radar (map and bases, everything, or off) and whether the others' health shows.
- Custom levels: .tbmap files in the maps folder are more maps in BATTLE SELECT (docs/CUSTOM_LEVELS.md).
- 16 MB of emulated RAM, for bigger levels.
- Maps page in the launcher: add, remove and list custom levels.
- Online on custom levels: the host sends its level to players who lack it.
- Texture packs: PNGs drawn in place of the game's textures, from textures/ or a .tbmap (hardware renderer).
- Levels can place up to 24 humans and mechs and 64 units.
- Quick battle against the computer, started from the launcher.
- Solo room against the computer, and a map picker with a picture of every map.
- Custom levels, format 2: their own battles, rules, unit stats, crates, music and loading picture.
- Map covers in the launcher.
- Online: after a battle the launcher shows the room again, and the host starts the next battle from there.
- Online: the other players see the host's battle as it is picked (PROTO 25).
- Editor page in the launcher: downloads the signed level editor, runs it in the browser, Edit on custom levels.
- Online on the European disc: each player sees the game's text in their own language (pixel font).
- Online: chat in the waiting room and in battle (PROTO 26).
- New battle menu (START or MENU), usable with the mouse; online it holds this PC's music and effects volume.
- Custom levels: their own battle music (music.mp3 in the .tbmap, decoded with dr_mp3).
- tools/build_clangcl.sh builds the Windows programs on Linux (clang-cl, xwin), for testing; releases stay MSVC.
- Linux: tools/package_linux_kit.sh makes a package with no game in it; drag your .cue onto its launcher to build the game from your disc (docs/BUILDING.md).
- Online: each player's nickname over the buddy they steer.
- Modern HUD: build boxes at the top right pick what your team builds and turn free build on or off.
- Custom levels: their own crate zone settings (PROTO 28).

### Changed
- A new install opens in 16:9 with a 1600 × 900 window; existing settings stay as they are.
- The game opens straight at the main menu, without the logos and intro movies.
- Online: the disc's levels are part of the disc check, so edited discs don't meet the original.
- Loads are quicker: the drive reads the game's data 8 times as fast (PROTO 24).
- build.bat also builds the European disc's game (TeamBuddiesEU).
- Online: the host can turn the server's input referee off (online_referee); it stays on by default.
- Online: START pauses only your own screen; the battle goes on for the others (PROTO 27).
- Keyboard and mouse: Modern controls (WASD + mouse) by default; Classic preset in the launcher.
- Editor page: a new map from a game map or an empty one, progress with Cancel, Edit on each custom map.
- Modern HUD: the game's HUD is switched off in the routines that draw it; pods redrawn crisp.
- Build boxes set the item directly (PROTO 29).
- Online: when the host leaves during a battle, the others finish the battle instead of losing it at once.
- Online: when one game of three or more goes out of step, only that one drops out; the others play on.

### Fixed
- The R1 target ring stays on its unit with a HUD size below 100%.
- Modern HUD: no more one-frame jumps of the HUD to its 4:3 places.
- Windows: clicks in a window on top of the game no longer reach the game (they could open the battle menu).
- Launcher: the mouse's side-button line on Play and the referee hint in the waiting room are no longer cut off.
- Online: players far from the match server (ping over ~185 ms) are no longer dropped ~20 s into a battle.

## 0.11.0 - 2026-12-08

### Added
- European disc (SCES-02986) support, experimental: build it from source, the downloads stay USA-only. Thanks Mattia!
- The other European disc (SCES-01923, English/French/German), experimental, also built from source.

### Fixed
- Saving no longer stutters the game, and a save finished right before quitting is kept.
- Reverb no longer reads the wrong spot in sound memory with some room sizes.

## 0.10.0 - 2026-12-07

### Added
- Computer teams online.

### Changed
- Update pop-up shows the patch notes for every version since yours.
- Less slowdown: the emulated CPU is twice as fast by default.
- Online: no more tiny skip every 10 seconds.
- Online: smoother on a jittery connection.
- Online: fewer skipped frames with frame_rate monitor.
- Online: the radar only shows your own base.
- Online: the 3+ player HUD looks like the 2-player one.
- Online: no more stuck "--" ping for players on an older version.

### Fixed
- Settings files with a byte order mark keep their first line.
- Saves survive locked files, crashes and power cuts.
- Unplugging a controller no longer swaps the other players' characters.
- Online: a PC that's slow to start a match doesn't drop out anymore.
- Online: the game tells you saves aren't kept once a session ends.
- Online: room codes are quicker to enter with a pad, and Ctrl+V pastes.
- Online: slow connections don't get flooded with memory card requests.
- Online: dropped players are told why, and an expired room says so.
- UPnP port entries run out by themselves if the game crashes.
- Windows: sharp on scaled screens.
- Windows: game folders with non-Latin letters work.
- Windows: V-Sync keeps the monitor's exact pace, no doubled frames.
- Windows: a driver reset while resizing shows a message instead of crashing.
- Windows: online ping is measured to the millisecond.
- Windows: updates survive a power cut.

## 0.9.0 - 2026-12-05

### Added
- Room list online: browse open public rooms and hop in.
- Quick chat online: GG, WAIT, GO, THANKS (L1/R1/L2/R2, or Shift+F1 to F4).
- Series score after each online Death Match.
- Everyone's ping in the top-right corner online.
- New frame_rate_low_latency option for in-between frames.

### Changed
- One laggy player no longer freezes the whole room.
- Everyone online needs 0.9.0, it can't play with 0.8.1 or older.
- Round radar map for 3+ players online.
- HOST GAME is now CREATE ROOM, public or private.
- Battle Hill bases sit further apart with 3+ players online.
- Smaller FPS counter.
- Less input lag on Windows, plays nicer with VRR screens.
- Sound sits closer to the picture.
- Uses less graphics memory.
- No size limit on the AI picture cache anymore.
- Online guide in PLAYING.md is up to date again.

### Fixed
- No more dark dots around see-through sprites with texture filtering on.
- Menu cursor doesn't slide across rows at high frame rates anymore.

## 0.8.1 - 2026-12-03

### Added
- New map: The Great Flood (2 to 6 players). Everyone needs this update to play together.
- The AI texture filter keeps its pictures on disk, so they show at once the next time you play.
- A "Clear cache" button for those pictures in the launcher's Graphics tab.
- The AI texture filter now works in battles too: units, crates and the ground.

### Changed
- Revamped launcher.
- Smooth sound is now on for everyone.

## 0.8.0 - 2026-12-01

### Added
- New "Recommended" button in the launcher's Graphics tab.
- New "AI" texture filter next to xBR.
- Sharper movies.
- No more wobbly 3D models.

### Changed
- Smoother on Mac and Linux with V-Sync on.
- The xBR filter is lighter on your PC.
- Sharper park map titles with HD text.

### Fixed
- Memory no longer keeps growing while the game is minimised on Mac and Linux.
- Menus, loading screens and movies are no longer stretched in widescreen.

## 0.7.0 - 2026-11-30

### Added
- Four Fords has a new layout: ponds around two of the fords, crates that drop on the fords, more pines on
  the hill in the middle, and tunnels in the corners that take you to the opposite corner. Everyone needs
  this update to play together.
- Smooth sound: a new launcher setting that makes the game's sound a little softer. Off at first.

### Changed
- The game starts faster on Windows.
- Smoother edges and less flicker when the game is drawn much sharper than your screen.
- Battles take a little less work from the graphics card.
- Online play connects players straight to each other more often, so fewer battles go through the
  server. You can still play with friends on the older version.
- The game can now open its online port on more kinds of home routers, on Windows, Linux and macOS.
  It closes the port again when you leave.

### Fixed
- Fixed fast loading when you play alone against the computer.

## 0.6.1 - 2026-11-29

### Added
- Battle Hill can now be played online with 3 or 4 players in Death Match. Everyone needs this update to
  play together.
- When the game is slow online, the log file can now show whether the internet or the computer is the cause.

### Fixed
- Four Fords now has its own loading screen instead of showing Quarrelsome Quarry's.

## 0.6.0 - 2026-11-29

### Added
- Analog stick: buddies walk in any direction with a controller's left stick, not only in 8. Switch it off
  in the launcher (Controls) to play as before. Online the host's choice counts for everyone (protocol 11).
- Custom buttons: a Buttons tab in the launcher's Settings puts any key (up to two) and any controller button
  on each PlayStation button, with Reset tab for the defaults; the game's button prompts show the keys chosen.
  Also in teambuddies.ini (key_*, pad_*; fast-forward there too). Input stays on your PC: online needs no update.
- Capture with 5 or 6 players online, with two neutral teams instead of four; players 5 and 6 can get
  awards on the results screen too (protocol 11).
- Battle Hill in Death Match with 5 or 6 players online (before: 2 players only), with four more bases around
  the middle of the map (protocol 11).
- Four Fords, a new Death Match map at the end of Battle Select's list: four islands with two streams crossing
  at a hill, built when the game starts from your disc's own art. 2-4 players offline, 2-6 online (5 and 6
  get two more bases in the north-west and south-east corners) (protocol 11).
- Online party: in Battle Select and Team Select, triangle opens a menu where a player can leave the party,
  and player 1 can disband it for everyone. Everyone else plays on; whoever leaves goes back to the online menu.
- Update pop-up: when the launcher finds a new version as it opens, it asks once and shows what's new in it.
  Update now, Later (asks again next time) or Skip this version (no pop-up until a newer one comes out; the
  side bar still offers it). Esc is Later; keys and controller work too.

### Changed
- Less CPU use while the game waits for the next frame (Windows: a high-resolution timer), with the same
  frame timing.
- Online: the radar map is shown again, without the other players' buddies: the map, the bases and your own
  team. With 3 or more players it sits in the top left corner and turns red while your base is under attack,
  as the 2-player radar does.
- Online Team Select: the HOST / READY / LEFT tags sit a little further right, clear of the player names.

## 0.5.0 - 2026-11-28

### Added
- Online: up to 6 players in one battle, by room code or Quick Match (Capture stays at 4). Players 5 and 6 have
  their own colours, and every map gets two more full bases for them, each with its house and flag.
  With 5 or 6 players every team can have up to 4 buddies, as with four players.
- Online, 5 or 6 players: on Chocks Wahay! the band of high cliffs along the edge of the map is now level
  ground, so the four islands reach the edge. The rims between the islands and the middle stay as they were.
- Online, 5 or 6 players: on the Bomb-Ball and Domination maps (Flog Raw, Slippery Pop Shot, Virtual Brutality,
  A Nile-ation) the bases of players 5 and 6, with their houses and flags, are now in chosen places.
- Online, 5 or 6 players: new versions of six Death Match maps (Quarrelsome Quarry to Temple Tantrum), with
  reshaped ground, repainted ground and water, moved bases, houses and flags, and new crate drop zones.
  Space City and every other mode stay as they were. Online games need both copies updated (protocol 10).
- Faster loading: loading screens now go by in about a second instead of up to 12 seconds.
  It works online too: there the load takes as long as the slowest player's PC needs.
  You can switch it off with `fast_loading = false` in the settings file.

### Changed
- Online: every battle now starts with the teams' bases shuffled.
- Online: in a game made with a room code or Quick Match, two players whose connection to each other breaks now
  both stay in the match: the host passes their moves on. In a game joined by address one of them still leaves.
- Online: when the game waits over a second for a player, the screen now says who it waits for and about how
  many seconds are left before the game goes on without them, instead of showing a still picture.
- Online: every map, battle type, battle toy and option is open to pick, whatever your story progress. Your save is not changed, and offline play still follows your story.
- The launcher now looks for updates at the project's new GitHub address (the project account was renamed).
- Online, 5 or 6 players: Bomb-Ball no longer slows down in its busiest moments; the game now gets more CPU time
  in these battles, whatever the CPU speed setting.
- Online: everyone needs this version to play together. An older version cannot join a newer one.
- Online: when HOST GAME cannot get a room code (for example when the matchmaking server is down), the waiting room now says why.
- Online: TEAM SELECT no longer shows strength stars, since every team always plays at full strength. With 5 or 6
  players the screen shows all six players side by side.
- Building from source: `build.bat`, `build.sh` and `build_mac.sh` use `misses.txt` only when you add `misses`, so
  every platform builds the same game, which online play needs.

### Fixed
- Online: some matches (seen in Bomb-Ball) could stop partway with "the games diverged".
- Online: battles with 4 players no longer run in slow motion.
- Online: if the host leaves in the middle of a battle, you keep your own team and camera until that battle is over.
- Online: with 2 players, small arrows could still show where the other player was, next to the hidden radar map.
- Online: joining a room or a Quick Match could fail right away with "No answer from the host".
- Online: while the game waits for a player whose connection dropped, the log file no longer says the game froze.
- Online: when one player lost the connection to several others, a second player could be dropped from the match too.
  Now only that one player drops out.
- Online, 5 or 6 players: in the second and later battles of a session, players 5 and 6 kept the end-of-battle
  camera (black bars at the top and bottom, most of the on-screen info gone) for the whole battle.
- Linux, Mac: when the game freezes, the details it writes to the log file are no longer partly lost.
- Launcher (Mac): the card shown after an update said a few random characters instead of "Restarting…".
- Launcher: a quick tap on a settings menu could pick an option by itself instead of opening the menu.
- Launcher: the game can no longer be started while an update is being installed, and closing the launcher at that moment no longer leaves files missing. If an update was cut off, the launcher repairs it the next time it starts.
- Launcher: after an update that was cut off (power loss, for example), the launcher and the game still start. Only on Windows with the game on a FAT or exFAT disk there is a very small chance they don't: then unpack the new version over the game folder.
- Launcher (Windows): updates also work when the game's files are marked read-only.
- Launcher (Mac): updating now works when the game is on an exFAT or FAT disk.
- Launcher: after "disc image not found", putting the missing file back is now noticed right away.
- Launcher (Linux, Mac): scrolling with the mouse wheel or trackpad went the wrong way with "natural scrolling" on.
- Launcher (Mac): the Display page now names the right key for fullscreen (Option+Return).
- A wrong disc image given to the game directly is no longer saved as your disc.
- Linux, Mac: the game now remembers fullscreen when you switch it with the window's own button or shortcut.
- Linux, Mac: the game no longer keeps drawing while its window is minimised.
- Linux, Mac: with two or more controllers, unplugging one could mix up the buttons and rumble of the others.
- Mac: busy battles could stay in slow motion, at about 45 frames per second.
- Mac: the online message boxes now come to the front, and names with quotes in them show correctly.
- Online: hosting a second game without restarting could show the router setup result of the first one.
- Online: if a player joined or left just as the host pressed Start, the match could begin with players who could not
  reach each other.
- Online: when only the connection between two players breaks, one of them now leaves the match instead of both.
- Online: a damaged or repeated start message can no longer crash the game.
- Online: a very large input delay could freeze the game. It now stops at 15 frames.
- Online: with 5 or 6 players, a Death Match with GHOSTS on could break the game.
- Online: your GHOSTS pick on BATTLE SELECT was lost after TEAM SELECT.

## 0.4.0 - 2026-11-23

### Added
- Online play for up to 4 players, each on their own PC with the whole screen. Press ONLINE on the main menu:
  QUICK MATCH puts you in a game with other players, and HOST GAME gives you a short room code that your
  friends type into JOIN GAME. No router setup or IP addresses needed.
- A waiting room inside the game shows who has joined, how good their connection is and who is ready. The host
  then picks the battle, every player picks a colour, and the host starts. Every team gets five stars.
- A first Mac version for Apple Silicon Macs (M1 or later), with the same sharp graphics and the same launcher,
  and online play with Windows PCs. Still experimental.
- Linux now has the launcher too: choose your disc, change settings, read the patch notes and press Play. It
  also keeps the game up to date for you.

### Changed
- Online: if a player leaves or loses the connection, the others keep playing and a short message says who
  left. If the host leaves, the game ends for everyone. Everyone needs this version to play together.
- Online: smoother games, with fewer short pauses.
- Online: the radar map is hidden, so nobody can see where the other players are.
- The main menu no longer starts a demo battle when you leave it alone. It waits for you.

### Fixed
- At high frame rates, a buddy turning round quickly no longer breaks up into black spikes, and thin bright
  lines no longer flicker across water.
- Widescreen: the ground and scenery at the left and right edges of the screen no longer go missing.
- Linux: the game window shows the Team Buddies icon instead of a blank one.

## 0.3.0 - 2026-11-02

From this version on, the Windows launcher updates itself. Coming from 0.1.0 or 0.2.0, unzip this one over
your old folder once; your settings and saves stay.

### Added
- FPS counter: press Shift+F10 in game (or turn it on in the launcher under Settings > Display) to see your
  frame rate in the top-left corner.
- The Windows launcher now updates itself. When a new version is out, click "Update now" and it downloads and
  installs it for you; your settings and saves stay as they are. You can turn the check off in Settings > Game.
- Pick your screen resolution for Fullscreen in the launcher (Settings > Display).
- Resolution can now match your screen: pick the first choice under Settings > Graphics > Resolution and the
  game draws the picture just sharp enough to fill your screen (or your window, even when you resize it).
- Volume now goes up to 200% for when the game is too quiet.
- Discord status: your Discord profile shows you're playing Team Buddies and whether you're in the menus or in
  a battle. You can turn it off in Settings > Game.

### Fixed
- The buddies' feet no longer flicker or break apart while walking at higher frame rates.
- The launcher's Wide and Stretch buttons (Settings > Display > Aspect) were mixed up; each now picks what it says.

## 0.2.0 - 2026-10-31

The Linux version is new and **experimental**: it has been tested under WSL (Mesa's llvmpipe) and, as the
same code, on Windows' Vulkan driver, but not yet on Linux hardware; reports with `teambuddies.log` are
welcome. The Windows version plays exactly as 0.1.0.

### Added
- Linux version (x86-64, glibc 2.35+): an SDL3 platform layer (window, fullscreen, sound, keyboard,
  controllers, disc file dialog, crash and hang stacks in the log) in `runtime/sdl/`, built with `build.sh`
  (GCC or Clang). The C++ runtime is linked in and `libSDL3.so.0` is found next to the game.
- Vulkan hardware renderer through SDL GPU: the Direct3D 11 renderer's features (1x–8x, FXAA/MSAA/SSAA,
  xBR, HD text, in-between frames, resolution changes while playing) with the same shaders as SPIR-V. A
  presenter does the aspect, smooth output and vsync (mailbox when vsync is off); without Vulkan the
  software renderer is used and its frames still go through the GPU when one is there. Tested with Mesa's
  llvmpipe on Linux and on an NVIDIA GPU (`build.bat sdl`): the same RAM fingerprints as Direct3D 11, and
  screenshots that differ only in sub-pixel rounding, MSAA edge blending and the HD letters' mip filtering.
- Online play on Linux: `netplay.cpp` runs on POSIX sockets; the router port forward is a small UPnP IGD
  client (SSDP discovery, SOAP `AddPortMapping`, lease fallback for IGD 2, removal at the end, timeouts and
  size limits on every step); F9 asks Host / Join with message boxes and the address with `zenity` or
  `kdialog`, then restarts the game into the session; Esc gives up while connecting.
- Keyboard and Xbox button prompts on Linux, drawn without GDI+: the same shapes and a small bold stroke
  alphabet sized to Arial Black's letters.
- `tools/package_linux.sh <version> <source url>`: `dist/TeamBuddies-<version>-linux-x86_64.tar.gz` from an
  explicit file list, its line added to `dist/SHA256SUMS.txt` (which `package_release.ps1` now also keeps
  instead of overwriting).
- `runtime/shaders/gpu.hlsl` and `present.hlsl` are the one source of both renderers'
  shaders; `tools/build_shaders.py` writes the HLSL includes for Direct3D 11 and the SPIR-V (DXC, HLSL 2018
  rules as FXC uses), with each shader's texture and constant slots read from the SPIR-V and checked.
- `build.bat sdl`: `build\TeamBuddiesSDL.exe`, a Windows test build of the Linux code paths (not shipped).
- Test hooks: `TB_RAM_TRACE=from:to` logs the cycle count and a RAM fingerprint at every vblank in that
  range; `TB_UPNP_LOCATION=<url>` skips the UPnP discovery (a stand-in gateway); `TB_ICON_DUMP=<file.png>`
  saves the button prompt atlas.

### Changed
- The hardware renderer's batching, CPU copy of VRAM, dirty tiles and HD letter atlas moved to `gpu_hw.h`,
  shared by the Direct3D 11 and Vulkan backends; the Win32 parts of the platform code are in `platform.cpp`,
  the rest in `platform_common.cpp`; file operations in `files.h`. The Windows build gives the same RAM
  fingerprints and screenshots as 0.1.0 (default, MSAA, SSAA and FXAA settings checked; FXC compiles the
  moved shaders to identical bytecode).

### Fixed
- Direct3D 11: a batch of more than 131,072 vertices was cut mid-triangle; draws now take whole triangles.

## 0.1.0 - 2026-10-30

First public release. It contains no game data: you need your own USA disc (SLUS-00869). Everything below is
in it; *Changed* and *Fixed* record the development before it.

### Added
- Static recompiler for the main executable and all code overlays (SYS, ENG, GAME, MNU, ROT, MPLR, TUTO).
- Native runtime: HLE kernel (events, interrupt chains, memory card files), GTE, GPU, MDEC, SPU
  (ADPCM, ADSR, reverb), CD-ROM (CUE/BIN, XA-ADPCM, CD-DA), DMA, timers.
- Direct3D 11 renderer with 1x–8x internal resolution, widescreen hack, true color, texture
  filtering; software renderer fallback.
- Win32 window, XAudio2 audio, keyboard input, `teambuddies.ini` settings, hotkeys, screenshots.
- Crash handler: unhandled exceptions write a symbolized stack to `teambuddies.log` and show a message.
- Watchdog: a 3 s stall writes the main thread's stack to the log.
- `log_level` 2: per-second status (speed, audio levels, interrupt state) and a console window.
  Default builds are windowed-only (no console); the log file is capped at 32 MB.
- Ready for a public repository and release: `LICENSE` (GPL-3.0-or-later), `licenses/` (SDL3 zlib, Hyllian's
  xBR-lv2 MIT), `.gitignore` (no build output, recompiled code, disc files or images, local tooling) and
  `.gitattributes`. `tools\package_release.ps1 -Version x.y.z -SourceUrl <repo>` builds the portable
  `dist\TeamBuddies-x.y.z-win.zip` from an explicit file list (launcher, game, `SDL3.dll`, `README.txt` with a
  quick start and the legal notice, `PLAYING.md`, `CHANGELOG.md`, licences) plus `SHA256SUMS.txt`; it refuses
  a build older than its sources. Tested by unzipping it alone and running the game from there. The
  executables name only their `.pdb` file (`/PDBALTPATH`), not the folder they were built in.
  `extra_seeds.txt` holds the two functions found at run time (`build\misses.txt`), so a fresh checkout
  recompiles the same code.
- `frame_rate = 60` (F10, launcher Graphics tab): gameplay, which the game itself runs at 30 fps with one fixed
  logic step per frame, is shown at 60 fps by drawing an in-between frame on every other vblank. Each frame's
  primitives are recorded between buffer flips and matched to the previous frame's: unique ones first (which
  also give the local motion), then equal ones in the order the game built its packets, then the nearest fit;
  untextured faces must keep their shape and shading, and leftovers move with their neighbours so objects stay
  whole. Matched primitives are redrawn halfway, at sub-pixel positions, into a separate target. Presentation
  only: RAM fingerprints are identical with it on or off (safe online). Costs one vblank (16.7 ms) of delay;
  hardware renderer only; 8x at 1080p still runs at 170+ fps unthrottled. Fast-moving small parts (feet) can
  show small slivers on in-between frames.
- Unlocked frame rate: `frame_rate = 120`, `144`, `165`, `240` (any 60–500) or `monitor`; the launcher's
  Frame rate menu lists them with the monitor's refresh rate. After each vblank the emulator waits, and
  in that time as many pictures are shown as the cap allows, each blended for the moment it reaches the
  screen. Without V-Sync presents are spaced in time across vblanks, so rates that don't divide 60 average out;
  with V-Sync the monitor paces them, at most its refresh rate. With V-Sync the picture runs one refresh later
  and the frame before the previous one is kept, so a picture shown just after a vblank still has frames on
  both sides. Measured in real time on a 144 Hz laptop (GTX 1650): `monitor` + V-Sync 143–145 pictures/s,
  1383 of 1440 exactly one refresh apart; 120 + V-Sync 120; 144 and 240 without V-Sync 144 and 240. The game
  keeps its speed (59.8–60 vblanks/s) and RAM fingerprints match the original frame rate exactly.
  Hairline seams in the game's own models (dots at 4x even without it) can show as a faint line on some
  in-between pictures.
- Swap chain has three buffers: with one picture waiting for the next refresh the GPU no longer stalls the
  emulator's own drawing.
- Anti-aliasing (`anti_aliasing`, F1, launcher Graphics tab): FXAA over the picture at the internal
  resolution; MSAA 2x/4x/8x renders the upscaled VRAM multisampled (polygon edges, HUD and text stay sharp);
  SSAA 2x/4x/8x shades every sample, so textures and see-through edges are smoothed too. The multisampled VRAM
  is averaged per 32x32 tile into the copy that textures, readbacks and the screen use; VRAM copies into it
  are drawn, and in-between frames copy and resolve it sample by sample. Texture coordinates are taken at the
  covered samples' centroid, which also removes the specks the original shows along some polygon seams.
  Samples are capped so the VRAM stays within 512 MB (8x resolution: 4) and drop on GPUs that offer fewer.
  RAM fingerprints are identical in every mode. Borderless 1080p, `monitor` + V-Sync on a GTX 1650 laptop:
  4x resolution 141–144 pictures/s without AA, 139–143 with MSAA 4x, 118–123 with SSAA 8x; 8x resolution with
  MSAA 123–128; the game keeps 60 vblanks/s in all of them.
- Texture filtering `xbr` (`texture_filtering = off | bilinear | xbr`, F7 cycles, launcher Graphics tab;
  `true`/`false` from older ini files still read): Hyllian's xBR-lv2 at any magnification redraws textures,
  sprites and letters with smooth, hard edges instead of blocks or blur. Each primitive carries the box of
  texels it uses, so neither filter reads past it (no bleeding from the next letter or picture in a page).
  Texels whose side neighbours all match are returned as they are after 5 reads instead of 21: same picture,
  1.5x faster. GTX 1650 laptop, 1080p, MSAA 4x, 240 fps cap: 190–197 pictures/s at 4x resolution, ~80 at 6x;
  8x is more than that GPU can draw (the game slows down).
- HD text (`hd_text`, on by default; launcher Graphics tab, which now packs seven rows): the game's letters and
  the battle HUD's numbers (countdown, ammo, health) are redrawn from smooth reconstructions at 12x instead of
  upscaled blocks, blur or xBR stairs. Six fonts (menu and briefing text 8, 12 and 16 texels high, the park
  map's outlined labels, the HUD's 18- and 10-texel digits) are recognised per sprite by a hash of their palette
  indices (`runtime/glyph_hashes.inc`, hashes only), wherever they sit in VRAM and in any palette that shades
  between two colours; other letters, such as the park map's red-to-yellow titles, keep the texture filter. The
  GPU reconstructs a letter the first time it is drawn (no CPU cost or stutter): coverage from the palette's
  brightness, Catmull-Rom interpolation, the letter's edge at half coverage and an even dark rim; outlined
  letters and digits get their outline as the smooth letter grown by a disc of the original width (1 or 2
  texels), counters still see-through. Cells go into a 4096x4096 atlas with mip levels (43 MB). The original
  palette and vertex colour still colour it, so fades and tints work. In-between frames draw the same letters;
  RAM fingerprints are identical with it on or off (menus to battle).
- An internal resolution above the window's is averaged down (area filter) instead of sampled, so it works
  as supersampling; previously every 2nd or 3rd pixel was skipped. V-Sync moved to the launcher's Display tab.
- `TeamBuddiesLauncher.exe`: Material 3 launcher (Direct2D/DirectWrite, no new dependencies) with Play,
  Settings (Graphics, Display, Game, Controls tabs, reset per tab) and Patch notes (this file, embedded).
  The Play page shows the disc (checked for SLUS-00869), connected controllers and saves (opens the
  savedata folder), plus the keyboard and in-game keys. Settings are written atomically as they change;
  the launcher hides while the game runs and returns, re-reading the ini, when it exits.
- Display modes: window, borderless, exclusive fullscreen (`display`; the old `fullscreen` key is still read).
- Aspect `wide` (fills the window's shape; the widescreen hack follows it, offline) and `pixels`
  (whole-number scaling); F6 cycles all five.
- `skip_intro`: Start is tapped through the logos, intro movies and title, so the game opens at the main menu.
- `vibration` switch for controller rumble.
- Saves as files: `savedata\SLUS-00869\<save name>.bin` holds each save's raw blocks (card 2 in `card2\`).
  The game sees a memory card assembled from them; changed saves are written back half a second after the
  game stops writing and at exit, the previous version kept in `backup\`. Old `.mcd` cards are split up on
  first start and kept as `.mcd.migrated`; one that cannot be read is used as before.
- App icon (a crate) for the game and the launcher; `tools\make_icon.ps1` draws it.
- More test-only switches for unattended runs: `TB_TURBO=n` fast-forwards to vblank n and then runs in real
  time, `TB_SHOT_VBLANK` captures consecutive presents (in-between frames too), `TB_PACE_LOG` logs present
  timing. Scripted input replaces a plugged-in controller instead of adding to it (stick drift made runs
  differ). `TB_HIDDEN` runs without a window, console, sound or error boxes at low CPU/GPU priority, so tests
  don't disturb someone using the PC; `TB_KEYS="6400=F1"` presses hotkeys at given frames. `TB_RAM_DUMP` writes
  main RAM and raw VRAM at a vblank; `tools/glyph_hashes.py` builds the HD text catalogue from four such dumps.
  `TB_GPU_TRACE` logs call stacks at buffer flips and vblanks; `TB_POKE8` forces a RAM byte (used to measure
  frame pacing: gameplay is a fixed 30 Hz step).
- Online play for two players (experimental, work in progress): delay-based lockstep over UDP, peer to peer (`--host` / `--join`, or the
  F9 dialog that restarts the game connected). Handshake checks protocol, build and disc; the host's
  settings that change emulation and its memory cards are sent to the client (used in memory only);
  input delay from the measured ping; redundant input packets tolerate loss; RAM fingerprint every
  120 frames detects desyncs; UPnP port forward on the host; status popup with Cancel while connecting;
  a dropped peer ends the session and the game continues offline. Tested with two local instances:
  identical RAM and pixel-identical frames through a 2-player split-screen match, also with 20% loss.
- Emulation determinism verified: identical RAM fingerprints across runs at different resolutions.
- Button prompts follow the input device: menus show PlayStation, Xbox (A/B/X/Y, Menu) or keyboard
  (Z/X/A/S, Enter) glyphs for the device used last; `button_icons` in the ini can pin one style.
  The game's icons are recognised by a hash of their texels and redrawn from a high-resolution glyph
  atlas (GDI+ at startup, mip-mapped), so they stay sharp at every internal resolution.
- `teambuddies.ini`: `button_icons`, `online_address`, `online_port`.
- Controllers through SDL3 3.4: DualShock 4, DualSense, Switch Pro and others besides Xbox pads,
  with hot-plugging and rumble. Replaces the XInput-only input.
- Test-only environment variables for unattended runs: `TB_INPUT`, `TB_INPUT2` (scripted pads), `TB_FRAMES`,
  `TB_SHOT_EVERY`, `TB_SHOT_AT`, `TB_SHOT_DIR`, `TB_INI`, `TB_CARD_DIR`, `TB_TURBO`, `TB_WATCH`, `TB_LOG`,
  `TB_NET_LOSS`, `TB_NET_DESYNC`, `TB_VRAM_DUMP`, `TB_GPU_TRACE` (also logs untextured primitives, fills, VRAM
  copies/transfers, display start and mask state).

### Changed
- `README.md` is a short front page (download, features, getting started, legal notice, licence); settings,
  controls and online play moved to `docs/PLAYING.md`, building and tests to `docs/BUILDING.md`, credits to
  `docs/CREDITS.md`.
- `teambuddies.ini` is written to a temp file and swapped in, so it cannot be left half-written.
- Settings code moved to `runtime/settings.cpp`, shared by the game and the launcher; values are clamped on load.
- Saves moved from `memcards\cardN.mcd` to `savedata\SLUS-00869\` (see Added).

### Fixed
- Texture filtering smeared the game's text: its letters and digits are 8x8 sprites, blown up 8x and blended.
  Sprites under 32 texels wide or high are no longer filtered, so text and HUD numbers stay sharp; 3D textures
  and larger 2D art (the main menu's 192x80 pictures) are still smoothed.
- `build.bat` no longer fails after linking when `SDL3.dll` is in use (launcher or game open): it is copied
  only when newer.
- The log no longer calls `OutputDebugString` without a debugger: with another program listening for debug
  output (seen while Valorant ran) every log line could stall the game for seconds.
- Hardware renderer: menus drawn over the previous screen (e.g. OPTIONS over the main menu) and
  missing flat-shaded shapes such as the volume bars. The GPU reset zeroed the draw state, which
  marked every untextured primitive (including the game's full-screen clear) as a button glyph that
  the shader then discarded. Regression from the button-prompt replacement.
- Freeze/garbage after the mission briefing ("GET READY") when entering a level: hand-written
  assembly in the 3D renderer branches into its caller's epilogue and returns two levels at once.
  The recompiler now detects functions that restore `ra` without saving it, flags such non-local
  returns, and every call site unwinds to the matching level (interpreter fallback too).
- Memory card saves not recognised: non-blocking (`0x8000`) card `read`/`write` now return 0 like
  the real kernel; the game looped on the byte count and overwrote the start of the loaded data.
- Audio stopping for good when the output device is unplugged or the default device changes;
  output is reopened automatically (also when no device was present at start).
- Graphics device loss (driver reset) now shows a message instead of a frozen window.
- Hybrid-graphics laptops: the discrete GPU is preferred (DXGI high-performance adapter, Optimus/PowerXpress exports).
- Window minimized: the game no longer runs unthrottled with a frozen message loop.
- Hang after the LOADING screen: CD sector interrupts are now buffered (up to 8 sectors) and CD
  DMA never copies past the data actually waiting in the sector buffer.
- "Insert controller into controller port 1": full DualShock emulation on SIO0 (digital/analog,
  config mode, rumble to XInput).
- CD-ROM interrupts not enabled at boot; CD data FIFO reset by a repeated read request.
- Library code calling the kernel through patched A0/B0/C0 tables.
