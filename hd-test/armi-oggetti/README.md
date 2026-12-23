# Weapons, crates, parachute, turrets, tower, flag and pieces for the HD version (trial, not for main)
Our own shapes, drawn from code: nothing here comes from the game's disc. `arms.js` holds the models, `parts.js` the approved
light and ink rule. `modelli-armi.json.gz` is the same as plain triangles, one colour per part; giant crates are `pile()` in `arms.js`.
In a folder with `npm i three@0.170`: `PH=1150 node shot.js plate.js armi.png`, `MODE=2 PH=1750 node shot.js scene2.js mani.png`,
`MODE=3 PH=1450 node shot.js scene2.js base.png`, `node dumpjson.js export.js modelli-armi.json.gz`.
`PH=800 node shot.js turrets.js torrette.png` shows the turrets from both sides.
Sizes and grips are not yet matched to the game's own models.

`game.js` is the set as the game draws it: hand and back for each weapon by toy id, shots, turrets in three parts, gravestone.
`modelli-gioco.json.gz` holds them ready to place (`node dumpjson.js export2.js modelli-gioco.json.gz`; it needs `sizes.js`, the
boxes measured from the player's own disc, which stays out of the repository). It replaces `modelli-armi.json.gz` for weapons and turrets.
`MODE=4 PH=1650 node shot.js plate4.js super.png` and `MODE=5 PH=1300 ...` draw the pictures.

`turret3.js` is the third drawing of the turrets, closer to the originals (`MODE=1 PH=1900 node shot.js cmp.js torrette.png`); not yet in `modelli-gioco.json.gz`.
