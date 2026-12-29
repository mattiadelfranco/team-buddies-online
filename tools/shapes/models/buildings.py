"""Houses, a mill, a tent, the hall where the mechs are built. A building is rows of stone with round edges, a roof, and windows and doors on its walls (building_parts).

The six houses, the post office are one plan: the walls, a door and a window on the right side, a window at each end, bare at the left.
"""
import math

from shapes.building_parts import (arch, arch_stones, bar, bricks, chimney, courses, dark, doorway, facing, framed, glints, inner, loft, on_wall, plate, roof,
                                   seam, sheet, stone, stretched, tapered, thick_line, window)
from shapes.nature_parts import at_height, round_thing, side, wrapped
from shapes.palette import (BLUE_ROOF, BLUE_TRIM, BLUE_WALL, CAP, CARAMEL, CARAMEL_LIGHT, CARAMEL_WARM, CHERRY, CHERRY_LIGHT, CREAM_STONE, DOG_ROOF,
                            DOG_ROOF_DARK, EYE, FARM_GLASS, FARM_PANE, FARM_RIB, FARM_ROOF, FARM_STONE, FARM_TOP, FARM_WALL, WINDOW_GLASS, GOLD_TRIM,
                            GREEN_ROOF, GREEN_WALL, GREY_DOOR, GREY_ROOF, GREY_WALL, HANGAR_BLUE, HANGAR_FLOOR, ICING, ICING_EDGE, MECH_DOOR, MECH_YELLOW, HOLE,
                            INK, MILL_BROWN, MILL_CREAM, MILL_GREEN, MILL_LIGHT, MILL_WALL, MILL_YELLOW, MINT_STONE, OCHRE_ROOF, PALE_ROOF, PALE_STONE, PAPER,
                            PINK_STONE, PLANK, RED_WALL, SEA_WALL, SPONGE, SPONGE_DARK, SPONGE_SPOT, STRAW_ROOF, STRAW_TRIM, TAN_ROOF, TENT_BLUE, TENT_DARK,
                            TENT_RED, TENT_TRIM, TIN, TIN_DARK, TIN_LIGHT, YELLOW_ROOF, YELLOW_SIGN, YELLOW_TRIM, flat)
from shapes.scenery_parts import ball, bent, creased, disc, patch, swept
from shapes.solid import MIDDLE, norm, part, rect, rod, slab, turned_on

STRAIGHT = ((0, 1, 0), (-1, 0, 0), (0, 0, -1))         # how the meshes lie: straight,
UPRIGHT = ((0, 1, 0.025), (-1, 0, 0), (0, 0.025, -1))  # or they lean a little
SIDEWAYS = ((0.025, 1, 0), (-0.999, 0.025, -0.025), (0.025, -0.001, -1))


def whole(name, mesh, pieces, turn=STRAIGHT):
    return {name: part(mesh, MIDDLE, pieces, turn=turn)}


# ---------------------------------------------------------------- the town's houses
OVER = [(442, 570), (281, 782), (0, 962), (-281, 782), (-442, 570)]  # the line of a house's roof, seen from its end


def walls(wall, foot):
    return [stone(foot, (-388, 388), (0, 128), (-480, 484)), *courses(wall, (-384, 384), (-476, 480), 134, 570, 3)]


def open_roof(look, wall):
    """One that one sees below at the ends: the wall goes up into it in a point"""
    half = lambda y: (900 - y) * 0.98             # how wide the gable is so high
    planks = [(566, 660), (672, 764), (776, 850)]
    gable = [slab(flat(INK), "z", [(half(560), 560), (half(860), 860), (-half(860), 860), (-half(560), 560)], -462, 466),
             *(slab(wall, "z", [(half(a), a), (half(b), b), (-half(b), b), (-half(a), a)], -474, 478, 10, steps=2) for a, b in planks)]
    return [roof(look, [*OVER, (-296, 570), (0, 806), (296, 570)], (-551, 551)), *gable]


def closed_roof(look):
    return [roof(look, OVER, (-551, 551))]


def stone_door(stones, inside=None, slot=None):
    """An arch of stones; behind it dark, or a door with a small window or a slot"""
    pieces = [*arch_stones(stones, -172, 116, 318, 96, 3, 5), doorway(arch(-172, 118, 0, 318), HOLE, 12)]
    if inside:
        pieces.append(plate(inside, arch(-172, 104, 0, 318), 2, 20, 5))
        if slot:
            pieces.append(plate(flat(HOLE), [(-216, 226), (-128, 226), (-128, 262), (-216, 262)], 12, 26))
        else:
            pieces.append(plate(flat(HOLE), arch(-172, 58, 240, 318), 12, 26))
    return pieces


def porch(look, inside=None):
    """Two round posts under a beam"""
    pieces = [doorway([(-430, 0), (60, 0), (60, 436), (-430, 436)]), bar(look, (-436, 66), (448, 560), (0, 26), 9)]
    for u in (-356, -14):
        pieces += [rod(look, (u, 40, 0), (u, 400, 0), 38, 4, 14), bar(look, (u - 54, u + 54), (0, 46), (0, 48), 8), bar(look, (u - 54, u + 54), (394, 438), (0, 48), 8)]
    if inside:
        pieces.append(bar(inside, (-284, -86), (0, 420), (2, 16)))
        pieces += [plate(flat(look_), [(a, c), (b, c), (b, d), (a, d)], 12, 20) for look_, c, d in ((HOLE, 226, 368), (inside._replace(rgb=tuple(round(x * 0.76) for x in inside.rgb)), 50, 186)) for a, b in ((-258, -202), (-168, -112))]
    return pieces


def house(mesh, wall, foot, frame, door, end, side, over, more=()):
    """end, side: the bars of the windows at the ends and beside the door (window's across and up)"""
    pieces = [*walls(wall, foot), *over, *more]
    for where, far in (("ahead", 480), ("back", 476)):
        if end == PAIR:                          # two windows, a plank between them
            pieces += on_wall(where, far, [q for u in ((-290, -56), (56, 290)) for q in window(frame, u, (166, 424), (300,), (sum(u) / 2,), 11)])
        else:
            pieces += on_wall(where, far, window(frame, (-274, 274), (166, 424), *end))
    return whole("house", mesh, pieces + on_wall("right", 384, [*door, *window(frame, (136, 402), (166, 424), *side)]))


CROSS = (300,), (0,)                       # one bar across and one up,
SMALL_CROSS = (300,), (269,)
LOW_BAR = (274,), ()
PAIR = None, None


def squat_chimney(look):
    """One on the right side of the roof: wide where it comes out, a small one on it"""
    return [*bricks(look, (56, 290), (142, 374), 700, 920, 2), *chimney(look, (113, 232), (203, 322), 912, 1008, 1, across=1)]


def tall_chimney(look):
    return [*bricks(look, (-122, 122), (132, 378), 780, 1096, 4), *chimney(look, (-60, 60), (198, 318), 1090, 1178, 2, across=1)]


def upper_floor(wall, foot, frame, over):
    """A second floor on the back half, three windows long, under a roof of its own"""
    pieces = [stone(foot, (-262, 262), (800, 900), (-532, -14)), stone(wall, (-256, 256), (896, 1168), (-526, -20), 14)]
    panes = lambda count, half: [q for k in range(count) for q in window(frame, tuple(half * (2 * (k + e) / count - 1) + (18 if e == 0 else -18) for e in (0, 1)), (940, 1112), (1030,), (), 9)]
    pieces += on_wall("back", 526, panes(2, 226)) + on_wall("ahead", -20, panes(2, 226))
    for side in ("right", "left"):
        pieces += [p.moved(z=-273) for p in on_wall(side, 256, panes(3, 222))]
    return [*pieces, roof(over, [(286, 1160), (0, 1341), (-286, 1160)], (-551, 6), 0, 24)]


def big_chimney(look):
    return chimney(look, (-125, 125), (129, 381), 800, 1096, 2, 0.38, 1)


def post_office():
    sign = [stone(RED_WALL, (422, 669), (590, 782), (-32, 32), 16, "z")]
    letter = [bar(PAPER, (-86, 86), (628, 744), (0, 10), 4), plate(flat(EYE), [(-80, 738), (-68, 738), (0, 688), (68, 738), (80, 738), (0, 676)], 8, 14)]
    sign += [p.moved(x=546) for side in ("ahead", "back") for p in on_wall(side, 32, letter)]
    return house(0x48BE4080, RED_WALL, PALE_STONE, YELLOW_TRIM, stone_door(YELLOW_TRIM, GREY_DOOR, True), CROSS, SMALL_CROSS, open_roof(YELLOW_ROOF, RED_WALL), [*tall_chimney(PALE_STONE), *sign])


# ---------------------------------------------------------------- the church
def church():
    pieces = [stone(CREAM_STONE, (-388, 388), (0, 112), (-484, 490)), *courses(SEA_WALL, (-384, 384), (-480, 486), 112, 570, 4), roof(OCHRE_ROOF, OVER, (-537, 570))]
    cross = [doorway(arch(0, 176, 130, 340), WINDOW_GLASS), bar(YELLOW_TRIM, (-150, 150), (278, 320), (0, 18)), bar(YELLOW_TRIM, (-21, 21), (136, 492), (0, 18))]
    for where, far in (("right", 384), ("left", 384), ("ahead", 486)):
        pieces += on_wall(where, far, cross)
    pieces += on_wall("back", 480, [doorway(arch(0, 220, 0, 290)), *arch_stones(YELLOW_TRIM, 0, 216, 290, 116, 3, 7)])
    # the tower, its middle a little behind the building's
    z = -216
    tower = [stone(CREAM_STONE, (-236, 236), (740, 850), (-236, 236)), *courses(SEA_WALL, (-229, 229), (-229, 229), 850, 1258, 4)]
    hand = [plate(flat(EYE), [(-16, 1010), (16, 1010), (16, 1090), (50, 1090), (0, 1140), (-50, 1090), (-16, 1090)], 10, 18), turned_on(flat(EYE), "z", (0, 1016, 0), [(10, 34), (18, 34)], 0, 14)]
    for side in ("right", "left", "ahead", "back"):
        tower += on_wall(side, 229, [turned_on(PAPER._replace(rgb=(232, 228, 196)), "z", (0, 1058, 0), [(0, 156), (14, 156)], 5, 24), *hand])
    wide = lambda y: 246 * (1604 - y) / 354       # the pyramid's side so high
    tier = lambda look, a, b, off=0: tapered(look, [(y, -wide(y) + off, wide(y) - off, -wide(y) + off, wide(y) - off) for y in (a, b)], 10)
    cap = [tier(flat(INK), 1254, 1590, 9), *(tier(look, a, b) for look, a, b in ((YELLOW_TRIM, 1250, 1300), (CAP, 1312, 1400), (CAP, 1412, 1492), (CAP, 1504, 1601)))]
    slope = lambda u, y: (u, y, -wide(y))
    joints = [(0.0, 1312, 1400), (-0.45, 1412, 1492), (0.45, 1412, 1492)]
    way = (0, 237 / 426, -354 / 426)
    lines = [seam(INK, slope(share * wide(a), a), slope(share * wide(b), b), way, 12) for share, a, b in joints]
    cap += [p.turned("y", 90 * k) for k in range(4) for p in lines]
    return whole("church", 0xD9A82D23, pieces + [p.moved(z=z) for p in tower + cap], UPRIGHT)


# ---------------------------------------------------------------- the farm, the dog's house
def farm_roof():
    """It rises, steep at one end, to a ledge, then a little more; ribs run up it"""
    edge, ledge, top = (524, -436, 466, -516, 335), (728, -262, 292, -412, 322), (790, -196, 226, -330, 300)
    pieces = [tapered(FARM_ROOF, [edge, ledge], 20), tapered(flat(INK), [(712, -266, 296, -416, 325), (734, -266, 296, -416, 325)], 16), tapered(FARM_TOP, [(732, *ledge[1:]), top], 18)]
    for axis in (0, 1):                          # the ribs of the sides of x and of z
        for end in (0, 1):
            low, high = (([r[1 + 2 * axis + end]] + [r[3 - 2 * axis], r[4 - 2 * axis]], r[0]) for r in (edge, ledge))
            for k in range(1, 12):
                share = k / 12
                point = lambda row: (row[0][0], row[1], row[0][1] + (row[0][2] - row[0][1]) * share)
                a, b = ((p if axis == 0 else (p[2], p[1], p[0])) for p in (point(low), point(high)))
                run, rise = abs(low[0][0] - high[0][0]), high[1] - low[1]
                out = (1 if end else -1) * rise / math.hypot(run, rise), run / math.hypot(run, rise)
                pieces.append(seam(FARM_RIB, a, b, (out[0], out[1], 0) if axis == 0 else (0, out[1], out[0]), 11))
    return pieces


def farmhouse():
    pieces = [stone(FARM_WALL, (-376, 392), (0, 568), (-446, 320), 18)]
    for x in (-376, 392):                        # stones at the corners, long and short in turn
        for z in (-446, 320):
            for k in range(4):
                a, b = (150, 96) if k % 2 else (96, 150)
                inward = lambda at, long: (at - long, at + 14) if at > 0 else (at - 14, at + long)
                y = k * 134 + 4, k * 134 + 126
                pieces.append(stone(FARM_STONE, inward(x, a), y, inward(z, b), 24))
                sunk = lambda side, at: (side[0] - 9, side[1] - 9) if at > 0 else (side[0] + 9, side[1] + 9)  # shows on the wall around it, not outside
                pieces.append(dark(sunk(inward(x, a), x), inner(y, -9), sunk(inward(z, b), z)))
    pieces += [slab(FARM_ROOF, "y", [(464, -514), (464, 333), (-434, 333), (-434, -514)], 508, 530, 24, steps=2), *farm_roof()]
    for side in ("right", "left"):
        far = 392 if side == "right" else 376
        pieces += on_wall(side, far, [turned_on(flat(EYE), "z", (-60 if side == "right" else 60, 310, 0), [(0, 152), (7, 152)], 0, 24).each(lambda p: (p[0], 310 + (p[1] - 310) * 0.8, p[2]), lambda w: w),
                                      turned_on(flat(FARM_GLASS), "z", (-60 if side == "right" else 60, 310, 0), [(5, 138), (12, 138)], 0, 24).each(lambda p: (p[0], 310 + (p[1] - 310) * 0.8, p[2]), lambda w: w)])
    frame = [(-196, 0), (196, 0), (196, 330), (96, 436), (-96, 436), (-196, 330)]
    pieces += on_wall("back", 446, [plate(flat(EYE), [(u * 1.08, v * 1.03) for u, v in frame], 0, 10), plate(FARM_STONE, frame, 4, 26, 8), plate(flat(PALE_STONE), [(-90, 40), (90, 40), (90, 190), (-90, 190)], 20, 32),
                                    plate(flat(FARM_PANE), arch(0, 90, 212, 262), 20, 32)])
    rows = [(0, 128, (-276, -93, 93, 270)), (134, 262, (-276, -7, 270)), (268, 392, (-270, -93, 93, 266)), (398, 488, (-176, 6, 188))]
    stack = [stone(FARM_STONE, (a + 6, b - 6), (low + 3, high - 3), (312, 512), 26) for low, high, at in rows for a, b in zip(at, at[1:])]
    stack += [dark((-264, 258), (0, 382), (300, 502)), dark((-166, 178), (380, 478), (300, 502)), *chimney(FARM_STONE, (-88, 112), (316, 512), 490, 904, 3, 0.4)]
    return whole("house", 0xD98D4F42, pieces + stack, SIDEWAYS)


def doghouse():
    pieces = courses(PLANK, (-222, 222), (-277, 277), 0, 330, 4, 9)
    pieces.append(slab(PLANK, "z", [(214, 330), (0, 512), (-214, 330)], -272, 272, 6, steps=2))
    line = [(255, 336), (0, 556), (-255, 336)]
    pieces.append(roof(DOG_ROOF, line, (-319, 319), 58, 14))
    for z in (-226, -112, 2, 116, 230):          # the gaps between its boards
        pieces.append(slab(flat(DOG_ROOF_DARK), "z", [(x, y + 5) for x, y in line] + [(x, y - 20) for x, y in line[::-1]], z - 9, z + 9))
    return whole("house", 0x7C357997, pieces + on_wall("back", 277, [plate(flat(DOG_ROOF_DARK), arch(0, 140, 0, 142), 0, 8), doorway(arch(0, 126, 0, 142), HOLE, 14)]))


# ---------------------------------------------------------------- the mill
MILL = side([(0, 492), (1230, 516), (1500, 330), (1601, 60)], 60, 2)
MILL_MIDDLE = (18, 0, 24)


def mill_window(low):
    """An arch in yellow, a bar across, a sill"""
    top = low + 330
    pane = [plate(flat(INK), arch(0, 136, low, top), -40, 4), plate(MILL_YELLOW, arch(0, 124, low, top), -40, 12, 6), plate(flat(WINDOW_GLASS), arch(0, 92, low, top), 0, 18)]
    return [*pane, *(p.moved(z=14) for p in glints(0, low + 190, 170, 300)), bar(MILL_BROWN, (-96, 96), (low + 176, low + 206), (0, 28)), *framed(MILL_CREAM, (-158, 158), (low - 66, low), 46)]


def mill():
    band = lambda look, a, b: wrapped(flat(look), MILL_MIDDLE, MILL, lambda _: at_height(MILL, a), lambda _: at_height(MILL, b), 5, 24)
    pieces = [round_thing(MILL_WALL, MILL_MIDDLE, MILL, 24)]
    for y in (320, 912):
        pieces += [band(MILL_GREEN, y, y + 36), band(MILL_LIGHT, y - 28, y)]
    for way, low in (((-300, 420), 120), ((500, 100), 120), ((420, -295), 680), ((-510, 80), 680)):
        pieces += facing(way, 494 if low < 200 else 504, mill_window(low), (18, 24))
    door = [plate(flat(INK), arch(0, 212, 0, 376), -50, 6), plate(MILL_CREAM, arch(0, 200, 0, 376), -50, 22, 12), plate(flat(MILL_GREEN), arch(0, 150, 60, 376), 14, 26), plate(flat(INK), arch(0, 100, 60, 330), 14, 30),
            plate(MILL_YELLOW, arch(0, 84, 60, 330), 14, 40, 6), bar(EYE, (-34, 34), (212, 242), (36, 46), 3), *framed(MILL_CREAM, (-214, 214), (0, 64), 58)]
    return pieces + facing((0, -1), 492, door, (18, 24))


def sails():
    """Four broad blades in a cross, yellow in their middle on both faces"""
    x, y, tilt = 6, 1076, math.pi / 4
    blade = lambda near, end, a, b, turn: [(x + r * math.cos(t + turn) + l * math.cos(turn), y + r * math.sin(t + turn) + l * math.sin(turn))
                                           for l, r, first in ((end, b, -math.pi / 2), (near, a, math.pi / 2)) for k in range(9) for t in (first + math.pi * k / 8,)]
    pieces = []
    for k in range(4):
        turn = tilt + math.pi / 2 * k
        across = lambda l, half, wide: [(x + math.cos(turn) * (l + a) - math.sin(turn) * b, y + math.sin(turn) * (l + a) + math.cos(turn) * b) for a, b in ((-wide, -half), (wide, -half), (wide, half), (-wide, half))]
        pieces += [slab(MILL_CREAM, "z", blade(190, 706, 130, 200, turn), -564, -520, 14, steps=2), slab(flat(MILL_GREEN), "z", blade(260, 700, 104, 154, turn), -567, -517),
                   slab(flat(MILL_CREAM), "z", blade(260, 700, 90, 138, turn), -569, -515), slab(flat(INK), "z", blade(290, 694, 84, 118, turn), -571, -513), slab(flat(MILL_YELLOW), "z", blade(290, 694, 72, 104, turn), -574, -510)]
        pieces += [slab(flat(look), "z", across(l, 84, 16), -577, -507) for look, l in ((MILL_LIGHT, 380), (MILL_BROWN, 440), (MILL_LIGHT, 560), (MILL_BROWN, 620))]
    ring = lambda look, r, out: turned_on(look, "z", (x, y, -542), [(-out, r), (out, r)], 6, 24)
    return pieces + [ring(flat(INK), 250, 36), ring(MILL_CREAM, 236, 46), ring(flat(INK), 140, 50), ring(MILL_YELLOW, 122, 56)]


def windmill():
    return {"house": part(0x2C6ABCA1, MIDDLE, mill(), turn=SIDEWAYS), "sails": part(0x9EB18FEF, (0, 1066, -289), sails(), turn=SIDEWAYS)}


# ---------------------------------------------------------------- the tent
def tent():
    out = lambda y: 413 - 57 * y / 250 if y < 250 else 356
    square = lambda look, rows, r=10: tapered(look, [(y, -w, w, -w, w) for y, w in rows], r)
    pieces = [square(TENT_BLUE, [(0, 413), (250, 356), (500, 360)]), square(flat(TENT_DARK), [(160, out(160) + 4), (186, out(186) + 4)]),
              square(TENT_RED, [(486, 392), (590, 310), (664, 164), (805, 8)], 20), square(TENT_RED, [(470, 392), (490, 392)], 12)]
    for side_ in ("right", "left", "ahead", "back"):  # what hangs from the roof's edge, in bows
        bows_ = [arch(0, 34, 0, 26, 6) for _ in range(11)]
        pieces += on_wall(side_, 372, [plate(TENT_TRIM, [((k - 5) * 71 + u, 484 - v) for u, v in bow], 0, 18) for k, bow in enumerate(bows_)])
    way = lambda y: norm((0, 57 / 250, 1)) if y < 250 else (0, 0, 1)
    edge = [(268, 0), (190, 60), (120, 150), (66, 250), (22, 350), (0, 440)]  # the opening's, from the ground up
    for (u, v), (s, t) in zip(edge, edge[1:]):
        w = way((v + t) / 2)
        pieces.append(sheet(HOLE, [(-u, v, out(v)), (u, v, out(v)), (s, t, out(t)), (-s, t, out(t))][:4 if s else 3], w, 5))
    folds = [edge, [(360, 90), (230, 100), (140, 190), (70, 300), (10, 440)], [(330, 268), (270, 236), (200, 262), (90, 360), (14, 446)], [(376, 8), (350, 130), (330, 272)]]
    for line in folds:
        for (u, v), (s, t) in zip(line, line[1:]):
            for side_ in (1, -1):
                pieces.append(seam(INK, (u * side_, v, out(v)), (s * side_, t, out(t)), way((v + t) / 2), 11, 8))
    return whole("tent", 0x1E2AD16F, pieces, UPRIGHT)


def bow_of(half, low, high, count=8):
    """A flat bow over the middle, from its right to its left"""
    return [(half * math.cos(math.pi * k / count), low + (high - low) * math.sin(math.pi * k / count) ** 1.15) for k in range(count + 1)]


def chevrons(u, low, high, tall=156, first=0):
    """Yellow and black arrows down a strip whose middle is u[0]; u[1]: how far it goes to one side"""
    a, b = u
    dip = abs(b - a) * 0.7
    pieces = [plate(flat(INK), [(min(a, b), low), (max(a, b), low), (max(a, b), high), (min(a, b), high)], 0, 4)]
    v = low - dip + first
    while v < high:
        cut = lambda p: (p[0], min(max(p[1], low), high))
        line = [cut(p) for p in ((a, v), (b, v + dip), (b, v + dip + tall / 2), (a, v + tall / 2))]
        line = [p for p, q in zip(line, line[1:] + line[:1]) if math.dist(p, q) > 0.5]
        if len(line) > 2:
            pieces.append(plate(flat(YELLOW_SIGN), line, 0, 8))
        v += tall
    return pieces


def hangar_door(look, way):
    """The half on the side of x above 0 (way 1) or below"""
    a, b = sorted((0, 448 * way))
    front = chevrons((0, -110 * way), 6, 798)    # on_wall turns what is on the right to the left
    return [stone(look, (a, b), (0, 803), (647, 662), 5, "z"), *on_wall("ahead", 660, front), *on_wall("back", -649, chevrons((0, 110 * way), 6, 798))]


def hangar_roof(way):
    arc = [(x, y) for x, y in bow_of(576, 860, 1088, 10) if x > -1]
    outline = [(x * way, y) for x, y in arc]
    pieces = [slab(TIN, "z", thick_line(outline, 26 * way), -484, 535, 6, steps=2)]
    for (x, y), (t, h) in zip(outline, outline[1:]):
        out = norm((abs(h - y) * way, abs(t - x), 0))
        if abs(t) > 1:
            pieces += [seam(look, (x + (t - x) * s, y + (h - y) * s, -478), (x + (t - x) * s, y + (h - y) * s, 529), out, w, 3) for look, s, w in ((TIN_DARK, 0.3, 16), (TIN_LIGHT, 0.62, 14))]
    y, h = arc[-1][1], arc[-2][1]
    out = norm(((y - h) * way, arc[-2][0], 0))
    wide = arc[-2][0]
    on = lambda x, z: (x * way, y + (h - y) * x / wide, z)
    pieces.append(sheet(INK, [on(0, -478), on(wide, -478), on(wide, 529), on(0, 529)], out, 4))
    for z in range(-478, 340, 200):
        pieces.append(sheet(YELLOW_SIGN, [on(0, z), on(wide, z + 90), on(wide, min(z + 190, 529)), on(0, z + 100)], out, 7))
    return pieces


def hangar_walls(look):
    """Its front and its back, higher in a bow, and lower sides between them; a pale band goes around it all"""
    shoulder = [(896, 0), (896, 872), (640, 872), *bow_of(590, 872, 1097, 10), (-640, 872), (-896, 872), (-896, 0)]
    band = lambda u: [bar(flat(INK), u, (152, 384), (0, 5), 0), bar(TIN_LIGHT, u, (168, 368), (0, 9), 3)]
    pieces = [slab(look, "z", shoulder + [(-452, 0), (-452, 806), (452, 806), (452, 0)], 500, 790, 24, steps=2), slab(look, "z", shoulder, -764, -490, 24, steps=2),
              slab(flat(HANGAR_FLOOR), "y", rect(-600, 600, -500, 780), 0, 6)]
    pieces += on_wall("ahead", 790, [*band((-890, -456)), *band((456, 890)), *(bar(flat(INK), u, (0, 806), (0, 5), 0) for u in ((-470, -446), (446, 470)))])
    pieces += on_wall("back", 764, band((-890, 890)))
    for way, where in ((1, "right"), (-1, "left")):
        seen = lambda u: u if way > 0 else (-u[1], -u[0])
        pieces.append(stone(look, tuple(sorted((590 * way, 806 * way))), (0, 862), (-500, 510), 18))
        pieces += on_wall(where, 806, band(seen((-488, 500)))) + on_wall(where, 896, band(seen((-758, -496))) + band(seen((506, 784))))
    return pieces


def hangar():
    """The planes' own: the two halves of its door and of its roof open, so each is a part"""
    piece = lambda mesh, at, pieces: part(mesh, at, pieces, turn=UPRIGHT)
    return {"right door": piece(0x9F9CF236, (448, 0, 647), hangar_door(HANGAR_BLUE, 1)),
            "left door": piece(0x8F898B1C, (-448, 0, 647), hangar_door(HANGAR_BLUE, -1)), "left roof": piece(0x7E8EE7C5, MIDDLE, hangar_roof(-1)),
            "right roof": piece(0x0D37F719, MIDDLE, hangar_roof(1)), "walls": piece(0xB3D07F30, MIDDLE, hangar_walls(HANGAR_BLUE))}


# ---------------------------------------------------------------- the house of cake
CAKE = [(0, 528), (250, 520), (440, 506), (640, 562), (672, 572)]      # its side: how high, how far out a corner is
WALLS = [30 + 60 * k for k in range(6)]                                # which way they look, in degrees from its right


def cake_wall(turn, pieces):
    """What lies on one of the six walls, which lean in and out again: made on an upright one, brought to where the wall is"""
    flat_side = math.cos(math.pi / 6)

    def far(y):
        a, b = next((a, b) for a, b in zip(CAKE, CAKE[1:]) if y <= b[0] or b is CAKE[-1])
        return (a[1] + (b[1] - a[1]) * (y - a[0]) / (b[0] - a[0])) * flat_side
    leaned = [bent(creased(p, [y for y, _ in CAKE[1:-1]]), lambda q: (q[0], q[1], q[2] + far(q[1]))) for p in pieces]
    return facing((math.cos(math.radians(turn)), math.sin(math.radians(turn))), 0, leaned)


def drip(u, half, low, rim=ICING_EDGE):
    """Icing that has run down the wall and stopped in a drop"""
    tongue = lambda r, by: [(u - r, 676), (u - r, low + r - by),
                            *((u - r * math.cos(math.pi * k / 6), low + r - by - r * math.sin(math.pi * k / 6)) for k in range(1, 6)), (u + r, low + r - by),
                            (u + r, 676)]
    return [slab(rim, "z", tongue(half, 0), -8, 16, 8, 1, 1), plate(flat(ICING), tongue(half * 0.62, -half * 0.38), 10, 21)]


def crumbs(*spots):
    """Dark spots in the cake: (u, v, half as wide, half as tall)"""
    return [plate(flat(SPONGE_SPOT), disc(u, v, w, h, 12), 0, 6) for u, v, w, h in spots]


def cake_door():
    """Biscuits on both sides of a dark opening, icing that hangs into it, more of it on the ground"""
    pieces = [plate(flat(SPONGE_DARK), rect(-262, 262, 2, 664), 0, 5),
              plate(flat(HOLE), [(-142, 0), (142, 0), (150, 440), (72, 474), (-72, 474), (-150, 440)], 0, 10)]
    for way in (-1, 1):
        pieces += [slab(ICING, "z", rect(*sorted((way * 160, way * 246)), v, v + 92), -10, 24, 10, 16, 1) for v in (6, 110, 214, 318)]
        pieces += [plate(flat(ICING), disc(way * 190, 498, 48, 42, 14), 0, 12), plate(flat(ICING), disc(way * 118, 548, 15, 14, 10), 0, 12)]
    heart = lambda by: [(-128 + by, 676), (-34 + by, 566), (-34 + by, 420), (-62 + by, 376), (-36 + by, 318 + by), (0, 304 + by), (36 - by, 318 + by),
                        (62 - by, 376), (34 - by, 420), (34 - by, 566), (128 - by, 676)]
    pile = lambda by: [(-66 + by * 1.6, 0), (66 - by * 1.6, 0), (0, 142 - by * 2)]
    pieces += [slab(ICING_EDGE, "z", heart(0), -8, 26, 9, 16, 2), plate(flat(ICING), heart(15), 0, 32), slab(ICING_EDGE, "z", pile(0), -8, 20, 5, 8, 2),
               plate(flat(ICING), pile(12), 0, 25)]
    return pieces + drip(-206, 48, 500) + drip(206, 48, 500)


def ginger_house():
    corners = lambda r: [(r * math.cos(math.radians(60 * k)), r * math.sin(math.radians(60 * k))) for k in range(6)]
    pieces = [loft(SPONGE, [(y, corners(r)) for y, r in CAKE], 40, 3)]
    WAYS = ((((-196, 36, 422), (-104, 26, 560), (-20, 42, 500), (84, 30, 556), (186, 40, 462)),
             ((-150, 176, 44, 62), (-54, 86, 26, 30), (-20, 250, 22, 26), (72, 150, 54, 50), (196, 268, 30, 60), (176, 66, 24, 30))),
            (((-206, 34, 540), (-116, 44, 398), (0, 30, 566), (98, 36, 520), (196, 34, 552)),
             ((-186, 120, 32, 54), (-84, 240, 36, 44), (10, 110, 46, 40), (108, 230, 24, 26), (176, 128, 40, 60), (72, 52, 20, 18))))
    for n, turn in enumerate(WALLS):
        if turn == 270:
            pieces += cake_wall(turn, cake_door())
            continue
        drips, spots = WAYS[n % 2]
        shade = [(-252, 676), (-252, 520), *((u, 500 + 26 * (k % 2)) for k, u in enumerate(range(-200, 240, 50))), (252, 520), (252, 676)]
        pieces += cake_wall(turn, [plate(flat(SPONGE_DARK), shade, 0, 3), *crumbs(*spots), *(q for d in drips for q in drip(*d))])
    # the roof of caramel, lighter towards its edge, a strip of cream over its middle, the cherry
    pieces += [loft(CARAMEL_LIGHT, [(652, corners(588)), (672, corners(606)), (700, corners(596)), (752, corners(516))], 50, 3),
               loft(flat(CARAMEL_WARM), [(700, corners(560)), (755, corners(518)), (795, corners(446))], 50, 3),
               loft(flat(CARAMEL), [(740, corners(500)), (798, corners(448)), (868, corners(300)), (888, corners(236))], 50, 3)]
    over = lambda z: 700 + 196 * (1 - (abs(z) / 526) ** 2.6)
    strips = [(-540, 14), (-420, 92), (-300, 140), (-150, 140), (0, 140), (150, 140), (300, 140), (420, 92), (540, 14)]
    pieces.append(swept(ICING, [(-1, 0), (1, 0), (0.7, 0.72), (0, 1), (-0.7, 0.72)], [(z, w, over(z) - 22, 52 + w * 0.12) for z, w in strips], 0.25))
    cherry = lambda turn, up, lift=0.0: ((math.sin(turn) * math.cos(up) * (158 + lift), 884 + math.sin(up) * (117 + lift),
                                          math.cos(turn) * math.cos(up) * (158 + lift)),
                                         (math.sin(turn) * math.cos(up), math.sin(up), math.cos(turn) * math.cos(up)))
    glint = lambda t, u: cherry(t, u, 3)
    pieces += [ball(CHERRY, MIDDLE, 1, 28).each(lambda p: (p[0] * 158, 884 + p[1] * 117, p[2] * 158), lambda n: n),
               patch(flat(CHERRY_LIGHT), glint, (2.5, 3.5), (0.62, 0.95), 6), patch(flat(CHERRY_LIGHT), glint, (2.1, 2.3), (0.62, 0.8), 2)]
    return whole("house of cake", 0x351B52E2, pieces, UPRIGHT)


# ---------------------------------------------------------------- where the mechs are built
def mech_building():
    return whole("building", 0x3C6D8140, stretched([*hangar_walls(MECH_YELLOW), *hangar_door(MECH_DOOR, 1), *hangar_door(MECH_DOOR, -1), *hangar_roof(1), *hangar_roof(-1)], 0.857, 1.18, 0.846), UPRIGHT)


def leaning_pillar(x, z, high, lean):
    """What is left of a corner: x, z from where to where on the ground; lean: how far aside its top is"""
    at = lambda y, grow=0: (y, x[0] + lean[0] * y / high - grow, x[1] + lean[0] * y / high + grow, z[0] + lean[1] * y / high - grow, z[1] + lean[1] * y / high + grow)
    band = high * 0.3, high * 0.68
    return [tapered(MECH_YELLOW, [at(0), at(high)], 22), tapered(flat(INK), [at(band[0] - 14, 4), at(band[1] + 14, 4)], 22), tapered(flat(TIN_LIGHT), [at(band[0], 8), at(band[1], 8)], 22)]


def broken_mech_building():
    """Its four corners lean, one side has fallen in, the halves of the roof lie across"""
    pieces = [*leaning_pillar((400, 740), (-660, -350), 480, (60, -50)), *leaning_pillar((-740, -430), (-660, -340), 490, (-50, -60)), *leaning_pillar((440, 760), (340, 640), 330, (0, 10)), *leaning_pillar((-790, -500), (350, 640), 320, (-70, 60)),
              slab(MECH_YELLOW, "z", [(-520, 0), (-500, 270), (-60, 250), (240, 20), (240, 0)], -330, 330, 20, steps=2)]
    fallen = lambda way: [p.moved(0, -855, 0) for p in stretched(hangar_roof(way), 0.8, 1, 0.68)]
    pieces += [p.turned("x", -20).turned("z", -6).moved(110, 170, -20) for p in fallen(1)] + [p.turned("y", -90).turned("z", -17).moved(-150, 270, 130) for p in fallen(-1)]
    return whole("ruin", 0x434461F6, pieces, UPRIGHT)


MODELS = {
    "house 1": lambda: house(0xDEC731A5, GREEN_WALL, PINK_STONE, BLUE_TRIM, porch(PINK_STONE, BLUE_TRIM), CROSS, SMALL_CROSS, open_roof(BLUE_ROOF, GREEN_WALL)),
    "house 2": lambda: house(0x8A90CF74, GREEN_WALL, PINK_STONE, BLUE_TRIM, stone_door(BLUE_TRIM), CROSS, LOW_BAR, closed_roof(PALE_ROOF), squat_chimney(PINK_STONE)),
    "house 3": lambda: house(0x3E5E84AA, GREEN_WALL, PINK_STONE, BLUE_TRIM, porch(PINK_STONE), PAIR, SMALL_CROSS, closed_roof(GREEN_ROOF),
                             [*upper_floor(GREEN_WALL, PINK_STONE, BLUE_TRIM, GREEN_ROOF), *big_chimney(PINK_STONE)]),
    "house 8": lambda: house(0x79C9E7F8, BLUE_WALL, PALE_STONE, GOLD_TRIM, stone_door(GOLD_TRIM, GREY_DOOR), LOW_BAR, LOW_BAR, open_roof(TAN_ROOF, BLUE_WALL), tall_chimney(PALE_STONE)),
    "house 10": lambda: house(0x81ED898F, GREY_WALL, MINT_STONE, STRAW_TRIM, stone_door(STRAW_TRIM), CROSS, LOW_BAR, closed_roof(STRAW_ROOF), squat_chimney(MINT_STONE)),
    "house 11": lambda: house(0x627EB496, GREY_WALL, MINT_STONE, STRAW_TRIM, porch(MINT_STONE), PAIR, SMALL_CROSS, closed_roof(GREY_ROOF),
                              [*upper_floor(GREY_WALL, MINT_STONE, STRAW_TRIM, GREY_ROOF), *big_chimney(MINT_STONE)]),
    "post office": post_office,
    "church": church,
    "farmhouse": farmhouse,
    "doghouse": doghouse,
    "windmill": windmill,
    "tent": tent,
    "hangar": hangar,
    "house of cake": ginger_house,
    "mechs' building": mech_building,
    "mechs' building, broken": broken_mech_building,
}
