# Weapons, crates, parachute, turrets, tower, flag and pieces for the HD version (trial, not for main)
Our own shapes, drawn from code: nothing here comes from the game's disc. `arms.js` holds the models, `parts.js` the approved
light and ink rule. `modelli-armi.json.gz` is the same as plain triangles, one colour per part; giant crates are `pile()` in `arms.js`.
In a folder with `npm i three@0.170`: `PH=1150 node shot.js plate.js armi.png`, `MODE=2 PH=1750 node shot.js scene2.js mani.png`,
`MODE=3 PH=1450 node shot.js scene2.js base.png`, `node dumpjson.js export.js modelli-armi.json.gz`.
`PH=1050 node shot.js turrets.js torrette.png` shows the turrets from both sides.
Sizes and grips are not yet matched to the game's own models.
