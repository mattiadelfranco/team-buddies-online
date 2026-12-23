# Trial only: the HD backdrop and scenery (not to be merged)
Everything here is drawn by code; nothing comes from the disc or from the PC version's pictures.
- `bg.js`: the backdrop, a strip of 48 x 12 squares that repeats sideways, one per world (`THEMES`: green = park and farm,
  woods, snow, desert, jungle, temple, space). `sfondo-<world>.png` is it at 4096 x 1024;
  `apron` = the strip of land: deep line, light band, land near the rim, land near the wall.
- `props.js`: house, fence, sign, rock, struck tree, stump, falling leaf. Same rules as `parts.js` (branch
  `claude/project-thread-y6q7pp`, `hd-test/modelli-bozzetto/`), which must be copied beside these files.
- `scene.js`: the wall in the world: 1.3 squares outside the map's rim, foot at height 0.6 (squares), corners quarter
  circles, and the strip of land between rim and wall with its coloured borders. The strip goes round a whole number of times.
- `main.cpp`, `shim.h`: write `tris.bin`, the painted ground of `hd_ground.cpp` (same branch), for `scene.js`. `map.json`
  (heights and objects) is made from a level and is not here.
- Pictures: `npm i three@0.170`, then `node shot.js page.html "" out.png`, `props.html`, or `scene.html "v=eye,at"`.
- `strata.js`, `fascia-vr.png`: the band under the rim of the VR map (35), 64 x 60 texels of the game drawn at 1024 x 960; repeats sideways.
