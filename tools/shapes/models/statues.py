"""Statues, temples and what is Japanese: the original's simple shape and parts, with round edges."""
import math
from shapes.palette import (AMBER, CLAY, CLAY_INSIDE, CONCRETE, DARK, GLASS_DULL, LINE, JADE, JADE_DARK, JADE_NIGHT, JADE_PALE, LACQUER,
                            LACQUER_DARK, MARBLE, MARBLE_SHADE, OCHRE, PALE, ROOF_GREEN, SAND, SAND_LIGHT, SAND_SHADE, SAND_WORN, SLATE,
                            SLATE_DARK, SLATE_JADE, SLATE_WARM, STEEL, STONE_WHITE, TEAM, TOTEM, TOTEM_DARK, TOTEM_STONE, WOOD_PALE,
                            flat)
from shapes.scenery_parts import STANDING, all_round, bent, long_slab, narrowed, pillar, pyramid, raised, through
from shapes.solid import MIDDLE, Piece, block, both, norm, part, rect, slab, turned_on


def whole(mesh, pieces):
    """A thing that is one mesh"""
    return {"whole": part(mesh, MIDDLE, pieces, turn=STANDING)}


# ---------------------------------------------------------------- Egypt
def ankh():
    stem = narrowed(block(TEAM, (-150, 150), (0, 440), (-143, 143), 22), 0, 440, 0.55, 145)
    bow = [(-300, 366), (-90, 388), (90, 388), (300, 366), (300, 552), (110, 530), (-110, 530), (-300, 552)]
    ring = turned_on(TEAM, "z", (0, 706, 0), [(-72, 100), (72, 100), (72, 237), (-72, 237)], 34, 32, loop=True)
    return whole(0x5B75CD7C, [stem, slab(TEAM, "z", bow, -78, 78, 24, 24), ring])


def needle(half, share):
    """An obelisk: four rows of stones, a high one on them, a blunt tip"""
    top = 1294
    rows = [(0, 221, (-0.58, 0.58)), (221, 442, (0,)), (442, 657, (-0.34, 0.34)), (657, 930, (0,)), (930, top, ())]
    pieces = [pillar(SAND, half, (low, high), 16) for low, high, _ in rows]
    joints = [through(LINE, rect(at * half - 6, at * half + 6, low, high), half + 1) for low, high, joint in rows for at in joint]
    beds = [pillar(LINE, half + 1, (low - 7, low + 7), 0) for low, _, _ in rows[1:]]
    return [narrowed(p, 0, top, share, half) for p in pieces + beds + all_round(joints)] + [pyramid(SAND, half * share, (top, 1472))]


LYING = ((0, 1, 0), (1, 0, 0), (0, 0, 1))   # the sphinx looks back: so do the axes of its meshes


HEAD_TOP, TIP = 1050, 1238                       # where the roof of the sphinx's head begins and ends
HEAD = [(0, -400), (358, -240), (358, 240), (0, 397), (-358, 240), (-358, -240)]   # it from above, up there


def on_head(p):
    """Where a point of a straight post with that outline is on the head: a block at the ground, wider and with a ridge ahead and
    behind as it goes up, then the roof"""
    x, y, z = p
    if y > HEAD_TOP:
        share = 1 - 0.94 * (y - HEAD_TOP) / (TIP - HEAD_TOP)
        return x * share, y, z * share
    wide = min(239 + 0.226 * y, 319 + 0.056 * (y - 354)) / 358
    ahead, behind = max(0, y - 354) / (HEAD_TOP - 354), min(1, max(0, y - 440) / 280)
    return x * wide, y, -400 + (z + 400) * ahead if z < -240 else 240 + (z - 240) * behind if z > 240 else z + (z - 240) * (1 - ahead) / 3


def cut_at(corners, axis, at):
    """A flat shape in two, where the line `at` crosses it"""
    halves = []
    for side in (-1, 1):
        kept = []
        for a, b in zip(corners, corners[1:] + corners[:1]):
            p, q = side * (a[axis] - at), side * (b[axis] - at)
            kept += [a] * (p >= 0)
            if p * q < 0:
                kept.append(tuple(m + (n - m) * p / (p - q) for m, n in zip(a, b)))
        halves += [kept] * (len(kept) > 2)
    return halves


def cut_in_stone(look, shapes, out=12):
    """What is drawn on the front of the head, each shape seen from ahead [(x, y)...]: it follows the front and the roof"""
    faces = []
    for shape in shapes:
        pieces = [[(x * 358 / on_head((358, y, 0))[0], y) for x, y in shape]]
        for axis, at in ((0, 0), (1, 354), (1, HEAD_TOP)):
            pieces = [q for p in pieces for q in cut_at(p, axis, at)]
        for p in pieces:
            on = [on_head((x, y, abs(x) * 160 / 358 - 400)) for x, y in p]
            faces.append(([(x, y, z - out) for x, y, z in on], [(0, 0, -1)] * len(on)))
    return Piece(flat(look), faces)


def around_head(look, y, high=34):
    """A row of cuts on the sides and the back of the head"""
    rows = []
    for a, b in zip(HEAD[1:], HEAD[2:]):
        way = norm((b[1] - a[1], 0, a[0] - b[0]))
        on = [on_head((a[0] + (b[0] - a[0]) * t, h, a[1] + (b[1] - a[1]) * t)) for t, h in ((0.12, y), (0.88, y), (0.88, y + high), (0.12, y + high))]
        rows.append(([(p[0] + 4 * way[0], p[1], p[2] + 4 * way[2]) for p in on], [way] * 4))
    return Piece(flat(look), rows)


def sphinx_head():
    """Six sides and a blunt roof. The face is cut in the stone: a round hood that goes up on the roof,
    great dark eyes with a glint in each, a wide smile, rows of cuts under them"""
    ring = lambda x, y, w, h, n=20: [(x + w * math.cos(math.tau * k / n), y + h * math.sin(math.tau * k / n)) for k in range(n)]
    strip = lambda a, b: [[p, q, r, s] for p, q, r, s in zip(a, a[1:], b[1:], b)]
    arch = lambda w, h, side: [(side * max(16, w * math.sin(k * math.pi / 28)), 856 + h * math.cos(k * math.pi / 28)) for k in range(15)]
    hood = [q for side in (-1, 1) for q in strip(arch(330, 284, side), arch(172, 178, side))]
    smile = lambda d: [(140 * k / 8, 722 + 66 * (k / 8) ** 2 + d) for k in range(-8, 9)]
    rows = [806 - 62 * k for k in range(9)]
    bars = [rect(x - w, x + w, y - 17, y + 17) for y in rows for x, w in (((-240, 58), (240, 58)) + (((0, 58),) if y < 650 else ()))]
    pieces = [bent(long_slab(SAND, "y", HEAD, [0, 118, 236, 354, 440, 580, 720, 830, 940, HEAD_TOP], 10, 24, 3), on_head),
              bent(slab(SAND, "y", HEAD, HEAD_TOP - 1, TIP, 8, 24, 3), on_head)]
    pieces += [cut_in_stone(SAND_WORN, bars), *(around_head(SAND_WORN, y - 17) for y in rows + [868, 930, 992])]
    pieces += [cut_in_stone(SAND_SHADE, hood + strip(smile(-15), smile(15)) + [ring(x, y, 12, 13, 12) for x, y in ((-140, 788), (140, 788))])]
    pieces += [cut_in_stone(SAND_LIGHT, [ring(x, y, 40, 14) for x in (-75, 75) for y in (828, 982)], 13)]
    pieces += [cut_in_stone(SAND_SHADE, [ring(x, 904, 45, 72) for x in (-75, 75)], 15),
               cut_in_stone(SAND, [ring(x, 920, 36, 32) for x in (-106, 44)], 16), cut_in_stone(SAND_LIGHT, [ring(x, 926, 22, 17) for x in (-102, 48)], 17)]
    return pieces


def sphinx_body():
    """A block, on it a back like a roof whose end leans ahead over the hind legs"""
    back = [(-306, 430), (306, 430), (96, 716), (-96, 716)]
    grown = [(-309, 432), (309, 432), (97, 719), (-97, 719)]
    lean = lambda p: (p[0], p[1], p[2] - max(0, p[1] - 430) * 0.85 * (p[2] - 265) / 1151)
    upper = [slab(SAND, "z", back, 265, 1410, 20, 24, 3), *(slab(LINE, "z", grown, z, z + 12, 0, 20, 3) for z in (560, 900, 1200)),
             block(LINE, (-207, 207), (568, 580), (280, 1412), 1)]
    lower = [narrowed(p, 0, 440, 0.94, 338) for p in (block(SAND, (-338, 338), (0, 440), (320, 1416), 22), block(LINE, (-340, 340), (214, 226), (330, 1418), 1))]
    return lower + [p.each(lean, lambda n: n) for p in upper]


def leg(x, half, share, side, lines):
    """A leg as it is seen from its side, narrower upwards about its own middle, and the lines between its stones"""
    pieces = [slab(SAND, "x", side, -half, half, 26, 40, 3)] + [slab(LINE, "x", line, -half - 2, half + 2) for line in lines]
    return [narrowed(p, 0, 440, share, half).moved(x) for p in pieces]


def sphinx():
    paw = leg(541, 264, 0.74, [(-842, 0), (-816, 250), (-730, 352), (336, 440), (336, 0)], [rect(-770, 330, 176, 188), rect(-250, -238, 188, 400), rect(-812, -700, 250, 262)])
    toes = [slab(LINE, "x", [(-846, 6), (-820, 236), (-740, 260), (-740, 6)], x - 8, x + 8) for x in (-118, 0, 118)]
    paw += [narrowed(p, 0, 440, 0.74, 264).moved(541) for p in toes]
    hind = leg(475, 216, 0.84, [(703, 0), (846, 438), (1398, 438), (1416, 0)], [rect(790, 1408, 318, 330)])
    other = lambda pieces: [p.mirrored() for p in pieces]
    return {"head": part(0x60181606, MIDDLE, sphinx_head(), turn=LYING), "body": part(0x31DBBDD3, (0, 0, 809), sphinx_body(), turn=LYING),
            "right paw": part(0x634E5D01, (540, 0, -212), paw, turn=LYING), "left paw": part(0x80C4C6A2, (-534, 0, -212), other(paw), turn=LYING),
            "right hind leg": part(0xFED9D871, (494, 0, 1083), hind, turn=LYING),
            "left hind leg": part(0x4C0ABF33, (-480, 0, 1083), other(hind), turn=LYING)}


def pot(start, mouth, size):
    """A jar that lies half in the sand: around the line from its bottom to its mouth"""
    outside = [(0, 110), (60, 200), (250, 218), (470, 128), (560, 104), (610, 146), (676, 146), (676, 104), (600, 74), (420, 74)]
    inside = [(596, 90), (640, 104)]
    way = [b - a for a, b in zip(start, mouth)]
    turn, rise = math.degrees(math.atan2(way[0], way[2])), math.degrees(math.atan2(way[1], math.hypot(way[0], way[2])))
    lay = lambda p: p.each(lambda q: tuple(v * size for v in q), lambda n: n).turned("x", rise).turned("y", -turn).moved(*start)
    on_ground = lambda p: p.each(lambda q: (q[0], max(q[1], -4), q[2]), lambda n: n)
    return [on_ground(lay(turned_on(look, "z", MIDDLE, line, r, 28))) for look, line, r in ((CLAY, outside, 22), (flat(CLAY_INSIDE), inside, 0))]


# ---------------------------------------------------------------- Japan
def bridge():
    arch = lambda x: 66 * (1 - (x / 512) ** 2)
    stations = [-510 + 85 * k for k in range(13)]
    rail = long_slab(WOOD_PALE, "x", rect(200, 256, 0, 104), stations, 14, 14)
    planks = [block(WOOD_PALE, (x + 7, x + 121), (16, 74), (-206, 206), 12) for x in range(-512, 512, 128)]
    under = long_slab(flat(DARK), "x", rect(-204, 204, 24, 60), [-500 + 100 * k for k in range(11)], 2, 2)
    return whole(0x5F617FF6, [raised(p, arch) for p in (rail, rail.each(lambda p: (p[0], p[1], -p[2]), lambda n: (n[0], n[1], -n[2])), under, *planks)])


def gable(half, low, eave, knee, top):
    """The outline of a roof from its open end, (z, y): eaves, a bend where it gets steeper, the ridge"""
    return [(-half, low), (half, low), (half, eave), (half * 0.6, knee), (0, top), (-half * 0.6, knee), (-half, eave)]


def doorway():
    post = lambda z: [block(JADE_PALE, (-64, 64), (0, 645), (z - 64, z + 64), 16)]
    roof = gable(452, 632, 680, 768, 942)
    wide = lambda y: next(b[0] + (a[0] - b[0]) * (b[1] - y) / (b[1] - a[1]) for a, b in zip(roof[2:], roof[3:]) if a[1] <= y <= b[1])
    tiles = [block(flat(STONE_WHITE), (-124, 124), (y, y + 16), (-wide(y) - 5, wide(y) + 5), 4) for y in range(696, 920, 42)]
    pieces = [slab(ROOF_GREEN, "x", roof, -126, 126, 12, 14), *tiles]
    return {"front post": part(0x54407EF6, (0, 0, 322), post(322), turn=STANDING),
            "back post": part(0xA7829718, (0, 0, -327), post(-327), turn=STANDING),
            "roof": part(0xD2060AA7, (0, 639, 0), pieces, turn=STANDING)}


def hut():
    legs = both(*(block(JADE, (168, 238), (0, 440), (z - 36, z + 36), 14) for z in (-226, 226)))
    beams = [q for z in (-226, 226) for q in (block(JADE_DARK, (-176, 176), (242, 344), (z - 18, z + 18), 10),
                                              block(flat(JADE), (-146, 146), (266, 306), (z - 22, z + 22), 6))]
    roof = gable(314, 430, 470, 516, 618)
    ends = lambda x: 16 * (x / 314) ** 2 - 2
    grown = [(z * 1.012, y + 5) for z, y in roof]
    stripes = [slab(flat(STONE_WHITE), "x", grown, x - 14, x + 14, 2, 4, 2) for x in range(-266, 267, 76)]
    trim = [long_slab(STONE_WHITE, "x", rect(z - 12, z + 12, y, y + 40), EAVES, 8, 8) for y, z in ((440, 312), (440, -312))]
    ridge = long_slab(STONE_WHITE, "x", [(-62, 566), (62, 566), (28, 622), (0, 632), (-28, 622)], EAVES, 8, 8)
    return whole(0xB5DDDF78, legs + beams + [raised(p, ends) for p in (long_slab(ROOF_GREEN, "x", roof, EAVES, 10, 12), *stripes, *trim, ridge)])


EAVES = [-316 + 79 * k for k in range(9)]    # along the roof of the hut, which rises to its ends


def lantern():
    side = 204
    bars = [through(flat(STEEL), rect(-12, 12, 446, 886), side - 4), *(through(flat(STEEL), rect(-side + 40, side - 40, y, y + 30), side - 6) for y in (578, 738))]
    corners = [block(AMBER, (x * 184 - 18, x * 184 + 18), (y, y + 118), (z * 184 - 18, z * 184 + 18), 8) for x in (-1, 1) for z in (-1, 1) for y in (450, 610, 768)]
    return whole(0x98EC61F9, [pillar(TEAM, 50, (0, 410), 12), pillar(TEAM, side, (392, 444), 14), pillar(DARK, side - 10, (436, 896), 10),
                              *all_round(bars), *corners, pillar(TEAM, side, (890, 940), 14), pyramid(TEAM, side - 6, (934, 1026))])


def stone_lantern():
    foot = [pillar(JADE, 145, (0, 84), 12, 0.95), pillar(JADE, 137, (78, 214), 10, 0.6)]
    panel = all_round([through(LINE, rect(-122, 122, 14, 70), 144), through(flat(JADE), rect(-110, 110, 24, 60), 146)])
    tower = [pillar(JADE, 122, (204, 578), 14)]
    for y in range(214, 578, 86):
        tower += all_round([through(flat(JADE_DARK), rect(-122, 122, y, y + 38), 123)])
        tower += all_round([through(flat(JADE_PALE), rect(x - 9, x + 9, y + 10, y + 28), 125) for x in range(-96, 97, 32)])
    return whole(0xB8AD6BFF, foot + panel + [narrowed(p, 204, 578, 0.67, 122) for p in tower] + [pyramid(JADE, 86, (572, 634))])


def pagoda():
    # each floor: from where to where its walls go, how far they are from the middle below and above, how high its openings are; of
    # the roof over it: how far its eaves are, where it ends and how far from the middle
    floors = ((0, 486, 446, 392, 350, 702, 736, 352), (700, 1050, 350, 324, 270, 560, 1190, 276), (1160, 1568, 274, 254, 300, 428, 1770, 176))
    pieces = []
    for low, high, half, above, arch, eaves, end, inner in floors:
        w = half * 0.29
        opening = [(-w, 0), (w, 0), (w, arch - w), (w * 0.7, arch - w * 0.3), (0, arch), (-w * 0.7, arch - w * 0.3), (-w, arch - w)]
        openings = [through(JADE_NIGHT, [(x * half * 0.63 + u, low + v) for u, v in opening], half + 4) for x in (-1, 0, 1)]
        pieces += [narrowed(p, low, high, above / half, half) for p in [pillar(JADE, half, (low, high), 16), *all_round(openings)]]
        edge, ring, bend = high + 44, eaves * 0.83, high + 80   # the red border: its upright side, then its slope up to the ring
        pieces += [pillar(LACQUER, eaves, (high - 8, edge), 12), pillar(LACQUER, eaves - 6, (edge - 12, bend), 6, ring / eaves),
                   pillar(SLATE_JADE, ring, (bend - 14, end), 8, inner / ring)]
        teeth = round(eaves / 56)
        places = [eaves * 0.95 * (2 * k + 1 - teeth) / teeth for k in range(teeth)]
        pieces += all_round([through(LINE, [(x - 24, high), (x + 24, high), (x, high + 36)], eaves + 2) for x in places])
    return whole(0xCD0BF965, pieces + [pillar(LACQUER, 190, (1756, 1862), 14, 0.78)])


# ---------------------------------------------------------------- the others
def baddie():
    front = lambda look, outline, out, r=0, corner=None: slab(look, "z", outline, 150, 165 + out, r, corner)
    body = [block(SLATE_WARM, (-168, 168), (110, 424), (-160, 165), 18), block(SLATE, (-170, 170), (410, 602), (-162, 167), 22),
            block(SLATE_DARK, (-172, 172), (288, 334), (-164, 169), 10)]
    visor = block(DARK, (-172, 172), (428, 540), (40, 171), 10)
    eyes = both(front(flat(SLATE_WARM), [(22, 436), (22, 470), (92, 526), (92, 436)], 10, 3), front(flat(PALE), [(56, 446), (56, 484), (78, 498), (78, 446)], 13, 2))
    seam = [front(LINE, [(-32, 412), (32, 412), (6, 380), (6, 334), (-6, 334), (-6, 380)], 3), front(LINE, rect(-5, 5, 130, 288), 2)]
    buckle = [front(DARK, rect(-60, 60, 246, 316), 12, 6, 14), front(flat(SLATE), rect(-46, 46, 258, 304), 18, 5, 10)]
    arm = both(slab(SLATE, "z", [(150, 356), (258, 300), (286, 204), (150, 182)], -62, 62, 26, 30))
    boots = both(block(SLATE_DARK, (66, 252), (0, 134), (-160, 238), 26)) + [block(SLATE_DARK, (-120, 120), (10, 134), (-160, 170), 16)]
    return whole(0xF87EEA7A, body + [visor] + eyes + seam + buckle + arm + boots)


def thinker():
    """A Buddy of marble on a column"""
    column = [turned_on(MARBLE, "y", MIDDLE, [(0, 184), (34, 212), (392, 212)], 14, 24), turned_on(MARBLE, "y", MIDDLE, [(372, 284), (528, 284)], 18, 24)]
    ring = turned_on(flat(MARBLE_SHADE), "y", MIDDLE, [(376, 287), (398, 287)], 0, 24)
    flutes = [block(flat(MARBLE_SHADE), (-17, 17), (70, 350), (190, 214), 1).turned("y", 30 * k) for k in range(12)]
    studs = [turned_on(look, "z", (0, 462, 0), [(270, r), (out, r)], 0, 12).turned("y", 30 * k + 15) for k in range(12) for look, r, out in ((LINE, 36, 287), (flat(MARBLE_SHADE), 27, 290))]
    lean = lambda p: p.turned("z", 9).turned("x", -18).moved(0, 640, 46)
    body = lean(turned_on(MARBLE, "y", MIDDLE, [(-20, 78), (40, 130), (150, 146), (330, 138), (416, 96), (446, 44)], 60, 24))
    hands = [lean(turned_on(MARBLE, "x", (x, 118, z), [(-50, 42), (0, 64), (50, 42)], 24, 18)) for x, z in ((148, 20), (-150, -10))]
    feet = [block(MARBLE, x, (520, 652), (-120, 190), 44) for x in ((-200, -22), (36, 214))]
    return whole(0x11BFB023, column + [ring] + flutes + studs + [body] + hands + feet + [turned_on(MARBLE, "y", (0, 0, 20), [(526, 110), (680, 80)], 10)])


def phoenix():
    body = [(-54, 896), (84, 896), (208, 752), (76, 742), (102, 604), (132, 470), (78, 284), (-78, 284), (-132, 470), (-102, 604)]
    wing = [(112, 600), (196, 624), (264, 522), (224, 258), (130, 480)]
    pieces = [block(DARK, (-36, 36), (0, 300), (-38, 38), 8), slab(TEAM, "z", body, -64, 64, 16, 18), *both(slab(TEAM, "z", wing, -58, 58, 14, 16))]
    return whole(0x585A2929, [p.mirrored() for p in pieces])


def booth():
    """A photo booth: a red curtain under a yellow sign, on its back"""
    back = lambda look, x, y, out, r=0: block(look, x, y, (-128 - out, -110), r)
    curtain = both(back(flat(LACQUER), (4, 228), (200, 598), 7, 4), *(back(flat(LACQUER_DARK), (x, x + 18), (200, 598), 10, 2) for x in range(26, 220, 44)))
    return whole(0x604EA38D, [block(CONCRETE, (-256, 256), (0, 768), (-128, 128), 22), back(LINE, (-240, 240), (180, 712), 3, 1), *curtain,
                              back(OCHRE, (-240, 240), (612, 700), 16, 14)])


# ---------------------------------------------------------------- totems
def features(half, y, *shapes):
    """Painted shapes on opposite sides of a stone whose middle is at the height y: (its colour, an outline, how round its corners
    are, how far it stands out), the outline for a stone that is 200 from its middle to each side and 380 high"""
    wide, high = half / 200, (y[1] - y[0]) / 380
    return [slab(look, "z", [(u * wide, y[0] + v * high) for u, v in outline], -half - out, half + out, 0, corner, 2) for look, outline, corner, out in shapes]


def oval(x, y, w, h):
    return [(x + w * math.cos(math.tau * k / 16), y + h * math.sin(math.tau * k / 16)) for k in range(16)]


def teeth(columns, w, low, high):
    return [(flat(TOTEM), rect(x - w, x + w, low, high), 6, 5) for x in columns]


def square_eyes(half, y):
    """Two square eyes, a wide mouth with two rows of teeth"""
    eyes = [q for x in (-66, 66) for q in ((LINE, rect(x - 56, x + 56, 232, 344), 16, 1), (flat(SAND_SHADE), rect(x - 46, x + 46, 244, 332), 12, 3),
                                           (flat(GLASS_DULL), rect(x - 30, x + 30, 262, 314), 6, 5))]
    mouth = [(-166, 34), (166, 34), (166, 92), (112, 194), (-112, 194), (-166, 92)]
    return features(half, y, *eyes, (LINE, [(u * 1.05, 114 + (v - 114) * 1.1) for u, v in mouth], 8, 1), (flat(TOTEM_DARK), mouth, 6, 3),
                    *teeth((-108, -36, 36, 108), 30, 48, 100), *teeth((-72, 0, 72), 30, 116, 172))


def round_eyes(half, y, eye=(42, 62), apart=92, mouth=150, nose=False, look=None):
    """Two round eyes, a mouth with one row of teeth, and maybe two nostrils between the eyes"""
    look, (w, h) = look or OCHRE, eye
    eyes = [q for x in (-apart, apart) for q in ((LINE, oval(x, 276, w + 10, h + 10), 0, 1), (flat(SAND_SHADE), oval(x, 276, w, h), 0, 3),
                                                 (flat(look), oval(x, 276, w * 0.68, h * 0.72), 0, 5))]
    lips = [(-mouth, 40), (mouth, 40), (mouth, 118), (mouth - 30, 160), (30 - mouth, 160), (-mouth, 118)]
    step = (2 * mouth - 50) / 4
    nostrils = [(LINE, rect(x - 13, x + 13, 240, 312), 6, 1) for x in (-22, 22)] if nose else []
    return features(half, y, *eyes, *nostrils, (LINE, [(u * 1.05, 100 + (v - 100) * 1.14) for u, v in lips], 8, 1), (flat(TOTEM_DARK), lips, 6, 3),
                    *teeth([step * k for k in (-1.5, -0.5, 0.5, 1.5)], step * 0.42, 62, 128))


BIG_NOSE = dict(eye=(66, 52), apart=108, mouth=104, nose=True)


def zigzag(half, y, look, ups):
    """A painted line that goes up and down across each side"""
    low, high = y[0] + 14, y[1] - 14
    at = [(-half + 6 + (2 * half - 12) * k / ups, high if k % 2 else low) for k in range(ups + 1)]
    w = half * 0.09
    bars = [[(a[0] - w, a[1]), (a[0] + w, a[1]), (b[0] + w, b[1]), (b[0] - w, b[1])] for a, b in zip(at, at[1:])]
    inside = lambda x: max(-half + 2, min(half - 2, x))
    return [through(flat(look), [(inside(x), v) for x, v in bar], half + 2) for bar in bars]


def carved(half, y, face, turn=0, **how):
    """One stone of a totem, the same face on its four sides, turned a little"""
    pieces = [pillar(TOTEM, half, y, 18), *all_round(face(half, y, **how))]
    return [p.turned("y", turn) for p in pieces]


def painted(half, y, look, ups, turn=0):
    return [p.turned("y", turn) for p in (pillar(TOTEM_STONE, half, y, 16), *all_round(zigzag(half, y, look, ups)))]


def totem_1():
    return whole(0x169939BB, carved(209, (0, 218), square_eyes) + painted(209, (214, 368), SLATE_DARK, 5))


def totem_2():
    """Two stones of one that fell over"""
    stones = carved(236, (0, 396), round_eyes, **BIG_NOSE) + carved(222, (394, 776), square_eyes, 6)
    ends = [pillar(flat(TOTEM_DARK), 214, (-3, 20), 0), pillar(flat(TOTEM_DARK), 200, (750, 779), 0).turned("y", 6)]
    return whole(0x4CA5D12C, [p.turned("x", -90).moved(0, 239, 388) for p in stones + ends])


def totem_3():
    return whole(0x0B96A017, painted(205, (0, 372), OCHRE, 3, -2) + carved(236, (366, 766), square_eyes, 5)
                 + carved(207, (760, 980), round_eyes, -3, mouth=176) + painted(207, (976, 1118), OCHRE, 4, -3))


def totem_5():
    return whole(0x54713E18, carved(214, (0, 370), round_eyes, look=GLASS_DULL) + carved(243, (364, 772), round_eyes, -5, **BIG_NOSE)
                 + carved(212, (766, 1116), round_eyes, 3) + carved(220, (1110, 1488), square_eyes, -1))


MODELS = {
    "ankh": ankh, "obelisk": lambda: whole(0x51108BBB, needle(251, 0.76)), "fat obelisk": lambda: whole(0x7A929D34, needle(382, 0.75)),
    "sphinx": sphinx, "pot 1": lambda: whole(0xF470D6BB, pot((-190, -30, 180), (150, 190, -215), 0.98)),
    "pot 2": lambda: whole(0x7EB232E2, pot((-215, -40, -215), (250, 262, 262), 1.3)),
    "bridge": bridge, "doorway": doorway, "hut": hut, "lantern": lantern, "stone lantern": stone_lantern, "pagoda": pagoda,
    "baddie": baddie, "thinker": thinker, "phoenix": phoenix, "booth": booth,
    "totem 1": totem_1, "totem 2": totem_2, "totem 3": totem_3, "totem 5": totem_5,
}
