"""The square of the story: a pillar for each world, the doors between them, and the pillars of the ruins."""
import math

from shapes.building_parts import bar, facing, on_walls, painted, plate, roof
from shapes.palette import (BARK, BARK_DARK, BARK_LIGHT, BRICK, BRICK_DARK, BRICK_LIGHT, CURB, CURB_LIGHT, DOOR_BLUE, DOOR_BLUE_DARK, DOOR_ROCK, DOOR_ROCK_DARK,
                            DOOR_ROCK_LIGHT, DOOR_STEEL, DOOR_STEEL_DARK, DOOR_STEEL_LIGHT, DOOR_YELLOW, FLOWER_HEART, HAZARD, HEDGE, HEDGE_DARK, HEDGE_LIGHT,
                            ICE, ICE_DEEP, ICE_LIGHT, IDOL, IDOL_DARK, IDOL_GREEN, INK, LEAVES, LEAVES_PALE, MARBLE, MARBLE_SHADE, MOON_GROOVE, MOON_ORANGE,
                            MOON_RUST, MOON_STEEL, MORTAR, PETAL, PINE, PINE_DARK, PINE_LIGHT, ROPE, ROPE_DARK, SALMON, SALMON_LIGHT, SAND, SAND_LIGHT,
                            SAND_WORN, SNOW, TANGERINE, TANGERINE_LIGHT, TEMPLE, TEMPLE_GROOVE, TEMPLE_HOLE, TUSK, WHITE, YELLOW_SIGN, flat)
from shapes.scenery_parts import ball, disc, patch, pillar, pyramid
from shapes.solid import MIDDLE, block, many_sided, part, rect, slab, turned_on

LEANING = ((0, 1, 0.025), (-1, 0, 0), (0, 0.025, -1))   # how the meshes lie
HALF = 256                                              # half a pillar's width
moved = lambda outline, u, v: [(a + u, b + v) for a, b in outline]


def whole(mesh, pieces):
    return {"whole": part(mesh, MIDDLE, pieces, turn=LEANING)}


def curb(high):
    """The grey blocks that a pillar stands on, two on each side"""
    return [pillar(CURB, HALF, (0, high), 14),
            *on_walls(HALF, [painted(INK, rect(-5, 5, 6, high - 6), 4), painted(CURB_LIGHT, rect(-HALF + 18, -20, high - 30, high - 18), 5),
                             painted(CURB_LIGHT, rect(20, HALF - 18, high - 30, high - 18), 5)])]


def lit_ball(look, light, y, r):
    skin = lambda turn, up: ((math.sin(turn) * math.cos(up) * (r + 3), y + math.sin(up) * (r + 3), math.cos(turn) * math.cos(up) * (r + 3)),
                             (math.sin(turn) * math.cos(up), math.sin(up), math.cos(turn) * math.cos(up)))
    return [ball(look, (0, y, 0), r, 28),
            *(patch(flat(light), skin, (a - 0.36, a + 0.36), (0.55, 0.85), 6, 2) for a in (math.pi / 4 + math.pi / 2 * k for k in range(4)))]


# ---------------------------------------------------------------- the eight worlds
def mountains():
    """A temple's: grooves in two rows, rings under a gable"""
    grooves = [q for low, high in ((172, 520), (546, 880)) for k in range(5)
               for q in (painted(TEMPLE_GROOVE, rect(-212 + 92 * k, -156 + 92 * k, low, high), 4),
                         painted(TEMPLE_HOLE, rect(-212 + 92 * k, -196 + 92 * k, low, high), 6))]
    rings = [q for u in (-126, 126)
             for q in (plate(TEMPLE, disc(u, 936, 112, 104, 20), 0, 16, 5), painted(TEMPLE_GROOVE, disc(u, 942, 66, 62, 16), 19),
                       painted(TEMPLE_HOLE, disc(u, 942, 50, 46, 16), 22))]
    top, foot = 1284, 1034
    slope = [(383, foot), (0, top), (-383, foot)]
    front = lambda look, by, out: painted(look, [(-383 + by * 2.2, foot + by * 0.8), (383 - by * 2.2, foot + by * 0.8), (0, top - by * 1.25)], out)
    return whole(0x33EF0045, [*curb(150), pillar(TEMPLE, HALF - 6, (146, 1040), 12),
                              *on_walls(HALF - 6, [*grooves, painted(INK, rect(-250, 250, 528, 538), 5), *rings]), roof(MARBLE, slope, (-HALF, HALF), 0, 12),
                              *on_walls(HALF, [front(YELLOW_SIGN, 0, 5), front(ROPE, 40, 9), front(YELLOW_SIGN, 62, 13)], "right", "left")])


def coast():
    """Bricks, an orange on top"""
    pieces, tall = [pillar(MORTAR, HALF - 14, (150, 1004), 8), *curb(166)], 210
    wall = []
    for row in range(4):
        low = 172 + tall * row
        for a, b in ((-248, 248),) if row % 2 else ((-248, -14), (14, 248)):
            wall += [bar(BRICK, (a, b), (low + 6, low + tall - 14), (0, 16), 10),
                     painted(BRICK_LIGHT, rect(a + 30, b - 30, low + tall - 48, low + tall - 36), 19),
                     painted(BRICK_DARK, rect(a + 16, b - 16, low + 18, low + 30), 19)]
    return whole(0x85A0C7ED, [*pieces, *on_walls(HALF - 14, wall), *lit_ball(TANGERINE, TANGERINE_LIGHT, 1248, 252)])


def desert():
    """An obelisk's foot with birds cut in it; its other two sides have cracks"""
    bird = [disc(20, -20, 112, 100, 20), [(-236, 200), (-128, 192), (-86, 128), (0, 108), (-60, 40), (-110, 60), (-226, 50), (-160, 112)],
            disc(132, 120, 104, 92, 20), [(110, 20), (226, 130), (232, -76)], *(disc(u, -172, 24, 34, 10) for u in (-56, 14, 84))]
    snake = [[(-226, 90), (-190, 60), (-130, 44), (-70, 66), (-44, 110), (-40, 40), (-90, -10), (-160, -14), (-214, 24)],
             [(-226, -30), (-190, -60), (-130, -76), (-70, -54), (-44, -10), (-40, -80), (-90, -130), (-160, -134), (-214, -96)], disc(126, 120, 98, 74, 18),
             [(20, 40), (232, 40), (214, -100), (60, -100)], [(-60, -216), (-50, -140), (0, -116), (60, -156), (120, -116), (170, -140), (180, -216)]]
    cut = lambda shapes, v: [q for shape in shapes for q in (painted(SAND_LIGHT, moved(shape, 7, v - 9), 4), painted(SAND_WORN, moved(shape, 0, v), 7))]
    lights = [painted(SAND_LIGHT, disc(130, 930, 34, n=12), 10), painted(SAND_LIGHT, disc(126, 420, 30, n=12), 10),
              painted(SAND_LIGHT, [(24, 836), (40, 840), (226, 734), (222, 716)], 10)]
    crack = lambda v: [q for shape in ([(-30, v + 240), (24, v + 240), (96, v + 60), (46, v + 60)],
                                       [(46, v + 62), (96, v + 62), (-60, v - 100), (-108, v - 100)],
                                       [(-108, v - 98), (-60, v - 98), (-96, v - 240), (-140, v - 240)])
                       for q in (painted(SAND_LIGHT, moved(shape, 16, 0), 4), painted(SAND_WORN, shape, 7))]
    stones = lambda *spots: [painted(CURB, disc(u, v, r, r * 0.9, 9), 5) for u, v, r in spots]
    seams = [painted(SAND_WORN, rect(-250, 250, 528, 546), 5), painted(SAND_LIGHT, rect(-250, 250, 510, 526), 5)]
    return whole(0x4C3618F1, [pillar(SAND, HALF, (0, 1050), 14), pyramid(SAND_LIGHT, HALF, (1050, 1290), 0.04, 12),
                              *on_walls(HALF, [*seams, *cut(bird, 800), *cut(snake, 296), *lights], "right", "left"),
                              *on_walls(HALF, [*seams, *crack(800), *crack(270),
                                               *stones((-176, 860, 50), (-86, 880, 24), (-40, 910, 22), (-190, 740, 26), (150, 650, 30), (170, 300, 40),
                                                       (90, 400, 24), (-180, 170, 34), (120, 200, 26))], "ahead", "back")])


def capped(look, y, low):
    """A square block that ends in a soft round top; y: its height, low: where that begins"""
    return many_sided(look, "y", 4, [(0, HALF * 1.41), (low, HALF * 1.41), (y - 20, HALF * 1.2), (y, HALF * 1.0)], 50, 0.16, 45)


def fields():
    """A block of ice, a fish frozen in it: its head on two sides, its tail on the others; snow on top"""
    ice = [painted(ICE_DEEP, rect(-250, 250, 700, 960), 4),
           *(painted(ICE_LIGHT, [(u, v), (u + 60, v), (u + 260, v + 330), (u + 200, v + 330)], 6) for u, v in ((-250, 520), (-130, 380), (-40, 600))),
           painted(WHITE, rect(-250, 250, 4, 44), 6)]
    clip = lambda outline: [(max(-250, min(250, u)), max(44, v)) for u, v in outline]
    head = [painted(SALMON, clip([(250, 740), (110, 660), (-60, 500), (-190, 330), (-214, 250), (-150, 130), (0, 50), (250, 44)]), 9),
            painted(SALMON_LIGHT, [(250, 740), (110, 660), (-60, 500), (-190, 330), (-160, 320), (-30, 470), (130, 620), (250, 690)], 12),
            painted(SALMON_LIGHT, [(40, 120), (90, 100), (250, 260), (250, 340)], 12),
            painted(BRICK_DARK, [(-214, 246), (-60, 226), (40, 250), (-60, 206), (-204, 226)], 14), painted(WHITE, disc(50, 440, 118, 118, 24), 15),
            painted(ICE_DEEP, disc(46, 440, 92, 92, 20), 18), painted(BRICK_DARK, disc(56, 430, 56, 60, 16), 21), painted(WHITE, disc(16, 480, 28, 28, 12), 24)]
    tail = [painted(SALMON, [(-250, 690), (-150, 560), (-90, 330), (40, 330), (120, 440), (190, 400), (150, 240), (60, 60), (-250, 60)], 9),
            painted(SALMON_LIGHT, [(-250, 640), (-170, 520), (-110, 270), (-60, 290), (-130, 560), (-250, 690)], 12),
            painted(SALMON_LIGHT, [(-30, 250), (70, 270), (140, 360), (120, 260), (20, 190)], 12)]
    drips = [painted(SNOW, [(-256, 1000), (-256, 850),
                            *((-256 + 512 * (k + s / 6) / 4, 850 - (40, 90, 60, 100)[k] * math.sin(math.pi * s / 6)) for k in range(4) for s in range(1, 7)),
                            (256, 1000)], 12)]
    cap = many_sided(SNOW, "y", 4, [(930, HALF * 1.44), (1050, HALF * 1.44), (1140, HALF * 1.2), (1156, HALF)], 44, 0.16, 45)
    return whole(0x861F5120, [pillar(ICE, HALF, (0, 960), 14), cap, *on_walls(HALF, [*ice, *head, *drips], "right", "left"),
                              *on_walls(HALF, [*ice, *tail, *drips], "ahead", "back")])


def plains():
    """A cut hedge with blue flowers"""
    leaves = []
    for row, look in enumerate((HEDGE_DARK, HEDGE_LIGHT, HEDGE_DARK, HEDGE_LIGHT, HEDGE_DARK)):
        v, n = 130 + 190 * row, 3 + row % 2
        edge = [(-244 + 488 * (k + s / 6) / n, v + 74 * math.sin(math.pi * s / 6)) for k in range(n) for s in range(7)]
        inner = [(u, w - 30) for u, w in edge]
        leaves += [painted(look, [a, b, c, d], 5) for a, b, c, d in zip(edge, edge[1:], inner[1:], inner) if a != b]

    def flower(u, v, turn):
        petals = [[(u + p * math.cos(a) - q * math.sin(a), v + p * math.sin(a) + q * math.cos(a)) for p, q in disc(66, 0, 62, 44, 14)]
                  for a in (turn + math.tau * k / 3 for k in range(3))]
        grown = lambda outline: [(m + (x - m) * 1.16, n + (y - n) * 1.16) for m, n in [(sum(p[0] for p in outline) / 14, sum(p[1] for p in outline) / 14)]
                                 for x, y in outline]
        return [*(painted(ICE_DEEP, grown(p), 9) for p in petals), *(painted(PETAL, p, 13) for p in petals), painted(ROPE_DARK, disc(u, v, 46, n=14), 17),
                painted(FLOWER_HEART, disc(u, v, 36, n=14), 20), painted(WHITE, disc(u - 6, v + 8, 14, n=8), 23)]
    return whole(0xC2847A25, [capped(HEDGE, 1156, 1010),
                              *on_walls(HALF, [*leaves, *flower(96, 880, 2.6), *flower(-88, 690, 0.4), *flower(112, 440, 1.6), *flower(-126, 300, 2.2)])])


def moon():
    """A rocket's leg: steel tubes with lamps, black and yellow, an orange dome on an orange lid"""
    tube = lambda u, low, high: [painted(MOON_GROOVE, rect(u - 38, u + 38, low, high), 4), bar(MOON_STEEL, (u - 26, u + 26), (low + 8, high - 8), (0, 18), 12),
                                 painted(CURB_LIGHT, rect(u - 14, u - 4, low + 26, high - 26), 21)]
    left, right = [(-66, 880), (-66, 580), (66, 700), (66, 880)], [(-66, 880), (-66, 700), (66, 580), (66, 880)]     # slanted towards the middle

    def lamp(u):
        return [plate(MOON_STEEL, moved(right if u > 0 else left, u, 0), 0, 22, 8), painted(MOON_RUST, disc(u, 780, 44, n=14), 25),
                painted(MOON_ORANGE, disc(u, 780, 32, n=14), 28), painted(FLOWER_HEART, disc(u - 6, 788, 13, n=10), 31)]
    strokes = [painted(MOON_RUST, rect(-250, 250, 306, 460), 8),
               *(painted(HAZARD, [(max(-250, min(250, u)), v) for u, v in ((a, 454), (a + 62, 454), (a + 152, 312), (a + 90, 312))], 12)
                 for a in range(-330, 240, 124))]
    wall = [*strokes, *(q for u in (-78, 0, 78) for q in tube(u, 500, 880)), *(q for u in (-186, 186) for q in lamp(u)),
            *(q for u in (-186, -62, 62, 186) for q in tube(u, 20, 270)), *(painted(CURB_LIGHT, rect(-250, 250, v, v + 16), 9) for v in (276, 474))]
    lid = [pillar(MOON_ORANGE, HALF, (896, 1040), 14), *on_walls(HALF, [painted(MOON_RUST, rect(-246, 246, 902, 924), 5)]),
           turned_on(flat(MOON_RUST), "y", MIDDLE, [(1030, 196), (1046, 196)], 0, 28)]
    return whole(0x7843E9CA, [pillar(MOON_STEEL, HALF - 4, (0, 900), 14), *on_walls(HALF - 4, wall), *lid,
                              turned_on(TANGERINE, "y", MIDDLE, [(1034, 160), (1384, 140)], 104, 28, steps=6)])


def jungle():
    """An idol: a grinning face over a sullen one, a zigzag around its head, four tusks"""
    def face(low, eye, sullen=False):
        teeth = [painted(WHITE, rect(-132 + 68 * k, -72 + 68 * k, low + 104, low + 158), 14) for k in range(4)]
        eyes = [q for u in (-92, 92) for q in (painted(IDOL_DARK, disc(u, low + 278, 46, 60, 14), 5), painted(eye, disc(u, low + 278, 32, 46, 14), 9),
                                               painted(WHITE, disc(u - 8, low + 296, 10, 14, 8), 12))]
        lips = [(-196, low + 186), (-176, low + 70), (-140, low + 48), (140, low + 48), (176, low + 70), (196, low + 186), (150, low + 186), (150, low + 100),
                (-150, low + 100), (-150, low + 186)]
        if sullen:
            lips = [(u, 2 * low + 234 - v) for u, v in reversed(lips)]
        return [*eyes, painted(MOON_ORANGE, lips, 7), painted(IDOL_DARK, rect(-150, 150, low + (68 if sullen else 98), low + (136 if sullen else 166)), 10),
                *(tooth.moved(0, -20 if sullen else 0, 0) for tooth in teeth)]
    zig = lambda grow: [q for k in range(3)
                        for a, b in (((-250 + 167 * k, 826), (-250 + 167 * k + 110, 996)), ((-250 + 167 * k + 110, 996), (-250 + 167 * k + 167, 826)))
                        for q in ([(max(-250, a[0] - 22 - grow), a[1]), (min(250, a[0] + 22 + grow), a[1]), (min(250, b[0] + 22 + grow), b[1]),
                                   (max(-250, b[0] - 22 - grow), b[1])],)]
    wall = [painted(IDOL_DARK, rect(-250, 250, 398, 414), 5), *face(20, IDOL_GREEN, True), *face(420, FLOWER_HEART),
            painted(IDOL_GREEN, rect(-252, 252, 814, 1008), 6), *(painted(IDOL_DARK, q, 9) for q in zig(12)), *(painted(TUSK, q, 12) for q in zig(0))]
    tusks = [turned_on(TUSK, "y", MIDDLE, [(0, 58), (330, 6)], 5, 16).turned("z", -way * 10).turned("x", there * 10).moved(way * 130, 1010, there * 130)
             for way in (-1, 1) for there in (-1, 1)]
    rim = [slab(IDOL_GREEN, "y", rect(-HALF, HALF, -HALF, HALF), 990, 1024, 10, 14), slab(flat(TUSK), "y", rect(-196, 196, -196, 196), 1000, 1029)]
    return whole(0x5F283E43, [pillar(IDOL, HALF, (0, 1010), 14), *on_walls(HALF, wall), *rim, *tusks])


def wood():
    """A square trunk between two ropes, leaves on it, a yellow bowl on its rings"""
    grain = [painted(look, rect(u - w, u + w, 6, 1010), 4 + k)
             for k, (look, u, w) in enumerate(((BARK_DARK, -8, 96), (BARK_DARK, -226, 20), (BARK_LIGHT, 168, 26), (BARK_LIGHT, -150, 14),
                                               (BARK_DARK, 226, 16)))]
    ropes = [q for v in (130, 850) for k in range(3)
             for q in (bar(ROPE, (-262, 262), (v + 44 * k, v + 44 * k + 38), (0, 26), 12),
                       painted(PINE_LIGHT, rect(-230, 230, v + 44 * k + 22, v + 44 * k + 29), 29))]

    def leaf(u, v, turn, long=104, wide=48):
        shape = lambda s: [(u + p * math.cos(turn) - q * math.sin(turn), v + p * math.sin(turn) + q * math.cos(turn))
                           for p, q in ((long * s * math.cos(t) + long, wide * s * math.sin(t) * (1 - 0.35 * math.cos(t)))
                                        for t in (math.tau * k / 16 for k in range(16)))]
        return [painted(HEDGE_DARK, shape(1), 13), painted(LEAVES, shape(0.8), 17),
                painted(LEAVES_PALE, [(u + p * math.cos(turn) - q * math.sin(turn), v + p * math.sin(turn) + q * math.cos(turn))
                                      for p, q in disc(long * 1.1, wide * 0.2, long * 0.36, wide * 0.24, 10)], 20)]
    rings = [turned_on(flat(look), "y", MIDDLE, [(1004, r), (1020 + 3 * k, r)], 0, 24)
             for k, (look, r) in enumerate([(PINE_LIGHT, 236), (PINE_DARK, 206), (PINE_LIGHT, 184), (PINE_DARK, 150), (PINE_LIGHT, 128)])]
    bowl = turned_on(TUSK, "y", MIDDLE, [(1010, 108), (1090, 178), (1180, 226), (1246, 214)], 20, 24)
    return whole(0x59DDC28D, [pillar(BARK, HALF, (0, 1010), 16),
                              *on_walls(HALF, [*grain, *ropes, *leaf(30, 790, -0.55), *leaf(10, 790, -2.6), *leaf(-40, 340, 2.7)]),
                              slab(PINE_LIGHT, "y", rect(-HALF, HALF, -HALF, HALF), 990, 1014, 8, 16), *rings, bowl])


# ---------------------------------------------------------------- the ruins
def fluted(half, low, high, seam=None, top=None):
    """A pillar with eight sides, a groove in each. seam: how high its stones meet; top: how high it is broken off, by the place (x, z)"""
    cut = lambda p: (p[0], p[1] + top(p[0], p[2]) - high, p[2]) if top and p[1] > high - 60 else p     # its upper end goes down to the break
    shaft = many_sided(MARBLE, "y", 8, [(low, half * 1.08), (high, half * 1.08)], 8, 0.12, 22.5)
    marks = []
    for k in range(8):
        for u in (-0.2, 0.2):
            lines = [plate(flat(MARBLE_SHADE), [*rect(half * (u - 0.09), half * (u + 0.09), low + half * 0.5, high - 26)], 0,
                           4)] + ([painted(MARBLE_SHADE, rect(half * -0.42, half * 0.42, seam - 9, seam + 9), 5)] if seam else [])
            marks += [q for q in facing((math.sin(math.tau * k / 8), math.cos(math.tau * k / 8)), half, lines)]
    return [p.each(cut, lambda n: n) for p in (shaft, *marks)]


def head(half, low):
    """The four-sided top of a pillar with a ring in each corner of a side"""
    rings = [q for u in (-half * 0.52, half * 0.52)
             for q in (plate(MARBLE, disc(u, low + 74, half * 0.46, 62, 18), 0, 16, 5), painted(MARBLE_SHADE, disc(u, low + 76, half * 0.28, 40, 14), 19),
                       painted(INK, disc(u, low + 76, half * 0.2, 29, 12), 22))]
    return [slab(MARBLE, "y", rect(-half, half, -half, half), low + 24, low + 156, 12, 14), *on_walls(half, rings)]


def standing():
    pieces = [slab(MARBLE, "y", rect(-200, 200, -200, 200), 0, 138, 14, 16), slab(MARBLE, "y", rect(-172, 172, -172, 172), 130, 186, 12, 14),
              *on_walls(200, [painted(MARBLE_SHADE, rect(-186, 186, 14, 30), 5)]), *fluted(132, 180, 1240, 690), *head(188, 1232)]
    return {name: part(mesh, MIDDLE, pieces, turn=LEANING) for name, mesh in (("near", 0x02ECE1D7), ("far", 0x8BEB8262))}


def gateway():
    """Two of them under one long stone"""
    one = [*fluted(236, 0, 1400, 850), *head(292, 1376)]
    groove = slab(flat(MARBLE_SHADE), "z", rect(-1110, 1110, 1546, 1562), -4, 4)
    pieces = [*(p.moved(way * 720) for way in (-1, 1) for p in one), block(MARBLE, (-1130, 1130), (1530, 1680), (-304, 304), 16),
              *(groove.moved(0, 0, z) for z in (-304, 304))]
    return {name: part(mesh, MIDDLE, pieces, turn=LEANING) for name, mesh in (("near", 0xDAB3EB45), ("far", 0xF86A7CB2), ("farther", 0xA981090F))}


def broken():
    return {"tall": part(0x96D7B17D, MIDDLE, fluted(232, 0, 1452, 900, lambda x, z: 1296 - 0.5 * x + 0.12 * z), turn=LEANING),
            "short": part(0x74859309, MIDDLE, fluted(240, 0, 716, None, lambda x, z: 620 + 0.3 * x - 0.08 * z), turn=LEANING)}


# ---------------------------------------------------------------- the doors: from their hinge to the right, seen from both sides
WIDE = 1024
on_door = lambda pieces: [q for p in on_walls(64, pieces, "right", "left") for q in (p.moved(WIDE / 2),)]


def metal_door():
    w = WIDE / 2
    screw = lambda u, v: [plate(DOOR_STEEL, disc(u, v, 98, 88, 20), 0, 22, 8), painted(DOOR_STEEL_LIGHT, disc(u - 22, v + 26, 44, 34, 14), 25),
                          painted(DOOR_STEEL_DARK, [(u - 74, v - 50), (u - 54, v - 66), (u + 74, v + 50), (u + 54, v + 66)], 28)]
    frame = [bar(DOOR_STEEL, u, v, (0, 26), 14)
             for u, v in (((-w + 4, w - 4), (4, 150)), ((-w + 4, w - 4), (874, 1020)), ((-w + 4, -w + 150), (120, 904)), ((w - 150, w - 4), (120, 904)))]
    lights = [painted(DOOR_STEEL_LIGHT, rect(-w + 30, w - 30, v, v + 14), 29)
              for v in (112, 984)] + [painted(DOOR_STEEL_DARK, rect(-w + 30, w - 30, v, v + 14), 29) for v in (24, 890)]
    panel = [painted(DOOR_STEEL_DARK, rect(-372, 372, 140, 884), 4), painted(BRICK, rect(-350, 350, 162, 862), 8),
             painted(BRICK_DARK, rect(-350, 350, 506, 526), 12), painted(BRICK_LIGHT, rect(-350, 350, 482, 498), 12),
             painted(MOON_ORANGE, rect(-350, 350, 166, 210), 12)]
    return whole(0xB3864A47, [block(DOOR_STEEL_DARK, (0, WIDE), (0, WIDE), (-64, 64), 14),
                              *on_door([*panel, *frame, *lights, *(q for u in (-196, 196) for v in (328, 706) for q in screw(u, v))])])


def stone_door():
    w = WIDE / 2 - 8
    hole = lambda u, v, r, s: [painted(DOOR_ROCK_LIGHT, disc(u + r * 0.14, v - r * 0.16, r * 1.08, s * 1.08, 20), 9),
                               painted(DOOR_ROCK_DARK, disc(u, v, r, s, 20), 12)]
    crater = [painted(DOOR_ROCK_LIGHT, [(-w, 300), *((-w + 208 * math.cos(t), 498 + 208 * math.sin(t)) for t in (math.pi * (k / 14 - 0.5) for k in range(15)))],
                      9), painted(DOOR_ROCK_DARK, [(-w, 322),
                                                   *((-w + 184 * math.cos(t), 508 + 184 * math.sin(t)) for t in (math.pi * (k / 14 - 0.5) for k in range(15)))],
                                  12)]
    crack = [painted(DOOR_ROCK_LIGHT, [(130, 40), (190, 40), (w, 372), (w, 396)], 9),
             painted(DOOR_ROCK_DARK, [(100, 40), (170, 60), (w, 396), (w, 420), (150, 130), (80, 90)], 12)]
    bands = [q for v in (126, 772) for q in (painted(DOOR_YELLOW, rect(-w, w, v, v + 128), 4), painted(YELLOW_SIGN, rect(-60, w, v + 70, v + 122), 6))]
    return whole(0xB9D3BBAA, [block(DOOR_ROCK, (0, WIDE), (0, WIDE), (-64, 64), 22),
                              *on_door([*bands, *crater, *crack, *hole(-76, 884, 62, 56), *hole(-256, 770, 48, 46), *hole(40, 534, 30, 26),
                                        *hole(430, 860, 74, 76)])])


def wooden_door():
    w = WIDE / 2

    def plank(at, turn, long, half):
        """A round-edged beam with its grain; at: its middle, long: half its length"""
        c, s = math.cos(turn), math.sin(turn)
        put = lambda outline: [(at[0] + p * c - q * s, at[1] + p * s + q * c) for p, q in outline]
        return [plate(PINE, put(rect(-long, long, -half, half)), 0, 30, 16),
                *(painted(look, put(disc(u, 0, a, b, 20)), 33 + 3 * k) for u, size in ((0, 1), (-long * 0.74, 0.42), (long * 0.74, 0.42))
                  for k, (look, a, b) in enumerate(((PINE_DARK, long * 0.5 * size, half * 0.7), (PINE_LIGHT, long * 0.46 * size, half * 0.54),
                                                    (PINE, long * 0.36 * size, half * 0.34), (PINE_LIGHT, long * 0.28 * size, half * 0.14))))]
    blue = [painted(DOOR_BLUE_DARK, rect(-w + 8, w - 8, 236, 262), 4), painted(DOOR_BLUE_DARK, rect(-w + 8, w - 8, 752, 780), 4),
            painted(ICE, rect(250, 330, 262, 700), 4), painted(ICE_LIGHT, rect(284, 306, 262, 660), 7),
            painted(DOOR_BLUE_DARK, rect(-w + 8, -w + 40, 236, 780), 6)]
    return whole_door(0xCCCC2F28, [block(DOOR_BLUE, (6, WIDE - 6), (100, 920), (-60, 60), 14),
                                   *(block(PINE, (4, WIDE - 4), v, (-72, 72), 14) for v in ((4, 240), (778, 1014))),
                                   *on_door([*blue, *plank((0, 510), 0.76, 420, 84), *plank((0, 122), 0, w - 6, 116), *plank((0, 896), 0, w - 6, 116)])])


def whole_door(mesh, pieces):
    return {"whole": part(mesh, MIDDLE, pieces, turn=((0.025, 1, 0), (-0.999, 0.025, -0.025), (0.025, -0.001, -1)))}


MODELS = {"pillar of the mountains": mountains, "pillar of the coast": coast, "pillar of the desert": desert, "pillar of the fields": fields,
          "pillar of the plains": plains, "pillar of the moon": moon, "pillar of the jungle": jungle, "pillar of the wood": wood,
          "pillar of the ruins": standing, "gateway of the ruins": gateway, "broken pillars": broken, "metal door": metal_door,
          "stone door": stone_door, "wooden door": wooden_door}
