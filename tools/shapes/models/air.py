"""What flies: the plane and the biplane, the microlite, the helicopter and the two jump jets. Of the second stealth bomber only the
wheels are here, which it shares with the first: its body keeps the picture it has."""
import math
from hd_arms import cross, sub
from shapes.palette import DARK, ENAMEL, HULL, LEAD, PALE, PANEL, STEALTH, YELLOW, flat
from shapes.solid import MIDDLE, block, both, lofted, part, rod, slab, turned_on
from shapes.tank_parts import TILTED
from shapes.vehicle_parts import opening, wheel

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


# ---------------------------------------------------------------- the plane, the biplane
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
    return {"body": part(0x8BD4E2CB, MIDDLE, [body, cowl, *nose(472, 172, 66), leaning(opening(MIDDLE, 112), 14, 146, -190), leaning(lower.moved(0, 0, -216), 8, 0, 216),
                                             leaning(upper, 13, 362, 140), post, *tail(-898, -560, 142, fin)], turn=ASKEW)}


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
def lying_on(look, outline, a, b, c, thick=6):
    """A mark seen from above as an outline [(x, z)...], on the plane through three points"""
    n = cross(sub(b, a), sub(c, a))
    height = lambda x, z: a[1] - (n[0] * (x - a[0]) + n[2] * (z - a[2])) / n[1]
    return slab(flat(look), "y", outline, -30, thick).each(lambda p: (p[0], p[1] + height(p[0], p[2]), p[2]), lambda w: w)


def stealth():
    """A flat wing like an arrow's head; on it the back, high behind the seat, and before the seat a hump that runs out into the nose"""
    TIP, HUMP = 722, 270
    rim = [(-81, 548), (81, 548), (594, -500), (560, -520), (196, -514), (80, -306), (-80, -306), (-196, -514), (-560, -520), (-594, -500)]

    def across(z):                                               # the nose there: always the same shape, smaller and smaller
        size = max((TIP + 22 - z) / (TIP + 22 - HUMP), 0.05)
        return [(x * size, -56 + (y + 56) * size) for x, y in ((-192, -62), (192, -62), (192, -34), (118, 66), (0, 170), (-118, 66), (-192, -34))]
    nose_ = lambda look, back, front, end=5: lofted(look, "z", [(back, across(back)), (front, across(front))], 24, end)
    back_ = lambda half, top, y: [(-half, -40), (half, -40), (top, y), (-top, y)]
    middle = lofted(STEALTH, "z", [(-312, back_(92, 76, -14)), (-136, back_(300, 190, 163)), (-40, back_(330, 190, 167)), (290, back_(206, 114, 62))], 34)
    ridge = lofted(STEALTH, "z", [(-506, [(150, -44), (226, -44), (191, -24)]), (-136, [(60, -44), (414, -44), (190, 165)]), (30, [(60, -44), (350, -44), (150, 120)])], 34)
    slope = ((-190, 163, -136), (190, 163, -136), (0, -14, -312))
    side = ((230, 50, -290), (360, -24, -300), (270, 74, -170))          # from the back's side over to the wing
    pane = lambda by: [(-150 - by, -146 + by), (150 + by, -146 + by), (74 + by, -286 - by), (-74 - by, -286 - by)]
    cos, sin = math.cos(math.radians(-14)), math.sin(math.radians(-14))
    arrow = lambda by: [(-24 - by, 112 + by), (24 + by, 112 + by), (24 + by, -26 + by), (66 + 2 * by, -26 + by), (0, -128 - 1.8 * by), (-66 - 2 * by, -26 + by), (-24 - by, -26 + by)]
    pointer = lambda by: [(284 + 0.88 * (x * cos - z * sin), -276 + 0.88 * (x * sin + z * cos)) for x, z in arrow(by)]
    return {"body": part(0x9D481954, MIDDLE, [slab(STEALTH, "y", rim, -63, -24, 14, 24), middle, *both(ridge), nose_(STEALTH, HUMP, 536, 10), nose_(flat(DARK), 524, 588), nose_(YELLOW, 578, TIP, 8),
                                             lying_on(DARK, pane(16), *slope, 12), lying_on(YELLOW, pane(0), *slope, 16),
                                             *both(lying_on(DARK, pointer(18), *side, 10), lying_on(PALE, pointer(0), *side, 14)),
                                             leaning(opening(MIDDLE, 124), -17.5, 116, 130)]),
            "front wheel": part(0x292DC64A, (0, -171, 494), wheel((0, -171, 494), 94, 50)),
            "back wheels": part(0x12705BD4, (364, -171, -362), wheel((364, -171, -362), 94, 50))}


MODELS = {"plane": plane, "biplane": biplane, "microlite": microlite, "helicopter": helicopter, "jump jet": lambda: jump_jet(HULL, PANEL),
          "stealth jump jet": lambda: jump_jet(YELLOW, STEALTH, only=("STEA", 1216)), "stealth plane": stealth}
