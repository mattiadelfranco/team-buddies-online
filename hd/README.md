# hd/ - the files of the HD look (battles always have it)

The game reads them from `hd/` beside the program; a missing file leaves the game's own look for that part.
Everything here is drawn by this project; no picture, model or code of the game is in here.

- `sfondo-<world>.png`: what lies beyond a map's rim, one strip per world (4096 x 1280, repeats sideways).
  Drawn by code (`bg.js`, on the branch `claude/project-thread-ezzr8d`).
- `fascia-vr.png`: the band of earth below the rim of the virtual maps (1024 x 960, repeats sideways). Drawn by code (`strata-2.js`).
- `hd_arms.dat`: the drawings of weapons, turrets and bases, made by code (`arms.js`, `turret3.js`, `bases.js`) and packed by
  `tools/hd_arms.py`, `tools/hd_bases.py`, `tools/hd_worn.py` and `tools/hd_editor_only.py`. Of the game it holds only a hash of each mesh a drawing replaces, and how the drawing sits on it.
- `shapes_<group>.dat`: our own models of vehicles and other things, in the same format, written by `tools/hd_shapes.py` from
  `tools/shapes/models/<group>.py`.
- `menu-*.png`: the pictures of three of the home screen's buttons, modelled and rendered by `tools/home_art.cpp`; used in both looks.
- `maps-above.png`, `map-covers.png`: the pictures the launcher shows of the game's maps, photographs of the HD look: every map from above
  (8 x 6 of them, by the map's number; the lobby's place, 33, is empty) and the maps with battles as they look in one (6 x 4, in the order
  of `MAPS` in `game/app/launcher_files.cpp`, which cuts both). A map whose ground or scenery changes its look wants them taken again.
- `music-menu.mp3`: the launcher's song, built in it, composed by mattiadelfranco. That of the story's level selection is on the story's
  branch, `stable-0.19`.
