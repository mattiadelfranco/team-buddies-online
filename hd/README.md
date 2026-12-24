# hd/ - the files of the HD look (the setting `hd_graphics`)

The game reads them from `hd/` beside the program; a missing file leaves the game's own look for that part.
Everything here is drawn by this project, nothing comes from the disc.

- `sfondo-<world>.png`: what lies beyond a map's rim, one strip per world (4096 x 1280, repeats sideways).
  Drawn by code (`bg.js`, on the branch `claude/project-thread-ezzr8d`).
