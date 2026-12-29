"""Furniture and small things: the original's simple shape and parts, with round edges. What has a drawing that a shape of plain
colours would lose (the scientist, the generator, the charger) is not here: it keeps the disc's shape and our picture on it."""
import math
from shapes.palette import (BIN_BLUE, BLACK, BONE, BOOT_BLUE, CARROTS, CLAMP, COAL, CONCRETE, FISH, GLASS_BLUE, GOLD, GREY, HULL, LINE,
                            IRON_SHEET, LEAF, LIGHTNING, MACHINE_BLUE, NIGHT_BLUE, PALE, PANEL, PAPER_WHITE, TROUGH_PLANK, PLANK_DARK, PLANK_LIGHT,
                            POST_BROWN, POST_WHITE, SIGN_BLUE, SIGN_RED, SKULL, SKULL_SHADE, SLATE_NIGHT, TEAM, TEAM_DARK, TIMBER,
                            TIMBER_DARK, TIMBER_PALE, flat)
from shapes.scenery_parts import STANDING, all_round, ball, bent, box, disc, long_slab, narrowed, pillar, swept, through
from shapes.solid import MIDDLE, block, both, norm, part, rect, rod, slab, turned_on
from shapes.vehicle_parts import wheel


def whole(mesh, pieces, turn=STANDING):
    """A thing that is one mesh"""
    return {"whole": part(mesh, MIDDLE, pieces, turn=turn)}


def painted(look, outline, face, out=3, corner=0, deep=8):
    """An outline (x, y) painted on an upright side: face is how far ahead that side is, or behind where it is less than 0"""
    a, b = sorted((face + math.copysign(out, face), face - math.copysign(deep, face)))
    return slab(flat(look), "z", outline, a, b, 0, corner, 2)


def written(look, letters, at, size, face, out=4, wide=0.2):
    """Letters on an upright side, as one reads them who stands before it. letters: strokes [((u, v), (u, v))...], u to the right"""
    way = -1 if face > 0 else 1                  # who looks at the front has the model's right on the left
    pieces = []
    for (a, b), (c, d) in letters:
        l = math.dist((a, b), (c, d))
        du, dv = (c - a) / l * wide / 2, (d - b) / l * wide / 2
        ends = [(a - du - dv, b - dv + du), (a - du + dv, b - dv - du), (c + du + dv, d + dv - du), (c + du - dv, d + dv + du)]
        pieces.append(painted(look, [(at[0] + way * u * size, at[1] + v * size) for u, v in ends], face, out))
    return pieces


def letter(points, u=0):
    return [((a[0] + u, a[1]), (b[0] + u, b[1])) for a, b in zip(points, points[1:])]


LETTER_N = letter([(0, 0), (0, 1), (0.8, 0), (0.8, 1)])
LETTER_S = letter([(0, 0), (0.7, 0), (0.7, 0.5), (0, 0.5), (0, 1), (0.7, 1)])
LETTER_B = letter([(0, 0), (0, 1), (0.6, 1), (0.6, 0.55), (0, 0.5), (0.7, 0.5), (0.7, 0), (0, 0)])
LETTER_U = letter([(0, 1), (0, 0), (0.7, 0), (0.7, 1)])
NUMBER_2 = letter([(0, 1), (0.7, 1), (0.7, 0.5), (0, 0.5), (0, 0), (0.7, 0)])
shifted = lambda strokes, u: [((a + u, b), (c + u, d)) for (a, b), (c, d) in strokes]


# ---------------------------------------------------------------- signs
def bus_stop():
    middle, r = 1032, 238
    octagon = [(r * math.cos(math.tau * k / 8), middle + r * math.sin(math.tau * k / 8)) for k in range(8)]
    cap = [(162 * math.cos(math.radians(a)), 162 * math.sin(math.radians(a))) for a in range(41, 140, 14)]
    pieces = [block(POST_WHITE, (-43, 43), (0, 840), (-26, 26), 10), slab(POST_WHITE, "z", octagon, -42, 42, 12, 14)]
    for face in (-42, 42):
        pieces += [painted(LINE, disc(0, middle, 218, n=28), face, 2), painted(POST_WHITE, disc(0, middle, 196, n=28), face, 4),
                   *(painted(SIGN_RED, [(x, middle + s * y) for x, y in cap], face, 6) for s in (-1, 1)),
                   *(painted(LINE, rect(-198, 198, y - 15, y + 15), face, 7) for y in (middle - 92, middle + 92)),
                   *written(LINE, LETTER_B + shifted(LETTER_U, 1.05) + shifted(LETTER_S, 2.1), (140 if face > 0 else -140, middle - 46), 98, face, 7, 0.22)]
    return whole(0xF119035C, pieces)


def signpost(mesh, board, post, face, turn=0, at=(0, 391)):
    """An arrow of wood on a post, the same picture on both of its sides"""
    arrow = [(-187, -182), (187, -182), (340, 0), (187, 182), (-187, 182)]
    pieces = [slab(board, "z", arrow, -71, 71, 16, 14)] + [p for z in (-71, 71) for p in face(z)]
    return whole(mesh, [block(post, (-55, 55), (0, 300 if turn else 250), (-55, 55), 12), *(p.turned("z", turn).moved(*at) for p in pieces)])


def rings(face):
    chevron = [(150, 182), (187, 182), (340, 0), (187, -182), (150, -182), (296, 0)]
    return [painted(look, rect(-half, half, -half, half), face, out) for look, half, out in ((LINE, 138, 2), (SIGN_RED, 116, 4), (LINE, 72, 6), (GOLD, 58, 8))] \
        + [painted(LINE, chevron, face, 3)]


def skull(face):
    """A skull over two crossed bones"""
    dome = [(-130, -22), (130, -22), *((130 * math.cos(math.radians(a)), 36 + 130 * math.sin(math.radians(a))) for a in range(0, 181, 18))]
    bones = [painted(look, [(u * a[0] + v * a[1], -86 - u * a[1] + v * a[0]) for u, v in rect(-l, l, -w, w)], face, out, 4)
             for a in ((0.94, 0.34), (0.94, -0.34)) for look, l, w, out in ((LINE, 144, 20, 4 + a[1] * 6), (SKULL, 138, 13, 5 + a[1] * 6))]
    knobs = [painted(look, disc(s * (136 - 5 * k), y + (13 if k else -13), r, n=10), face, out + k) for s in (-1, 1) for y in (-132, -48) for k in (0, 1)
             for look, r, out in ((LINE, 27, 8), (SKULL, 20, 10))]
    teeth = [painted(SKULL, rect(x - 13, x + 13, -44, -16), face, 10, 4) for x in range(-102, 103, 34)]
    left = -1 if face > 0 else 1
    shade = [(left * x, y) for x, y in [(-130, -22), *dome[-1:6:-1], *((36 + 116 * math.cos(math.radians(a)), 16 + 118 * math.sin(math.radians(a))) for a in (106, 126, 148, 170, 190))]]
    eyes = [painted(LINE, disc(x, 46, 28, 38, 14), face, 12) for x in (-38, 40)]
    return bones + knobs + [painted(LINE, [(x * 1.05, y * 1.04 - 8) for x, y in dome], face, 8, 14), painted(LINE, rect(-126, 126, -50, -10), face, 8),
                            painted(SKULL, dome, face, 10, 12), painted(SKULL_SHADE, shade, face, 11)] + teeth + eyes


def pole(mesh, look, strokes):
    """A pole with stripes that go around it, a golden ball, a sign with a letter"""
    sides = [(66 * math.cos(math.tau * k / 16), 66 * math.sin(math.tau * k / 16)) for k in range(16)]
    stations = [780 * k / 26 for k in range(27)]

    def twisted(p):
        a = p[1] * -0.0062
        return p[0] * math.cos(a) - p[2] * math.sin(a), p[1], p[0] * math.sin(a) + p[2] * math.cos(a)
    stripe = lambda a: [(r * math.cos(a + t), r * math.sin(a + t)) for r, t in ((68, -0.36), (69, -0.12), (69, 0.12), (68, 0.36), (56, 0.36), (56, -0.36))]
    stripes = [bent(long_slab(flat(look), "y", stripe(math.tau * k / 4), stations, 0.5, 0.5, 1), twisted) for k in range(4)]
    return whole(mesh, [slab(POST_WHITE, "y", sides, 0, 790, 8, 10, 2), *stripes, ball(GOLD, (0, 868, 0), 106), block(PAPER_WHITE, (40, 258), (549, 744), (-15, 15), 8),
                        *(p for z in (-15, 15) for p in written(look, strokes, ((206 if z > 0 else 104), 588), 122, z, 4, 0.36))])


# ---------------------------------------------------------------- the park
def bench():
    """Its bright colour is the park's: the palette of each has its own (hd_model.cpp)"""
    legs = [block(TIMBER, (x - 50, x + 50), (0, 190), (z - 42, z + 42), 10) for x in (-332, 332) for z in (-98, 98)]
    legs += both(*(block(flat(TIMBER_PALE), (326, 344), (14, 168), (z - 45, z + 45), 2) for z in (-98, 98)))
    seat = [block(TIMBER_DARK, (-350, 350), (150, 206), (-120, 120), 8)]
    seat += [block(TEAM if k in (0, 3) else TIMBER, (-384, 384), (190, 250), (-143 + 73 * k, -143 + 73 * k + 62), 10) for k in range(4)]
    seat += [block(flat(PALE), (-366, 366), (240, 252), (z - 4, z + 4), 1) for z in (-124, -34, 38, 116)]
    lean = lambda p: (p[0], p[1], p[2] + (p[1] - 328) * 0.18)
    back = [block(TEAM if k == 2 else TIMBER, (-384, 384), (328 + 63 * k, 328 + 63 * k + 45), (108, 146), 9) for k in range(3)]
    back += [block(flat(PALE), (-366, 366), (358 + 63 * k, 365 + 63 * k), (106, 148), 1) for k in range(3)] + [block(flat(PALE), (-96, 96), (458, 466), (96, 158), 1)]
    back += both(block(TIMBER_DARK, (226, 262), (332, 500), (114, 138), 5)) + [block(TEAM, (-128, 128), (408, 484), (98, 156), 12)]
    return whole(0xA5AC2F83, legs + seat + [p.each(lean, lambda n: n) for p in back])


def park_bin():
    walls = box(rect(-112, 112, -112, 112), [(0, -14), (0, 0), (349, 32), (349, 14)], 5, 10)
    stripe = lambda look, y, high: narrowed(box(rect(-113, 113, -113, 113), [(y, -8), (y, 0), (y + high, 0), (y + high, -8)], 0.5, 10)(flat(look)), 0, 349, 1.286, 112)
    pieces = [walls(BIN_BLUE)] + [stripe(look, y + d, high) for y in (62, 186) for look, d, high in ((POST_WHITE, 0, 20), (NIGHT_BLUE, 34, 24))] + [stripe(POST_WHITE, 330, 18)]
    floor = [pillar(NIGHT_BLUE, 100, (250, 278), 4), *(block(flat(look), (-98, 98), (270, 282), (z, z + 34), 2) for look, z in ((BIN_BLUE, -84), (POST_WHITE, -22), (BIN_BLUE, 40)))]
    return whole(0xACC78921, pieces + floor)


def dustbin():
    """A bin that stands, eight sides, wider at the top: the one that fell is the same, laid down"""
    eight = lambda r: [(r * math.cos(math.tau * (k + 0.5) / 8), r * math.sin(math.tau * (k + 0.5) / 8)) for k in range(8)]
    line = lambda y, r: box(eight(r), [(y, -6), (y, 0), (y + 7, 0), (y + 7, -6)], 0.5, 10)(flat(GOLD))
    out_with = lambda p: (p[0], p[1], p[2] + (p[1] - 196) * 0.12)   # the side leans
    label = [painted(look, rect(-half, half, 196 - half, 196 + half), 146, out).each(out_with, lambda n: n)
             for look, half, out in ((GOLD, 56, 5), (BLACK, 46, 7), (PAPER_WHITE, 40, 9))]
    number = [p.each(out_with, lambda n: n) for p in written(SIGN_RED, NUMBER_2, (18, 170), 50, 146, 12, 0.3)]
    return [box(eight(128), [(0, -16), (0, 0), (329, 40), (329, 24), (20, -14)], 5, 12)(COAL), slab(COAL, "y", eight(126), 0, 24, 4, 10), line(24, 133), line(300, 168), *label, *number]


PAPERS = ((-154, -471, 41), (10, -585, 28), (-86, -400, 74), (-66, -790, 40), (-160, -930, 58), (20, -1030, 32))


def bin_over():
    laid = [p.turned("x", 90).moved(0, 162, 8) for p in dustbin()]
    papers = [block(PAPER_WHITE, (-80, 80), (24 + 3 * k, 30 + 3 * k), (-64, 64), 2).turned("y", a).moved(x, 0, z) for k, (x, z, a) in enumerate(PAPERS)]
    return {"bin": part(0x2A73D248, MIDDLE, laid, turn=STANDING), "papers": part(0x51AAA718, (0, 0, -577), papers, turn=STANDING),
            "bin that stands": part(0xC4282186, MIDDLE, dustbin(), turn=STANDING)}


def trough():
    """A manger of planks with a waist, carrots in it"""
    foot = [(-328, -133), (-264, -183), (264, -183), (328, -133), (328, 133), (264, 183), (-264, 183), (-328, 133)]
    bowl = rect(-296, 296, -152, 152)
    longer = lambda p: (p[0] * (1 + max(0, p[1] - 82) * 0.00078), p[1], p[2])
    ring = lambda outline, look, y, high, out, thick: box(outline, [(y, out - thick), (y, out), (y + high, out + high * 0.27), (y + high, out + high * 0.27 - thick)], 0.5, 8)(flat(look))
    pieces = [box(foot, [(0, -20), (0, 0), (40, 0), (90, -30), (90, -50)], 6, 10)(TROUGH_PLANK), box(bowl, [(80, -20), (80, 0), (255, 47), (255, 25), (110, -14)], 6, 8)(TROUGH_PLANK)]
    pieces += [ring(foot, PLANK_DARK, 40, 12, 2, 8), ring(bowl, PLANK_DARK, 82, 12, 3, 8)]
    pieces += [ring(bowl, look, y, high, (y - 80) * 0.27 + 2, 8) for y in (128, 194) for look, high in ((PLANK_DARK, 15), (PLANK_LIGHT, -8))]
    pieces += [ring(bowl, PLANK_DARK, y, 14, (y - 110) * 0.27 - 14, 6) for y in (150, 208)] + [block(PLANK_DARK, (-280, 280), (100, 136), (-140, 140), 4)]
    for x, z, a in ((-120, -40, 14), (10, 40, -8), (110, -34, 10), (-20, -84, 4), (150, 60, 170)):
        carrot = [turned_on(CARROTS, "x", (0, 156, 0), [(-90, 5), (-20, 26), (66, 34), (84, 14)], 8, 12),
                  *(rod(flat(LEAF), (78, 160, 0), (150 - abs(d) * 0.4, 170, d), 7, 3, 6) for d in (-56, -30, -8, 14, 36, 58))]
        pieces += [p.turned("y", a).moved(x, 0, z) for p in carrot]
    return whole(0x6D61CED5, [p.each(longer, lambda n: n) for p in pieces])


def clamped_bike():
    """A bicycle's worth of motorbike, a yellow clamp on its rear wheel"""
    frame = [(60, 150), (96, 86), (200, 86), (252, 226), (372, 246), (298, 338), (250, 338), (176, 236), (60, 206)]
    tail = [(-43, 296), (4, 338), (180, 262), (62, 196)]
    body = [slab(HULL, "x", frame, -44, 44, 11, 13), slab(PANEL, "x", tail, -50, 50, 14, 16), rod(HULL, (-62, 90, 148), (62, 90, 148), 13),
            *both(block(PANEL, (60, 154), (76, 102), (86, 210), 9)),
            rod(HULL, (-100, 364, 262), (100, 364, 262), 22), *both(rod(PANEL, (96, 364, 262), (142, 364, 262), 25, 7), rod(LINE, (90, 364, 262), (100, 364, 262), 26, 1)),
            rod(HULL, (0, 316, 278), (0, 364, 264), 22)]
    side = [(-121, 0), (121, 0), (14, 175), (-14, 175)]
    clamp = both(slab(CLAMP, "x", side, 50, 108, 9, 12))
    return {"body": part(0xD8725BE3, MIDDLE, body), "clamp": part(0x5CD1D87B, (1, 96, 1), clamp),
            "wheels": part(0xE8542066, (1, 0, 328), wheel((0, 96, 328), 96, 44) + wheel((0, 96, 2), 96, 44))}


# ---------------------------------------------------------------- machines


def coiled(a, b, r, end):
    """An arm from a to b, r wide and then `end`: black, with rings around it and bars along it"""
    way = norm([q - p for p, q in zip(a, b)])
    l = math.dist(a, b)
    wide = lambda t: r + (end - r) * t / l
    pieces = [turned_on(BLACK, "y", MIDDLE, [(0, r), (l, end)], 0, 18)]
    pieces += [turned_on(flat(MACHINE_BLUE), "y", MIDDLE, [(t - 11, wide(t) + 5), (t + 11, wide(t) + 5)], 4, 18) for t in (l * (k + 0.5) / 5 for k in range(5))]
    pieces += [slab(flat(MACHINE_BLUE), "z", [(-9, 4), (9, 4), (9, l), (-9, l)], 0, r + 3).each(lambda p: (p[0], p[1], p[2] * wide(p[1]) / r), lambda n: n).turned("y", 60 * k) for k in range(6)]
    tilt, turn = math.degrees(math.acos(way[1])), math.degrees(math.atan2(way[0], way[2]))
    return [stood(p, tilt, turn).moved(*a) for p in pieces]


def stood(piece, tilt, turn):
    """The piece, upright, leant by `tilt` towards where `turn` looks: 0 is ahead, 90 the right"""
    t, a = math.radians(tilt), math.radians(turn)

    def lean(v):
        y, z = v[1] * math.cos(t) - v[2] * math.sin(t), v[1] * math.sin(t) + v[2] * math.cos(t)
        return v[0] * math.cos(a) + z * math.sin(a), y, z * math.cos(a) - v[0] * math.sin(a)
    return piece.each(lean, lean)


def evaporator():
    """Two tanks, one over the other, each with two spikes"""
    tank = lambda y, high: turned_on(PAPER_WHITE, "y", (0, y, 0), [(0, 180), (high * 0.5, 300), (high, 214)], 70, 28, steps=6)
    lid = lambda y: [turned_on(BLACK, "y", (0, y, 0), [(-6, 200), (8, 200)], 4, 28),
                     *(block(LIGHTNING, (-26, 26), (y + 4, y + 13), (30, 172), 2).each(lambda p: (p[0] * (1.7 - p[2] / 110), p[1], p[2]), lambda n: n).turned("y", 60 + 120 * k) for k in range(3))]
    spike = lambda x, y, top: both(slab(PAPER_WHITE, "z", [(230, y), (x + 22, y - 4), (x, y + 26 + top), (x - 6, y + 26 + top), (x - 26, y + 34), (230, y + 46)], -30, 30, 9, 8)
                                   .each(lambda p: (p[0], p[1], p[2] * (1 - 0.72 * max(0, p[1] - y - 30) / top)), lambda n: n))
    neck = [p for p in coiled((0, 440, 0), (0, 656, 0), 66, 66)]
    top = turned_on(BLACK, "y", MIDDLE, [(1096, 206), (1196, 24)], 16, 28)
    flashes = [slab(flat(LIGHTNING), "z", [(-60, 0), (60, 0), (0, 160)], 0, 8).turned("x", 62).moved(0, 1118, 176).turned("y", 60 + 120 * k) for k in range(3)]
    return whole(0xE584F0D4, [tank(-2, 452), *lid(450), tank(650, 452), top, *flashes, *neck, *spike(452, 362, 750), *spike(366, 976, 336)])


def beacon():
    """A lamp on a pillar: its light goes on and off with its palette (hd_model.cpp)"""
    half = lambda y: 55 + 86 * (y - 686) / 61 if y < 747 else 141 - 53 * (y - 747) / 275
    head = [pillar(COAL, 55, (680, 747), 0, 141 / 55), pillar(COAL, 141, (745, 1022), 14, 88 / 141)]
    slit = lambda y, w, v: through(flat(TEAM), [(-w, y), (w, y), (v, y + 24), (-v, y + 24)], half(y + 12) + 4)
    lights = all_round([slit(y, half(y) * 0.86, half(y + 24) * 0.86) for y in range(764, 990, 46)])
    windows = all_round([through(flat(TEAM), rect(-27, 27, y, y + 44), 58, 0) for y in range(236, 600, 78)])
    return whole(0xE425C87D, [pillar(GREY, 212, (-3, 160), 16, 0.68), pillar(COAL, 144, (156, 218), 8, 0.74), pillar(COAL, 55, (210, 690), 8), *head, *lights, *windows])


# ---------------------------------------------------------------- the rest
def cage():
    """A block of iron with holes in its sides"""
    half, inner = 320, 206
    side = [through(flat(IRON_SHEET), rect(-inner, inner, -inner, inner), half + 2), *(through(LINE, o, half + 4) for o in frame(inner, 9))]
    side += [through(LINE, [(s * inner, t * inner - 6), (s * inner, t * inner + 6), (s * 314, t * 314 + 6), (s * 314, t * 314 - 6)], half + 3) for s in (-1, 1) for t in (-1, 1)]
    shine = [(inner + 6, 70), (inner + 6, 14), (312, -66), (312, -10)]
    side += [through(flat(CONCRETE), [(s * a, s * b) for a, b in o], half + 3) for s in (-1, 1) for o in (shine, [(b, a) for a, b in shine])]
    side += [through(LINE, disc((k - 1.5) * 92 + (22 if row % 2 else -22), (row - 2) * 78, 31, n=12), half + 5) for row in range(5) for k in range(4)]
    pieces = [block(GREY, (-half, half), (-half, half), (-half, half), 22), *all_round(side), *(p.turned("x", 90) for p in side)]
    return whole(0x989C2DEF, [p.moved(0, 320, 0) for p in pieces])


def frame(half, w):
    """The four bars of a square frame, w wide"""
    return [rect(-half, half, half - w, half), rect(-half, half, -half, w - half), rect(-half, w - half, -half, half), rect(half - w, half, -half, half)]


def goal_post():
    band = [pillar(TEAM, 104, (552, 796), 8), pillar(TEAM_DARK, 105, (540, 570), 2), pillar(TEAM_DARK, 105, (778, 808), 2)]
    return whole(0x9FC25AA6, [pillar(POST_WHITE, 102, (0, 893), 16), *band])


def stand():
    """A pane of glass on two feet, and what is left of it once it is hit"""
    foot = lambda x: [slab(PAPER_WHITE, "y", rect(-169, 169, -173, 173), -4, 175, 10, 12).each(lambda p: (p[0] * (1 - 0.62 * (p[1] + 4) / 179), p[1], p[2] * (1 - 0.74 * (p[1] + 4) / 179)), lambda n: norm((n[0], n[1] + 0.6, n[2]))).moved(x),
                      block(POST_WHITE, (x - 64, x + 64), (165, 252), (-46, 46), 10)]
    broken = [(-512, 176), (512, 176), (468, 595), (401, 281), (331, 489), (144, 266), (8, 517), (-86, 205), (-180, 451), (-214, 252), (-375, 266)]
    pane = lambda outline: [slab(GLASS_BLUE, "z", outline, -23, 23, 6, 5)]
    shine = [painted(PAPER_WHITE, [(x, 300), (x + w, 300), (x + w + 260, 820), (x + 260, 820)], z, 2) for z in (-23, 23) for x, w in ((-300, 70), (-190, 26))]
    return {"feet": part(0x99C68701, MIDDLE, foot(-346) + foot(346), turn=STANDING), "pane": part(0x8F4EEF82, MIDDLE, pane(rect(-512, 512, 174, 944)) + shine, turn=STANDING),
            "broken pane": part(0x6A5ADCF7, MIDDLE, pane(broken), turn=STANDING)}


def target():
    """A Buddy cut out of a board, on a black foot: his front looks back"""
    shape = [(-114, 130), (114, 130), (114, 418), (106, 466), (52, 497), (-52, 497), (-106, 466), (-114, 418)]
    across = lambda y, high: [(-114, y), (114, y), (114, y + high), (-114, y + high)]
    pieces = [slab(TEAM, "z", shape, -22, 22, 10, 12), slab(BLACK, "z", [(-192, 0), (192, 0), (168, 113), (-168, 113)], -22, 22, 8, 10), block(BLACK, (-90, 90), (104, 140), (-20, 20), 4),
              *both(slab(PAPER_WHITE, "z", [(110, 166), (160, 172), (182, 281), (166, 314), (110, 314)], -21, 21, 9, 12))]
    pieces += [through(flat(BLACK), across(y, high), 23, 0).each(lambda p: (p[0] * 1.012, p[1], p[2]), lambda n: n) for y, high in ((172, 22),)]
    back = [painted(BLACK, across(170, 176), 22, 3), painted(GREY, across(258, 12), 22, 5)]
    eyes = [p for x in (-26, 30) for p in (painted(LINE, disc(x, 348, 15, 24, 14), -22, 8),)]
    front = [painted(BLACK, across(300, 100), -22, 3), painted(PAPER_WHITE, [(-104, 318), (104, 318), (88, 380), (-88, 380)], -22, 6, 6), *eyes,
             painted(LINE, [(-52, 300), (52, 300), (16, 262), (22, 202), (-22, 202), (-16, 262)], -22, 6), painted(SIGN_RED, [(-40, 298), (40, 298), (9, 258), (14, 206), (-14, 206), (-9, 258)], -22, 8),
             painted(LINE, rect(-37, 37, 162, 206), -22, 7, 8), painted(LIGHTNING, rect(-28, 28, 169, 199), -22, 9, 6),
             *(painted(TEAM_DARK, disc(x, y, w, h, 10), -22, 2) for x, y, w, h in ((-80, 252, 22, 14), (74, 150, 26, 14), (-66, 148, 24, 12), (84, 236, 18, 16), (-72, 440, 20, 16), (76, 428, 22, 14))),
             *(p.turned("z", 40).moved(-8, 446) for p in (painted(LINE, rect(-37, 37, -25, 25), -22, 6), painted(PAPER_WHITE, rect(-30, 30, -18, 18), -22, 8),
                                                         *(painted(LINE, disc(x, 0, 11, n=10), -22, 10) for x in (-14, 14))))]
    return whole(0x382D044B, pieces + back + front)


# ---------------------------------------------------------------- boots that a Buddy wears: the meshes lie as his feet do
LEFT_FOOT = ((-0.173, -0.233, 0.957), (0.021, -0.972, -0.233), (-0.985, 0.021, -0.173))


def pair(meshes, pieces, mirrored, out=10):
    """The two boots of a pair from one, whose toes look ahead: each turned out a little. meshes: (its hash, its place, its axes)"""
    boots = {}
    for (name, side), (mesh, at, x, turn) in zip((("left", -1), ("right", 1)), meshes):
        one = [p.mirrored() for p in pieces] if side > 0 and mirrored else pieces
        boots[name] = part(mesh, at, [p.turned("y", -side * out).moved(x) for p in one], turn=turn)
    return boots


def fish_boots():
    section = [(-1, 0), (1, 0), (1, 0.6), (0.2, 1), (-0.2, 1), (-1, 0.6)]
    body = swept(FISH, section, [(-138, 7, 0, 134), (-122, 10, 26, 84), (-98, 20, 30, 62), (-46, 44, 14, 112), (4, 62, 4, 156), (70, 66, 2, 142), (136, 42, 0, 112), (206, 7, 0, 22)])
    eye = lambda s: [turned_on(flat(look), "x", MIDDLE, [(-14 * s, r), (s * out, r)], 0, 18).turned("y", s * 20).moved(s * 55, 46, 104) for look, r, out in ((LINE, 42, 4), (PAPER_WHITE, 37, 6), (LINE, 22, 8))]
    glint = lambda s: turned_on(flat(PAPER_WHITE), "x", (0, 10, 6), [(0, 8), (s * 10, 8)], 0, 10).turned("y", s * 20).moved(s * 55, 46, 104)
    return pair(((0xDB33D68E, (-76, 42, -33), -106, LEFT_FOOT), (0xFAA97F9C, (76, 42, -33), 106, ((0.181, -0.256, 0.95), (-0.048, -0.967, -0.252), (-0.982, 0, 0.187)))),
                [body, *eye(-1), *eye(1), glint(-1), glint(1)], True, 11)


def rocket_boots():
    side = [(-92, 0), (112, 0), (116, 104), (-20, 100), (-112, 146), (-116, 76)]
    arrow = [(-52, 34), (6, 34), (6, 18), (62, 46), (6, 78), (6, 62), (-52, 62)]
    body = [slab(BOOT_BLUE, "x", side, -66, 66, 12, 12), slab(BLACK, "x", [(98, 2), (134, 2), (128, 104), (98, 104)], -67, 67, 5, 6),
            slab(SIGN_RED, "x", [(110, 10), (166, 10), (166, 26), (138, 94), (110, 94)], -58, 58, 8, 8),
            turned_on(flat(BLACK), "y", MIDDLE, [(96, 47), (106, 47)], 0, 22).each(lambda p: (p[0], p[1] + max(0, -20 - p[2] - 14) * 0.45, p[2] * 1.5 - 12), lambda n: n),
            turned_on(SIGN_RED, "z", (0, 60, 0), [(-146, 44), (-104, 30)], 5, 16), turned_on(flat(BLACK), "z", (0, 60, 0), [(-148, 36), (-130, 36)], 0, 16)]
    signs = [slab(flat(look), "x", o, *sorted((s * 50, s * out)), 0) for s in (-1, 1) for look, o, out in
             ((LINE, [(z * 1.12 - 1, (y - 48) * 1.3 + 48) for z, y in arrow], 68), (PAPER_WHITE, arrow, 70))]
    return pair(((0x8A4CFBAB, (-76, 41, -46), -94, LEFT_FOOT), (0xA72442F0, (76, 57, -20), 94, ((0.17, -0.317, 0.933), (-0.076, -0.948, -0.309), (-0.983, 0.019, 0.185)))),
                body + signs, True, 11)


def magnetic_boots():
    """Two blocks of iron with a handle on top"""
    block_ = slab(SLATE_NIGHT, "y", rect(-100, 100, -106, 106), 0, 140, 10, 10).each(lambda p: (p[0] * (1 - 0.47 * p[1] / 140), p[1], p[2] * (1 - 0.34 * p[1] / 140)), lambda n: norm((n[0], n[1] + 0.35, n[2])))
    top = block(SLATE_NIGHT, (-27, 27), (134, 178), (-36, 36), 8)
    return pair(((0xB0920B2A, (-76, 42, -46), -141, LEFT_FOOT), (0x8E202A4B, (80, 50, -24), 156, ((0.179, -0.229, 0.957), (-0.069, -0.973, -0.22), (-0.981, 0.027, 0.19)))),
                [block_.moved(0, 0, 20), top.moved(0, 0, 19)], False, 0)


MODELS = {
    "bus stop": bus_stop, "signpost": lambda: signpost(0x77EC7F49, POST_WHITE, POST_BROWN, rings), "evil signpost": lambda: signpost(0x27D1FC73, BONE, BONE, skull),
    "signpost up": lambda: signpost(0x45B8CF36, POST_WHITE, POST_BROWN, rings, 30, (-86, 338)),
    "north pole": lambda: pole(0x9E8D6B0A, SIGN_RED, LETTER_N), "south pole": lambda: pole(0x8E1B567E, SIGN_BLUE, LETTER_S),
    "bench": bench, "park bin": park_bin, "bin over": bin_over, "trough": trough, "clamped bike": clamped_bike,
    "evaporator": evaporator, "beacon": beacon,
    "cage": cage, "goal post": goal_post, "stand": stand, "target": target,
    "fish boots": fish_boots, "rocket boots": rocket_boots, "magnetic boots": magnetic_boots,
}
