# Trial only: the HD backdrop and scenery (not to be merged)
Everything here is drawn by code; nothing comes from the disc or from the PC version's pictures.
- `bg.js`: the backdrop, a strip of 48 x 12 squares that repeats sideways, one per world (`THEMES`: green = park and farm,
  woods, snow, desert, jungle, temple, space). `sfondo-<world>.png` is it at 4096 x 1280: 12 squares above
  the wall's foot and 3 below it (`UB`), so that no flat land shows where the map's rim is low;
  `apron` = the strip of land: deep line, light band, land near the rim, land near the wall.
- `props.js`: house, fence, sign, rock, struck tree, stump, falling leaf. Same rules as `parts.js` (branch
  `claude/project-thread-y6q7pp`, `hd-test/modelli-bozzetto/`), which must be copied beside these files.
- `scene.js`: the wall in the world: 0.25 squares outside the map's rim, foot at height 0.6 (squares), painted down to -2.4, corners quarter
  circles. No strip of land any more. The picture goes round a whole number of times.
- `main.cpp`, `shim.h`: write `tris.bin`, the painted ground of `hd_ground.cpp` (same branch), for `scene.js`. `map.json`
  (heights and objects) is made from a level and is not here.
- Pictures: `npm i three@0.170`, then `node shot.js page.html "" out.png`, `props.html`, or `scene.html "v=eye,at"`.
- `strata.js`, `fascia-vr.png`: the band under the rim of the VR map (35), 64 x 60 texels of the game drawn at 1024 x 960; repeats sideways.
- `fascia-vr.png` here is out of date: the right one was corrected on the Mac against the game's.

## basi/

`bases.js`: the HD tower with the white struts, one version per world (`WORLDS`), in the team's colour on the walls, the
cabin and a hatch on the roof. It needs `parts.js` and `arms.js` of `hd-test/armi-oggetti/` (branch
`claude/project-thread-lnpf12`): put the three files in a folder `armi/` beside `node_modules`, `shot.js` and `basi.html`,
then `node shot.js basi.html t=red out.png` (`t` team, `w` worlds, `v=low` view from nearer the ground).

`basi-mondi.json.gz` holds the same as triangles (`node dump.js export_basi.html x basi-mondi.json.gz`), with today's tower
as `ora` to place them by; the `note` inside says how to read it. `basi-*.png` show the eight of them.
