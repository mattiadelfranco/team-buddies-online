# Effects and power-ups: how the game draws them (European disc only)

Measured in hidden battles on Harvest Lanes, 2026-12-23. Sizes are lines of the picture (240-line scale, camera at its usual distance);
times are vblanks (50 a second; the game moves every 2). "add" = GP0 0x2E/0x3A with abr 1 (background + colour), "sub" = abr 2 (background - colour),
"solid" = 0x2C. Pictures of the originals are in private/ on the Mac, never in git.

## The four ways an effect is drawn
1. **Pool A: sprites facing the camera.** Records of 56 bytes from the address in [0x800BFF00], at most 120, list 0x800BC240, given out by 80084314.
   +0/+2/+4 position, +8 size, +12 colour, +16 angle, +18 GP0 code, +19 abr, +26 sprite number (= the frame), +28 class (vtable), +44 counter,
   +48 life, +52 motion. All drawn by 8008E858. Hook: 0x800847C0 (the call of each record's draw in 8008470C).
2. **Pool B: shapes with no picture** (shock waves, rings, beams, lightning). Records of 32 bytes from 0x800BC288, at most 50, list 0x800BC258, given out by
   800843E4. +12 frame, +14 kind, +16 size. Hook: 0x80084824. Discs and rings: 800889C4 -> 80087EBC / 80088398. Beams: 800892E0.
3. **Straight from an object's draw routine**, no record: shield, glows, shadow, icons on the ground (8008F188: sprite at a position with size and colour).
4. **Models**: weapons, jet pack, boots, missiles, bombs, parachute.

Frame F of N: pool A +44 against +48 (and +26 for animated ones); pool B +12 against the life of its kind (table below).
The maker 80084868(kind, position, direction) starts most mixed effects: a hook at its entry knows the kind and the place once, before it is split into sprites.

Sprite table 0x8004BE98, 24 bytes each: name, +8 x, +10 y, +12 width, +14 height, +16 page, +18 palette number. 4-bit, 32 x 32 unless said.
All their solid texels carry the see-through bit.

## Table
| What | Drawn as | Routine; where kind and state are | Size, life |
|---|---|---|---|
| Shield | one PUFF disc, add, colour runs cyan - blue - green, size pulses | 80097B58 -> 8008F188, when unit+820 = 68; +822 time left; centre 300 above the feet | 39-56 lines; while it lasts (disc is 2 x wider in texels than high on screen: round to the eye) |
| Shield / unit hit | unit's colours tinted | 80076790(unit, kind, timer) -> unit+77 kind (1 white, 2 red, 3 green, 4 yellow, 5 black), +76 timer | few frames |
| Frozen | the model's palettes change to ice (717E / 50FE); 3 SPARK, add, 0x808080, every 7 game frames, rising (class 80053CEC, the unit at +40) | unit+80 bit 0x400, temperature s32 +168 below 0; freeze ray (item 56), ice grenade (129); wave kind 7 | until it thaws |
| On fire | FLAME01-08 at points of the body, add 0x808080 and 0x505050; dark smoke above | temperature s32 unit+168 above 3200; 80076214 -> 8008E3D8, frame = +26 (33..40), class 80053D64, the unit at +32 | 6-30 lines each |
| Stunned | 6 STAR_2 circling over the head, add, 0x408080 | unit+264 bit 0x4000000, timer +852; 8005D1EC -> 8008DAC0 (class 80053CC4, the unit at +40) | while stunned |
| Nearly dead | 4 drops TEAR_LEF every 16 game frames | health left < 50; 80056978 -> 8008D1DC | small |
| Gun Frenzy | PUFF 0x605040 on both hands, add; ring at the muzzle | unit+820 = 65; 80097B58 | 15 lines |
| Jet Pack | yellow model on the back, orange PUFF jet (0x004080 fading) | unit+820 = 69 | jet 8-18 lines |
| Rocket Boots | boot models, orange PUFF at the feet | unit+820 = 70 | 6-18 lines |
| Super Vision | goggles model, the radar shows all | unit+820 = 75 | |
| Big Slap | yellow ring at the hand when it strikes | unit+820 = 79; 8005C614, 80105518 | |
| Shadow | PUFF, sub 0x282828 | 8008EDC0 | 12-21 lines |
| Power-up on the ground | icon, solid 0x808080, facing the camera, bobbing; white eight-sided ring, add, pulsing (not for heart and ammo) | 80099B40; object +8 position, +18 turn, +80 bit 0x10 visible, +184 descriptor (its +0 = item number); made by 800729E0; pool 192 bytes each from [0x800B588C] | 16 lines (heart and ammo 12-19), ring to 18; until taken |
| Weapon on the ground | its model and a white ring | same | |
| Power-up just taken | the same icon in the corner | 8007BAA4 -> 8008EF48 (panel thread) | 14 lines |
| Lock-on sight | TARGET, add, red, blue or yellow: ring on the target (see The sight) | 8009F798, called by 800A59B8; target unit in a1; which target: 800A069C / 80094E9C | 32 lines, while locked |
| Explosion, normal | wave kind 0: yellow-white disc shrinks, cyan ring grows; scorch 30-3A on the ground; FLAME, dark smoke, SPARK by 80084868 kind 4 | 80087178(position) | disc 33 lines, 27 vb; ring to 27, 40 vb |
| Muzzle flash | SPARK 0x004060 fading | 80086228, 80086090; a small PUFF stays on the gun (80097814) | 38 lines, 6 vb; stays 4-5 |
| Crate lands | GR_BURST fan (kind 15, 80108C54); big crate 80084868 kinds 13/14 drops, 18/16 dust under the feet on dirt | 800E75A4, 800EAA9C | 6-16 lines, 10 vb |
| Crate breaks | STAR_2 red-yellow, blue-yellow or black-yellow (kinds 10, 11, 12) | 800E47D8, 800E6CB4 | 2-36 lines, 52 vb |
| Splash | SPRAY and SPARK (kinds 5, 6, 16; big one 7) | 80054AEC (ground kind at unit+666: 3 water, 2 wet, 1 dirt, 4-5 lava) | 22 lines, 12 vb; drops 20 vb |

### Shock waves, 800871F0(record, kind, position, size, height): no picture, 0x3A add
0 explosion, 1 electric (cyan), 2 teleport (white to blue, wide), 3 white ring (kick, birth), 4 yellow disc and orange ring, 5 big white dome,
6 green rings (poison), 7 ice (cyan disc, white sparks). Life in vblanks: 40, 28, 50, 26, 38, 66, 32, 50.

### Mixed effects, 80084868 kinds
0 smoke line, 1 small puff (16 vb), 2 yellow flash, 3 bigger flash, 4 small explosion with smoke (50), 5/6/16 step or water ring (12), 7 big splash (20),
8 coloured stars (52), 9 white cloud splitting (52), 10-12 crate stars (50), 13/14 coloured drops (52), 15 ground fan (10), 17 tiny puff rising (58),
18 light smoke (58), 19 big smoke column (60), 20 dark smoke, sub (38), 21 leaves (other thread). Smoke puffs: 10-26 lines high.

### Beams, 80087574(record, from, to, width, kind, follow): 0x38/0x3A, no picture
0 orange laser (item 51), 1 blue, 2 cyan lightning (59, 137), 3 green, 4 flamethrower cone (47), 6 white-green, 7 white-orange wave (91), 8 white-cyan (teleporter).

### Projectiles, 8009A620
| Item | Look | Size |
|---|---|---|
| 37, 38, 43 shotgun, pistol, gatling | BUL_ROUN dots, SPARK at the muzzle | 6-8 lines |
| 39, 48, 124, 133 grenade, time bomb, clusters | models; explosion wave 0 or 4, fan | 5-12, blast 20-33 |
| 40, 42, 57, 118, 126 rockets | small models, trail of SMOKE_1/2 from orange to grey, add | 2-9, trail 6-22, 50 vb |
| 46 fire ball | FIRBAL01-08 0x204070 with PUFFs, dark smoke sub | 18-24 |
| 120 fire bombs | FIRBAL 0x506080 and orange PUFFs on the ground | 10-32 |
| 52, 53 needles, poison darts | streaks, 0x32 add, yellow / white; then wave 6 | 2-27 long |
| 51 laser | beam 0, 3 vb solid then 6 fading | 63 long |
| 56 freeze ray | cyan beam, 0xFF8F6F | 6-7 thick |
| 58 blow torch | SPARK 0x808000 blue-cyan | 18-30 |
| 59, 91 lightning, wave | beams 2 and 7 with SPARK | |
| 60 water | blue PUFFs falling | 2-32 |
| 129 ice grenade | wave 7, disc 49 lines, fan | 50 vb |
| 137 electric mine | wave 1, lightning | 26 vb |
| 47 flamethrower | beam 4 | |
| 54, 61 discs, counting barrel | models | |

### Items on the ground (descriptor +0) and their icons
62 heart (health), 63 ammo, 64 Speed Up (four-point star), 65 Gun Frenzy (three gold arrows), 66 Pumped Up (magenta balloon), 67 Ammo Cache (three bullets),
68 Shield (grey shield, blue cross), 69 Jet Pack (two yellow cylinders), 70 Rocket Boots (blue boot on flames), 71 round bullet, 72 Base Repair (spanner),
73 Teleporter (purple discs, green column), 74 as 65, 75 Super Vision and 79 Big Slap (no icon of their own: a white disc), 83 Random (green "?"), 84 bell.
76, 77, 78, 80, 81: other results of Random (it picks among 68 72 73 76 78 79 80 81, table 0x800B29F8). Names of 64, 65 and 79 are deduced from what they do.

## Pictures: texpack names (hash of the 64 x 64 square of the page in those colours)
A picture covers the whole square, so sprites that share a square AND colours share one name. Worked out from a memory dump; the 16 icons and discs seen by
TB_TEXTURE_DUMP in a battle match.
| Hash | Sprites (palette, place in the page), page |
|---|---|
| b95c171f0d9a9384 | SMOKE_1 (407E, 0,0); page 000A |
| d59492f15499447e | SMOKE_2 (40BE, 32,0); page 000A |
| f0a85f6ef6ae62e9 | XPLO_2 (40FE, 64,0); page 000A |
| 298e698659c688bf | PUFF (413E, 0,32); page 000A |
| 48790a7bbd99ffec | SPARK (417E, 32,32); page 000A |
| a54d0ae6e9379a75 | STAR_2 (41BE, 0,64); page 000A |
| 20d0cbac3011e18a | POP (41FE, 64,64); page 000A |
| 0733bcb76aebe585 | ARROW_AT (423E, 32,64); page 000A |
| 464473690a148cb0 | G_ARROW (427E, 0,96); page 000A |
| 85bbd367b4fa2cba | TEAR_LEF (42BE, 32,96); page 000A |
| aa21df773b77aa00 | SPRAY (42FE, 128,0); page 000A |
| a60794c09a891d8a | BOOTS_1 (433E, 160,0); BOOTS_2 (437E, 128,32); BOOTS_3 (43BE, 160,32); page 000A |
| 3ef34e7a1fd82850 | BOOTS_4 (43FE, 192,0); page 000A |
| c91e0038d7e1417b | FIRE_1 (443E, 224,0); FIRE_2 (447E, 192,32); page 000A |
| dadec4541cb44779 | LASER_32 (44BE, 224,32); page 000A |
| e99e7883d60a2a1e | F_THROW1 (44FE, 128,64); F_THROW2 (453E, 160,64); F_THROW3 (457E, 128,96); page 000A |
| e200f56fe096be3a | CHUTE (45BE, 192,64); page 000A |
| 8381111c2fb0d50e | ARROW_BU (45FE, 160,96); page 000A |
| e04284793cefc946 | ARROW_DE (463E, 0,0); page 000B |
| 4f17538c89965c15 | FIRBAL01 (467E, 32,0); FIRBAL03 (46FE, 32,32); page 000B |
| 5b88ce56b32e53e9 | FIRBAL02 (46BE, 0,32); page 000B |
| 87264d47956da09d | FIRBAL04 (473E, 64,0); FIRBAL05 (477E, 96,0); page 000B |
| 034bee29eacf6e67 | FIRBAL06 (47BE, 64,32); page 000B |
| 4305c87c9fcba505 | FIRBAL07 (47FE, 96,32); page 000B |
| 95c4ea7f669fb698 | FIRBAL08 (483E, 0,64); page 000B |
| 9ccc9faac636e2b9 | FLAME01 (48BE, 0,96); FLAME02 (48FE, 32,96); page 000B |
| 468e4094dbe5cf65 | FLAME03 (493E, 64,64); page 000B |
| cf59b5269f1a76da | FLAME04 (497E, 96,64); FLAME05 (49BE, 64,96); FLAME06 (49FE, 96,96); page 000B |
| 625dd28d36cdc923 | FLAME07 (4A3E, 128,0); FLAME08 (4A7E, 160,0); page 000B |
| b9d5fe4ac95c876a | TARGET (4CBE, 160,32); page 000B |
| 34fbdc4ef41ed79b | AMMO_CA (597E, 0,96); page 000D |
| 4eab8b970e3c85c1 | BASE_REP (59BE, 32,96); page 000D |
| 1b200cadcc3abaf3 | BUL_ROUN (59FE, 0,64); page 000E |
| d7c15e0b2c9c0b0a | JET_PACK (5A3E, 32,64); page 000E |
| e43cfa6058ff0b0c | POWER_UP (5A7E, 0,96); page 000E |
| ecf9896044d69669 | PUMP_UP (5ABE, 32,96); page 000E |
| edd8abf0d6e0e51d | RANDOM (5AFE, 64,64); page 000E |
| b1abcf763b0b03e6 | R_BOOTS (5B3E, 96,64); page 000E |
| 217294f3387b7928 | SHIELD (5B7E, 64,96); page 000E |
| 08fec3e5b8b31ad5 | BUL_SPIK (5BBE, 96,96); page 000E |
| 0bdb9b01b8d4e3a7 | TELEPORT (5BFE, 128,0); page 000E |
| 4d33d42ef3abbd39 | VISION (5C3E, 160,0); page 000E |
| 383b74bf8cb44e7d | WEAP_UP (5C7E, 128,32); page 000E |
| 8c3761d82629bd65 | PU_AMMO (5CBE, 160,32); page 000E |
| b4b2b0705ddfdca3 | PU_HEART (5CFE, 192,0); page 000E |
| 7b8f72001ecb6e57 | BELL (5D3E, 224,0); page 000E |
| 78cd4c017d6bcb2e | GR_BURST (5DBE, 224,32); page 000E |
| 1d3d076ac47d6caf | RUBBISH1 (5E7E, 128,96); page 000E |
| 4fc9671ecc1ee897 | RUBBISH2 (5EBE, 160,96); page 000E |
| 4958044a01735279 | RUBBISH3 (5EFE, 192,64); page 000E |
| 9534274c73f7f3e4 | RUBBISH4 (5F3E, 224,64); page 000E |
| 9a58328a69e03acc | ANKH (5F7E, 192,96); page 000E |
| ef0597dce168ae0c | RUBBISH (61BE, 224,96); page 000E |
| 2b1d4060391f24f7 | PROJECT (63FE, 0,0); page 000F |
| 42b5aaf363bb88cd | ARROW (657E, 64,0); page 000F |
| 3911bef0b0201604 | SPEECH (67FE, 0,64); page 000F |


## Soft edges
- Today: texture pictures are cut at half opacity (gpu.hlsl ps_main: `if (x.a < 0.5) discard`). Additive and subtractive sprites are already soft in effect: colour that runs
  to black disappears. Only a normal, non-glowing soft edge ("over") is missing.
- The caramel tree has no alpha at all: hd_tree_face / hd_crown (hd_source.cpp, hd_ground.cpp) turn its faces into plain or smooth coloured polygons, ink is a grown
  hull drawn before (hd_ink), edges are smoothed by MSAA. The shadow (hd_model_shade) is a 24-sided disc of rings in subtract mode: a gradient made of vertex colours.
- The way with no shader change: HwRenderer::hd_model(vertices, ..., semi) with gradients in vertex colours, for solids, glows and darkening. A see-through body of one opacity
  works in both renderers by blend constants: source factor a, background constant 1 - a, one batch per opacity
  (gpu_hw.h make_cb factor; gpu_sdlgpu.cpp SDL_SetGPUBlendConstants; gpu_d3d11.cpp OMSetBlendState). A dome with varying opacity = a few such bands, or darken (sub) then add.
- The way with a shader change: one more pass mode in ps_main returning (rgb * a, a) with the vertex colour's alpha (HwVertex.color has the byte, now always 255), blend ONE / INV_SRC_ALPHA,
  alpha not written, a fifth blend state in both renderers. It needs dxc (SPIR-V) and fxc (D3D11); this Mac has neither, so the compiled .inc files must be made elsewhere.
- gpu.cpp already catches PUFF quads (palette 413E): sub = unit shadow, add = glow.

## Not seen in a run
Parachute sprite CHUTE (the big crate's parachute seen was a white model), items 36, 41, 44, 45, 49, 50, 55 and 61 fired, sight in split screen.

## Drawn by the port, and what is still the game's (steps 1 to 7)
Drawn: power-ups on the ground, shield, sight, explosions (waves 0 and 4), smoke, crate dust, burning / stunned / frozen units, waves 1, 2, 3, 5, 6, 7, beams 0 to 3 and 5 to 8,
balls of fire (sprites 24-31), muzzle flashes (SPARK of class 80053A84), bullets (73), and what flies by its model's name: P_BAZOOKA_SHEL, P_MED_ROCKET, P_SMALL_ROCKET, P_GRENADE,
P_MED_SHELL, P_SMALL_SHELL. A sprite of class 80053D64 has the thing it goes with at +32; the thing's speed is at +60.
Still the game's, no drawing yet: falling leaves (32), the ground fan (88), rubbish and wool (87, 89 to 94), the icon that goes up as something other than a heart is taken, flamethrower (beam 4), needles and darts, water, blow torch,
ice / electric / napalm grenades, limpet mine, time bomb, bouncing bomb, worn jet pack, boots and goggles, items 76, 77, 78, 80, 81.

## See-through explosions, smoke and waves
`size` = the record's +16 = the radius of the damage. Rings of the game (800889C4), as shares of it; f = the record's +12:
- explosion, size < 772: one ring, to .68; from 772: a second one, outer radius (164 + 16 (f - 2)) / 256, gone at f 23 at 1.95; a grenade (kind 4) to 1.19.
- electric .68; teleport (15 f + 120) / 256, to 1.88; ice f / 24, to 1.04; white dome to 1.0. Not of the size: kick 192 (f + 1) + 300; poison 48 f + 170, to 746.
Ours has the game's radius at every frame, so the thin ring tells what the game's told; the drawings' 1.26 k is .63 of the size.
Sizes: grenade 896 (kind 4), bazooka 640, rockets 512, clusters 896; vehicles by descriptor (table 8011A3C0, u16 at +390): 1920, 2560, 3200, 3840.
See-through without a shader change: a body is one mesh without overlaps, drawn twice, what is there x (1 - opacity) (BLEND_TIMES, factors ZERO / SRC_COLOR) and then colour x opacity added.
There is no depth buffer in either renderer. The Vulkan renderer puts all changes of blending in one pass (joins()); the D3D11 one still sends each apart.
Parts on the ground keep where they were for the camera of the frame before (interp.cpp `was`): their pieces are not the same in two frames.

## The light behind a Mega buddy (AURA)
- `ENG_80097814`, called right after the body is drawn: when the half word at +178 of the unit's kind (`w[unit+284]`) is not -1,
  two SPARKs (sprite 4) at 80 and 300 along the body, size -650 (below 0: put 325 behind its place), added, colour `0x605070`.
  No record and no life: every frame, always the same size and colour. It neither pulses nor turns.
- Read in the RAM of eight toy sets: +178 is -1 for all the plain kinds (1, 3, 4, 5, 31, 33) and set for all the Mega kinds (36-42).
  So it says "this is a Mega buddy", not chosen, healed or powered up.
- Gun Frenzy (65) and Big Slap (79) have the same two SPARKs in the code, but show their ring instead; the hook takes them too, with their colour.
- `draw_aura`: the picture's own fall-off and its ray up and down, faded to nothing before the square's edge; behind the whole model.

## Sprites told by their picture (hd_fx_puff), all of pool A
The record gives everything each frame: place, size (+8, the full width), colour (+12), angle (+16), blend (+19: 1 added, 2 taken away), and +20 / +22 an offset on the screen.
- PUFF (3) GLOW, SPARK (4) SPARKLE, STAR_2 (5) SCRAP, PU_HEART (85) HEAL, TEAR_LEF (9) DROP, SPRAY (10) SPRAY. All sparks come from 80086228 (class 80053B34), pieces that fly from 80086F1C (80053AE4).
- Stealth wears off: 800779A8, PUFF 0xC0C000, fade 0x303000. Healing: 80079BB8, the icon of what is taken goes up. Nearly dead: 8008D1DC, four TEAR_LEF. Water gun (60): PUFF.
- Smoke of class 80053B34 has its size from the start (ours: .7 of it); a colour of its own is kept: poison is 0x207000, 80067044.
- On a unit: hands 0x605040, size 250; glint 0x808080, size 75, at the model's part; ring 80088398 from radius 180 to 240, seven sides, running along the body by w[800C048C].
- A thrown thing (class 80053D64 with picture 3) glows when its descriptor's first half word is 19 (water) or 42; a ball of fire's glow is left out.

## On fire (FLAME, hd_fx_puff)
Each vblank 80076214 adds (T/64 - 50) * 54 / 4096 pairs of sprites, T = temperature +168 above 3200. They stay in place on the unit (+36..+40) for 20 and 10 of the game's frames (+52, age +54), and only their picture moves (33 to 40).
- One of a pair on the body: a cylinder of radius 144 from the feet up, 0x808080. The other over the head, 640 up, half as far out, size 400, 0x505050. Size of the first: T/64 + 64.
- A flamethrower brings T to 8088, 24 sprites at once, a fire bomb to 5333, 14. The body gets no tint and no smoke of its own.
- Ours: one see-through drop for each sprite, .76 of its size, never less than for a sprite of 240, those behind the body 1.22 times as big and yellow further up, so that a fire bomb's fire too is seen at play distance; those over the head are always drawn behind the body, so that the face is seen. On other things that burn those before the middle are drawn before them.
- What burns: buddies, and vehicles, animals and turrets (+184 is 100 for all of them; +120 is the shape for collisions, 1 upright, 3 a hull). Trees and the rest of the scenery too, once hit: a flamethrower sets them on fire in the original as here (8008FC98 -> 80075AC8 -> 80076214); at rest they are not worked out, so heat written into the RAM alone shows nothing. Crates are set back to 0 each frame.

## The sight (SIGHT, 8009F798)
Called by 800A59B8 for each view: a1 the target, w[player + 616]; a2 0 aimed at, 1 locked (h[player + 586] & 8), 2 the binoculars (64 x 32 brackets, OVER). Nothing with h[player + 608] & 0x10. Drawn last, over everything, at the target's middle (its place, the middle of its height) on the screen.
- Colour, by what the target is (the type its class gives, function at +28 of its table), in both states: a buddy or an animal (0) red 0xA0, blue 0xA00000 if one's own side; a vehicle or turret (3) yellow 0xA0A0 with nobody in it, else as its driver; a base or scenery (6) red, one's own base blue; a crate (1) yellow. Added light, so on grass red looks orange.
- Aimed at: 64 x 32 of the game's pixels, still. Locked: turning, once in 32 of w[800C048C]; half its diagonal (sin / 4 + 6000) / 128 pixels, a wave in 64; every other step the colour's half + 0x505050, every fourth 0xA0A0A0.
- Which targets (8005A480, tried with weapon 43): enemies, animals, turrets, vehicles with an enemy in them, enemy bases. Trees, cacti and crates were not taken by it.
- Ours: the ring on the ground and a pointer over a locked one; the colour is read from the game's packet (a white one says nothing: the last known stays). Where the target would hide more than a quarter of the ring from the eye (hides_ring: bases, tanks, large animals, trees) the ring is drawn as the game's instead, at its place and size, without a pointer. Settled when a thing becomes the target, and kept while it is.
