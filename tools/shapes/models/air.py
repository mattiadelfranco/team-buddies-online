"""What flies: the plane and the biplane, the microlite, the helicopter and the two jump jets, and the two stealth bombers,
which share their shape and their wheels."""
import math
from shapes.animal_parts import Upright, oval
from shapes.palette import (BRIGHT_METAL, BRIGHT_RED, DARK, DIM_METAL, ENAMEL, HAT_BLACK, HAT_SHEEN, HULL, JACKET, JACKET_DARK, LEAD, METAL, NIGHT, PALE, PANEL,
                            SCARF, SCARF_EDGE, STEALTH, WHITE, YELLOW, flat)
from shapes.scenery_parts import patch
from shapes.solid import MIDDLE, block, both, lofted, part, rect, rod, slab, turned_on
from shapes.tank_parts import TILTED
from shapes.vehicle_parts import lying_on, opening, wheel

ASKEW = ((0, 1, 0), (0.025, 0, -1), (1, 0, 0.025))
LEANING = ((0, 0.976, -0.219), (0, 0.219, 0.976), (-1, 0, 0))     # how the wheels under a plane lie
LEANING_ASKEW = ((0.024, 0.975, -0.219), (0.005, 0.219, 0.976), (-1, 0.025, 0))


def ring(low, middle, high, half):
    """The outline across a fuselage: flat below, its sides widest at `middle`, a ridge along its top"""
    side = middle + 0.6 * (high - middle)
    return [(-0.45 * half, low), (0.45 * half, low), (half, middle), (0.78 * half, side), (0, high), (-0.78 * half, side), (-half, middle)]


def wing(look, tip, shoulder, root, r=12):
    """Both wings in one: each of the three (x, back, front, below, above)"""
    outline = lambda back, front, low, high: [(back, low), (front, low), (front, high), (back + 0.3 * (front - back), high + 6), (back, high - 6)]
    ends = [tip, shoulder, root]
    return lofted(look, "x", [(way * x, outline(*rest)) for way in (-1, 1) for x, *rest in ends], r)


def leaning(piece, degrees, y, z):
    return piece.turned("x", degrees).moved(0, y, z)


# ---------------------------------------------------------------- the plane, the biplane and its crew
def nose(z, y, r):
    """The dark ring at the front with the hub that the propeller sits on"""
    return [turned_on(flat(DARK), "z", (0, y, z), [(-14, r), (4, r)], 3), turned_on(HULL, "z", (0, y, z), [(-10, r * 0.72), (16, r * 0.6)], 6)]


def tail(back, front, y, fin):
    flat_ = wing(PANEL, (224, back + 5, back + 200, y - 30, y + 28), (120, back, back + 270, y - 34, y + 34), (30, back, front, y - 38, y + 42))
    return [flat_, slab(HULL, "x", fin, -15, 15, 10, 26)]


def wheels_under():
    return {"right wheel": part(0x23615344, (192, -194, 259), wheel((192, -194, 259), 124, 66), turn=LEANING_ASKEW),
            "left wheel": part(0x7195E60E, (-172, -194, 259), wheel((-172, -194, 259), 124, 66), turn=LEANING),
            "back wheel": part(0xF37FCD18, (0, -207, -445), wheel((0, -207, -445), 92, 48), turn=LEANING)}


def plane():
    body = lofted(HULL, "z", [(-612, ring(70, 120, 165, 48)), (-480, ring(-80, 50, 152, 118)), (-215, ring(-138, 40, 148, 176)),
                              (0, ring(-108, 95, 196, 182)), (330, ring(-46, 100, 318, 182))], 30)
    cowl = lofted(PANEL, "z", [(322, ring(-46, 100, 324, 187)), (440, ring(22, 145, 276, 124)), (470, ring(60, 160, 246, 84))], 26, 6)
    hood = lofted(HULL, "z", [(4, ring(90, 150, 262, 158)), (326, ring(60, 140, 322, 168))], 24, 14)
    fin = [(-645, 385), (-575, 462), (-440, 470), (-272, 282), (-520, 200), (-604, 170)]
    return {"body": part(0x677F4F01, MIDDLE, [body, hood, cowl, *nose(478, 160, 66), leaning(opening(MIDDLE, 104), 12, 182, -112),
                                             wing(HULL, (549, 138, 305, -38, -8), (435, 60, 388, -54, 6), (80, 40, 390, -84, 78)), *tail(-606, -272, 220, fin)],
                         turn=((0, -0.025, 1), (0, 1, 0.025), (1, 0, 0))), **wheels_under()}


def biplane():
    body = lofted(HULL, "z", [(-906, ring(20, 65, 112, 48)), (-755, ring(-158, -20, 75, 118)), (-470, ring(-206, -40, 70, 176)),
                              (0, ring(-140, 70, 192, 182)), (330, ring(-46, 100, 262, 182))], 30)
    cowl = lofted(PANEL, "z", [(322, ring(-40, 108, 326, 187)), (436, ring(28, 160, 286, 124)), (464, ring(68, 170, 256, 84))], 26, 6)
    fin = [(-935, 305), (-868, 382), (-732, 393), (-560, 205), (-812, 128), (-896, 92)]
    lower = wing(HULL, (549, 140, 312, -38, -8), (435, 64, 390, -54, 6), (80, 44, 392, -84, 92))
    upper = wing(HULL, (549, -92, 82, -22, 12), (435, -168, 162, -36, 26), (170, -172, 164, -40, 62))
    post = block(HULL, (-88, 88), (200, 350), (20, 290), 16)
    return {"body": part(0x8BD4E2CB, MIDDLE,
                         [body, cowl, *nose(472, 172, 66), leaning(opening(MIDDLE, 112), 14, 146, -190), leaning(lower.moved(0, 0, -216), 8, 0, 216),
                          leaning(upper, 13, 362, 140), post, *tail(-898, -560, 142, fin)], turn=ASKEW), "crew": crew()}


def flier(hat):
    """One of the two brothers in the biplane, as far as one sees him: a black mask, a scarf with two ends over a green jacket"""
    body = Upright(JACKET, 96, -6, 236)
    mask = [(0, 200), (18, 193), (44, 204), (92, 186), (92, 150), (74, 136), (58, 160), (38, 140), (18, 160), (0, 150)]
    ends = [[(28, 112), (54, 112), (54, 6), (28, 6)], [(58, 106), (82, 106), (82, 0), (58, 0)]]

    def end(edge):
        """An end of the scarf: rust around, yellow, two red stripes"""
        x, y = (edge[0][0], edge[1][0]), (edge[2][1], edge[0][1])
        return [body.painted(SCARF_EDGE, edge, layer=4), body.painted(SCARF, rect(x[0] + 4, x[1] - 4, y[0] + 4, y[1] - 4), layer=5),
                body.painted(BRIGHT_RED, *(rect(x[0] + 4, x[1] - 4, y[0] + v, y[0] + v + 13) for v in (14, 38)), layer=6)]
    return [body.body(), body.band(DARK, -10, 34, axis="y"), body.band(JACKET_DARK, 34, 42, axis="y"), body.band(DARK, 124, 240, axis="y"),
            body.painted(WHITE, rect(-93, 93, 126, 216), layer=2), body.painted(DARK, [*mask, *((-x, y) for x, y in mask[-2:0:-1])], layer=3),
            body.painted(WHITE, oval(30, 178, 6, 5, 10), oval(-30, 178, 6, 5, 10), layer=4), body.band(SCARF_EDGE, 98, 128, 2, "y"),
            body.band(SCARF, 103, 124, 3, "y"), *(q for edge in ends for q in end(edge)), *hat]


def crew():
    """Two brothers, one behind the other: a top hat, and a helmet in black and white squares"""
    on_hat = lambda turn, y: ((math.sin(turn), 0, math.cos(turn)), 77 + (y - 226) * 0.13, y)

    def sheen(turn, y):
        way, r, y = on_hat(turn, y)
        return (way[0] * (r + 2), y, way[2] * (r + 2)), way
    top_hat = [turned_on(HAT_BLACK, "y", (0, 0, 0), [(214, 124), (227, 124)], 5, 28), turned_on(HAT_BLACK, "y", (0, 0, 0), [(222, 77), (354, 94)], 6, 28),
               *(patch(flat(HAT_SHEEN), sheen, turn, (238, 340)) for turn in ((0.5, 0.75), (0.85, 0.93)))]

    def dome(turn, up, lift=0.0):
        way = (math.sin(turn) * math.cos(up), math.sin(up), math.cos(turn) * math.cos(up))
        return (way[0] * (124 + lift), 172 + way[1] * (112 + lift), way[2] * (124 + lift)), way
    ROWS = (0, 0.42, 0.84, 1.28)
    squares = [patch(flat(DARK), lambda t, u: dome(t, u, 2), (math.tau * k / 8, math.tau * (k + 1) / 8), up) for row, up in enumerate(zip(ROWS, ROWS[1:]))
               for k in range(row % 2, 8, 2)]
    helmet = [turned_on(WHITE, "y", (0, 0, 0),
                        [(160, 120), (172, 124), *((172 + 112 * math.sin(a), 124 * math.cos(a)) for a in (math.pi / 2 * n / 8 for n in range(1, 8))), (284, 6)],
                        0, 32), *squares]
    seated = lambda pieces, back: [leaning(p.moved(0, 0, -back), 12.65, 162, -115) for p in pieces]
    return part(0x0B7A2B3F, (0, 162, -115), seated(flier(top_hat), 57) + seated(flier(helmet), 304), turn=LEANING)


# ---------------------------------------------------------------- the microlite
def microlite():
    high = [(-138, -168), (138, -168), (184, -86), (190, 102), (84, 308), (-84, 308), (-190, 102), (-184, -86)]
    front = [(-122, -84), (122, -84), (146, 96), (64, 262), (-64, 262), (-146, 96)]
    seat = [(-170, -28), (170, -28), (140, 224), (-140, 224)]
    grille = [turned_on(flat(DARK), "z", MIDDLE, [(-5, 1), (4, 1)], 0, 24).each(lambda p: (p[0] * 118, p[1] * 176 + 76, p[2]), lambda w: w),
              *both(slab(flat(PALE), "z", [(22, -60), (52, -60), (52, 212), (22, 212)], 0, 14, 5))]
    cabin = [slab(HULL, "z", high, -222, -30, 20, 30), slab(flat(DARK), "z", [(x * 1.12, 80 + (y - 80) * 1.1) for x, y in front], -34, -26),
             slab(flat(LEAD), "z", front, -32, -20), slab(HULL, "y", seat, -168, -88, 16, 26),
             slab(flat(PALE), "y", [(-126, -26), (126, -26), (106, 190), (-106, 190)], -92, -84),
             *(p.moved(0, 0, -222).each(lambda p: (p[0], p[1], -444 - p[2]), lambda w: (w[0], w[1], -w[2])) for p in grille)]
    sail = lambda a, high_: [(-a, 352), (a, 352), (0, 352 + high_)]
    at = lambda z: sail(511 * (544 - z) / 831, 192 * (544 - z) / 831)
    far = lambda look, a, b, by=0: lofted(look, "z", [(a, at(a - by)), (b, at(b - by))], 10, 5)
    stick = [rod(HULL, (0, -160, 238), (0, 10, 230), 18), turned_on(PANEL, "y", (0, 20, 240), [(-22, 18), (4, 36), (32, 8)], 6, 16)]
    return {"stick": part(0x25319EED, MIDDLE, stick), "cabin": part(0xFE63065D, (0, 308, -127), cabin, turn=TILTED),
            "sail": part(0x4DBCDE78, (0, 352, 224), [far(HULL, -287, 290), far(flat(DARK), 278, 318, 6), far(PANEL, 306, 536)]),
            "right wheel": part(0x3213C579, (192, -274, -249), wheel((192, -274, -249), 94, 50)),
            "left wheel": part(0x2339B2A1, (-192, -274, -249), wheel((-192, -274, -249), 94, 50)),
            "front wheel": part(0xECAF28BB, (0, -274, 224), wheel((0, -274, 224), 94, 50))}


# ---------------------------------------------------------------- the helicopter
def helicopter():
    house = lambda low, high, top, a, b: [(-a, low), (a, low), (b, high), (0, top), (-b, high)]
    tail_ = lofted(HULL, "z", [(-484, house(-106, -70, -48, 34, 46)), (-330, house(-130, -20, 80, 78, 112)), (0, house(-258, 80, 236, 150, 238))], 26)
    cabin = lofted(PANEL, "z", [(-12, house(-262, 82, 240, 154, 242)), (142, house(-262, 82, 240, 154, 242))], 22, 14)
    floor = slab(PANEL, "x", [(120, -262), (492, -262), (492, -127), (120, -127)], -172, 172, 18, 22)
    front = lofted(HULL, "z", [(508, [(-168, -250), (168, -250), (168, 0), (-168, 0)]), (638, [(-84, -186), (84, -186), (84, -70), (-84, -70)])], 22, 12)
    box = lambda look, back, front, by: lofted(look, "z", [(z, [(-168 - by, -250 - by), (168 + by, -250 - by), (168 + by, by), (-168 - by, by)]) for z in (back, front)], 22, 6)
    dash, band = box(PANEL, 446, 500, 0), box(flat(DARK), 494, 516, 3)
    side = lofted(PANEL, "x", [(150, [(0, -190), (318, -140), (318, -122), (140, -120), (0, -160)]), (428, [(0, -224), (92, -224), (92, -212), (40, -209), (0, -212)])], 8, 6)
    pod = lofted(LEAD, "z", [(30, [(230, -248), (336, -248), (283, -200)]), (262, [(278, -224), (288, -224), (283, -218)])], 8, 4)
    skid = [(-84, -392), (560, -392), (470, -262)]
    legs = both(rod(DARK, (226, -384, -74), (226, -384, 552), 15), rod(DARK, (150, -256, -8), (226, -384, -74), 15), rod(DARK, (150, -256, 470), (226, -384, 552), 15))
    fin = slab(PANEL, "x", [(-484, -56), (-560, 188), (-520, 280), (-326, 80)], -14, 14, 9, 24)
    plate = slab(HULL, "y", [(-234, -462), (-50, -402), (50, -402), (234, -462), (50, -488), (-50, -488)], -112, -92, 7, 12)
    ahead = [(-100, 22), (0, 22), (0, 56), (84, 0), (0, -56), (0, -22), (-100, -22)]
    mark = both(slab(flat(PALE), "x", ahead, -4, 8).turned("z", -14).turned("y", -20).moved(178, -34, -150))
    return {"body": part(0x3079BEB6, MIDDLE, [tail_, cabin, floor, dash, band, front, *both(side), *both(pod), *legs, fin, plate, *mark,
                                             slab(flat(HULL), "y", [(-120, 150), (120, 150), (120, 440), (-120, 440)], -130, -122), opening((0, -122, 296), 112)])}


# ---------------------------------------------------------------- the jump jets
def jump_jet(hull, panel, **only):
    six = lambda low, middle, high, top, a, b: [(-a, low), (0, low - 0.3 * (middle - low)), (a, low), (b, middle), (a, high), (0, top), (-a, high), (-b, middle)]
    nose_ = lofted(panel, "z", [(128, six(-78, 64, 206, 262, 144, 206)), (418, six(-78, 64, 206, 262, 144, 204)), (556, six(-8, 6, 20, 26, 12, 18))], 26)
    body = lofted(hull, "z", [(-598, six(112, 150, 190, 200, 90, 130)), (-350, six(30, 130, 240, 262, 130, 175)), (134, six(-76, 70, 230, 268, 144, 200))], 26)
    glass = lofted(ENAMEL, "z", [(130, [(-142, 200), (142, 200), (142, 330), (0, 440), (-142, 330)]), (424, [(-140, 190), (140, 190), (138, 208), (0, 262), (-138, 208)])], 18, 10)
    intake = lambda look, a, b, by=0: lofted(look, "z", [(a, [(140, -70 + by), (276 - by, -78 + by), (358 - by, 64), (296 - by, 200 - by), (140, 200 - by)]),
                                                         (b, [(140, -70 + by), (276 - by, -78 + by), (358 - by, 64), (296 - by, 200 - by), (140, 200 - by)])], 16, 8)
    plate = lambda x, back, front, low, high: (x, [(back, low), (front, low), (front, high), (back, high)])
    right = lofted(hull, "x", [plate(130, -352, 134, 214, 268), plate(610, -300, 72, 74, 122), plate(734, -250, 0, 70, 92)], 10)
    inset = lambda look, by, up: lofted(flat(look), "x", [plate(170 + by, -314 + by, 98 - by, 230, 257 + up), plate(600 - by, -268 + by, 48 - by, 80, 125 + up)], 6, 3)
    fin = [(-655, 505), (-495, 512), (-352, 262), (-540, 230), (-606, 180)]
    tail_ = wing(panel, (240, -612, -408, 196, 262), (120, -606, -360, 196, 268), (30, -600, -340, 196, 272))
    pod = both(turned_on(LEAD, "z", (414, 90, 0), [(-146, 40), (-100, 60), (40, 60), (88, 26)], 10, 16))
    wheels = {"right wheel": part(0xC7499792, (250, -207, -291), wheel((250, -196, -291), 81, 44), turn=LEANING_ASKEW),
              "front wheel": part(0x0186A9D1, (0, -194, 255), wheel((0, -194, 255), 80, 47), turn=LEANING),
              "left wheel": part(0xBBDF9CCD, (-275, -194, -278), wheel((-275, -194, -278), 80, 46), turn=LEANING_ASKEW)}
    pieces = [body, nose_, glass, *both(intake(hull, 4, 132), intake(flat(DARK), 120, 136, 26)), *both(right, inset(DARK, 0, 2), inset(panel, 22, 6)),
              tail_, slab(panel, "x", fin, 0, 28, 10, 26), *pod, opening((0, 269, -60), 118)]
    return {"body": part(0x5DCBA0B7, MIDDLE, pieces, turn=ASKEW, **only), **({} if only else wheels)}


# ---------------------------------------------------------------- the stealth plane
TIP, HUMP = 722, 270         # how far ahead the nose ends, and where it begins
SLOPE = ((-190, 163, -136), (190, 163, -136), (0, -14, -312))     # behind the seat, down to the tail
SEAT = leaning(opening(MIDDLE, 124), -17.5, 116, 130)


def across_nose(z):
    """The nose there: always the same shape, smaller and smaller"""
    size = max((TIP + 22 - z) / (TIP + 22 - HUMP), 0.05)
    return [(x * size, -56 + (y + 56) * size) for x, y in ((-192, -62), (192, -62), (192, -34), (118, 66), (0, 170), (-118, 66), (-192, -34))]


def arrowhead(hull, *nose_):
    """A flat wing like an arrow's head; on it the back, high behind the seat, and before the seat a hump that runs out into the nose.
    nose_: its colours from the hump on, each (look, back, front, how round its ends are)"""
    rim = [(-81, 548), (81, 548), (594, -500), (560, -520), (196, -514), (80, -306), (-80, -306), (-196, -514), (-560, -520), (-594, -500)]
    back_ = lambda half, top, y: [(-half, -40), (half, -40), (top, y), (-top, y)]
    middle = lofted(hull, "z", [(-312, back_(92, 76, -14)), (-136, back_(300, 190, 163)), (-40, back_(330, 190, 167)), (290, back_(206, 114, 62))], 34)
    ridge = lofted(hull, "z", [(-506, [(150, -44), (226, -44), (191, -24)]), (-136, [(60, -44), (414, -44), (190, 165)]), (30, [(60, -44), (350, -44), (150, 120)])], 34)
    return [slab(hull, "y", rim, -63, -24, 14, 24), middle, *both(ridge),
            *(lofted(look, "z", [(back, across_nose(back)), (front, across_nose(front))], 24, end) for look, back, front, end in nose_)]


def stealth():
    side = ((230, 50, -290), (360, -24, -300), (270, 74, -170))          # from the back's side over to the wing
    pane = lambda by: [(-150 - by, -146 + by), (150 + by, -146 + by), (74 + by, -286 - by), (-74 - by, -286 - by)]
    cos, sin = math.cos(math.radians(-14)), math.sin(math.radians(-14))
    arrow = lambda by: [(-24 - by, 112 + by), (24 + by, 112 + by), (24 + by, -26 + by), (66 + 2 * by, -26 + by), (0, -128 - 1.8 * by), (-66 - 2 * by, -26 + by), (-24 - by, -26 + by)]
    pointer = lambda by: [(284 + 0.88 * (x * cos - z * sin), -276 + 0.88 * (x * sin + z * cos)) for x, z in arrow(by)]
    return {"body": part(0x9D481954, MIDDLE, [*arrowhead(STEALTH, (STEALTH, HUMP, 536, 10), (flat(DARK), 524, 588, 5), (YELLOW, 578, TIP, 8)),
                                             lying_on(DARK, pane(16), *SLOPE, 12), lying_on(YELLOW, pane(0), *SLOPE, 16),
                                             *both(lying_on(DARK, pointer(18), *side, 10), lying_on(PALE, pointer(0), *side, 14)), SEAT]),
            "front wheel": part(0x292DC64A, (0, -171, 494), wheel((0, -171, 494), 94, 50)),
            "back wheels": part(0x12705BD4, (364, -171, -362), wheel((364, -171, -362), 94, 50))}


def screw(x, z, r, plane, thick):
    """One of the screws that hold the metal bands: a head with a slot in it"""
    ring_ = lambda r: [(x + r * math.cos(k * math.pi / 8), z + r * math.sin(k * math.pi / 8)) for k in range(16)]
    slot = [(x + r * (a * 0.8 - b * 0.55), z + r * (a * 0.55 + b * 0.8)) for a, b in ((-0.8, -0.16), (0.8, -0.16), (0.8, 0.16), (-0.8, 0.16))]
    return [lying_on(look, outline, *plane, thick + more) for look, outline, more in ((DARK, ring_(r * 1.3), 0), (BRIGHT_METAL, ring_(r), 3), (DARK, slot, 6))]


def second_stealth():
    """The same plane in night blue metal: light runs over it in bands, and bands with screws hold the nose and the wings"""
    WING = ((0, -24, 0), (100, -24, 0), (0, -24, 100))
    RIDGE = ((226, -44, -506), (414, -44, -136), (190, 165, -136))        # from the back's side down to the wing
    FLANK = ((330, -40, -40), (190, 167, -40), (206, -40, 290))           # beside the seat
    TOP = ((-190, 165, -136), (190, 165, -136), (0, 167, -40))
    NOSE = tuple((x, y, z) for z, (x, y) in ((380, across_nose(380)[4]), (380, across_nose(380)[3]), (420, across_nose(420)[3])))
    INNER = ((150, -44, -506), (60, -44, -136), (190, 165, -136))         # and down to the gap between the wings

    def shine(plane, wide, narrow, thick):
        between = [tuple((a + b) / 2 for a, b in zip(p, q)) for p, q in zip(wide, narrow)]
        return [lying_on(look, outline, *plane, thick + 3 * k) for k, (look, outline) in enumerate(((DIM_METAL, wide), (METAL, between), (BRIGHT_METAL, narrow)))]
    pane = lambda by: [(-150 - 1.6 * by, -150 + by), (150 + 1.6 * by, -150 + by), (0, -276 - 1.6 * by)]
    wings = [lying_on(DARK, [(196, -512), (242, -512), (408, -152), (372, -152)], *WING, 5),
             *shine(WING, [(306, -506), (478, -508), (540, -400), (452, -218)], [(376, -506), (406, -506), (500, -316), (484, -284)], 4),
             lying_on(DARK, [(224, -482), (372, -186), (296, -186), (200, -430)], *RIDGE, 6),
             lying_on(METAL, [(222, -466), (362, -194), (308, -194), (210, -420)], *RIDGE, 10),
             *shine(RIDGE, [(200, -330), (200, -360), (292, -156), (214, -156)], [(200, -342), (200, -350), (262, -156), (244, -156)], 5),
             lying_on(DARK, [(92, -306), (188, -486), (188, -396), (146, -306)], *INNER, 6),
             lying_on(METAL, [(108, -316), (182, -462), (182, -402), (140, -316)], *INNER, 10),
             *(q for x, z in ((127, -336), (160, -408)) for q in screw(x, z, 14, INNER, 13)),
             *(q for x, z in ((236, -402), (276, -318), (316, -234)) for q in screw(x, z, 17, RIDGE, 13)),
             *shine(FLANK, [(164, 56), (136, 136), (244, 186), (278, 96)], [(156, 82), (146, 110), (254, 158), (266, 126)], 5),
             *(q for x in (36, 84) for q in screw(x, 380, 19, NOSE, 5))]
    return {"body": part(0xBC43C83D, MIDDLE, [*arrowhead(NIGHT, (NIGHT, HUMP, 330, 5), (METAL, 322, 440, 5), (flat(DARK), 432, 466, 5), (NIGHT, 458, TIP, 8)), *both(*wings),
                                             *shine(TOP, [(-180, -128), (180, -128), (180, -56), (-180, -56)], [(-180, -106), (180, -106), (180, -82), (-180, -82)], 4),
                                             lying_on(DARK, pane(18), *SLOPE, 12), lying_on(METAL, pane(0), *SLOPE, 16),
                                             lying_on(DARK, [(-26, -224), (-14, -232), (26, -176), (14, -168)], *SLOPE, 19), SEAT])}


MODELS = {"plane": plane, "biplane": biplane, "microlite": microlite, "helicopter": helicopter, "jump jet": lambda: jump_jet(HULL, PANEL),
          "stealth jump jet": lambda: jump_jet(YELLOW, STEALTH, only=("STEA", 1216)), "stealth plane": stealth, "second stealth plane": second_stealth}
