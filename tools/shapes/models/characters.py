"""The characters of a battle that have no Buddy's body: the baddies, Hooley, the general and his two machines, the frozen scientist"""
import math

from shapes.animal_parts import Barrel, Body, Box, FOOT, Upright, across, oval, part, quads, smooth, tube
from shapes.palette import (BADGE, BOOT, BUCKLE, BUTTON, COAT, DARK, GENERAL, GLOVE, HAIR, HELMET, HOOD, HOOLEY, HOOLEY_FOOT, LAB_BOOT, LAB_COAT, LAB_SEAM,
                            MECH, MECH_GLASS, MECH_LOW, MITTEN, PALE, SHEET_WHITE, SHIRT, STEEL, TIE, WHITE)
from shapes.solid import MIDDLE, block, both, rect, slab, turned_on

AHEAD = ((0, 0, 1), (0, 1, 0), (1, 0, 0))      # a mesh whose first axis is ahead
LEANING = ((0, 1, 0.025), (-1, 0, 0), (0, 0.025, -1))
UP = ((0, 1, 0), (0, 0, 1), (-1, 0, 0))        # ... is up, as a Buddy's body has it


# ---------------------------------------------------------------- hands and boots
def hand(mesh, side, **place):
    """A fist with its thumb under it, around the wrist"""
    fist = tube(GLOVE, [(-2, 4, 42, 44, 32), (18, 7, 44, 47, 35), (38, 4, 44, 44, 32)], side=(0, 0, 1))
    thumb = tube(GLOVE, [(-8, -14, 18, 18, 16), (0, -36, 32, 18, 15), (6, -48, 42, 13, 11)])
    pieces = [fist, thumb]
    return part(mesh, MIDDLE, pieces if side > 0 else [p.mirrored() for p in pieces], turn=AHEAD, **place)


def fingers(mesh, side, **place):
    """What of a hand that opens lies over the fist"""
    bar = tube(GLOVE, [(0, 14, 14, 26, 20), (18, 15, 14, 27, 21), (36, 14, 14, 26, 20)], side=(0, 0, 1))
    return part(mesh, MIDDLE, [bar if side > 0 else bar.mirrored()], turn=AHEAD, **place)


def buddy_fingers(name, right, left):
    """Of those whose fingers are the Buddies' own meshes. right, left: how far before each the loaded model has its name"""
    return {"right fingers": fingers(0xC5B1B13F, 1, only=(name, right)), "left fingers": fingers(0x6A7A588C, -1, only=(name, left))}


def boot(mesh, outline, half, round_):
    """outline: what is seen of it from its side, as (how far ahead, how high)"""
    return part(mesh, MIDDLE, [slab(BOOT, "x", outline, -half, half, round_)], turn=FOOT)


def mitten(mesh, side):
    """What a Buddy that throws snow has over its hand: larger than this, its thumb apart"""
    palm = tube(MITTEN, [(4, 2, 2, 30, 25), (18, 8, 34, 50, 37), (22, 2, 88, 50, 40), (16, -20, 128, 38, 28)])
    thumb = tube(MITTEN, [(-10, -16, 34, 20, 18), (-20, -46, 54, 19, 17), (-20, -62, 72, 14, 12)])
    pieces = [palm, thumb]
    return part(mesh, MIDDLE, pieces if side > 0 else [p.mirrored() for p in pieces], turn=AHEAD)


def mittens():
    return {"right": mitten(0x78520BC8, 1), "left": mitten(0xA6F4B40F, -1)}


# ---------------------------------------------------------------- ghost
class Sheet(Body):
    """A cloth with a round top and a hem of points"""
    WRAPS = math.inf

    def __init__(self, look, half, top, hem, points, long):
        """hem: how high the cloth is between two points; long: how far these hang down"""
        around = [math.tau * k / (points * 4) for k in range(points * 4)]
        low = lambda k: hem - long * abs((k % 4) - 2) / 2
        ring = lambda r, y: [(half * r * math.cos(a), y(k), half * r * math.sin(a)) for k, a in enumerate(around)]
        dome = [ring(math.sin(t), lambda k, t=t: top - half * (1 - math.cos(t))) for t in (math.pi / 2 * n / 7 for n in range(8))]
        side = [ring(1, lambda k, n=n: low(k) + (top - half - low(k)) * n) for n in (0.66, 0.33, 0)]
        under = [ring(0.8, lambda k: low(k) + 14), ring(0, lambda k: hem + 10)]
        super().__init__(look, dome + side + under)

    def on_paper(self, p, way):
        return (p[0], p[1]) if p[2] > 1 and way[2] > 0.05 else None


def ghost():
    body = Sheet(SHEET_WHITE, 124, 419, 86, 9, 96)
    face = [*body.eyes(30, 270, 17, 34), body.painted(DARK, oval(-68, 246, 9, 8), layer=3)]
    return {"body": part(0xAA575052, (0, 90, 1), [p.moved(0, 90, 1) for p in (body.body(), *face)], turn=UP),
            "right hand": hand(0x3341D8B1, 1, only=("GHOS", 2608)), "left hand": hand(0xE0AFB759, -1, only=("GHOS", 3056)),
            **buddy_fingers("GHOS", 2896, 3344)}


# ---------------------------------------------------------------- baddie
def baddie():
    """A Buddy made of boxes"""
    body = Box(COAT, (-124, 124), (110, 475), (-124, 124), 14)
    mask = [(-104, 338), (104, 338), (104, 424), (92, 438), (-92, 438), (-104, 424)]
    eye = [(24, 344), (58, 344), (58, 418), (24, 388)]
    spark = oval(40, 376, 8, 14, 12)
    plate = [(-46, 192), (46, 192), (46, 244), (-46, 244)]
    pieces = [body.body(), body.band(HOOD, 338, 480, axis="y"), body.band(DARK, 326, 340, 2, axis="y"), body.band(DARK, 206, 252, axis="y"),
              body.painted(DARK, mask, layer=3), body.painted(DARK, [(-24, 112), (24, 112), (24, 340), (-24, 340)]),
              body.painted(BUCKLE, eye, across(eye), layer=4), body.painted(WHITE, spark, across(spark), layer=5),
              body.painted(DARK, plate, layer=2), body.painted(BUCKLE, [(x * 0.78, 218 + (y - 218) * 0.62) for x, y in plate], layer=3)]
    heel, toe = [(-48, 33), (70, 43), (86, -22), (-27, -51)], [(0, -27), (145, -27), (145, 76), (0, 60)]
    return {"body": part(0xA2BA069D, (0, 83, 1), pieces, turn=UP),
            "left heel": boot(0xCA4F1728, heel, 54, 9), "left boot": boot(0x4D166337, toe, 71, 12),
            "right heel": boot(0xCAED4911, heel, 54, 9), "right boot": boot(0xE6D873AB, toe, 71, 12),
            "right hand": hand(0xF30909E6, 1), "left hand": hand(0x90988F46, -1),
            **buddy_fingers("BADD", 2348, 2800)}


# ---------------------------------------------------------------- Hooley, the alien
def hooley_foot(ankle, toe):
    """ankle, toe: where they are on the ground, (x, z)"""
    (x, z), (u, w) = ankle, toe
    far = math.dist(ankle, toe)
    across_ = ((w - z) / far, 0, (x - u) / far)
    line = [(x + (u - x) * t, y, z + (w - z) * t, a, b) for t, y, a, b in ((0.03, 74, 26, 22), (0.2, 47, 42, 34), (0.5, 32, 58, 31), (0.76, 34, 58, 33), (0.92, 24, 32, 22))]
    return tube(HOOLEY_FOOT, line, side=across_)


def hooley():
    body = Barrel(HOOLEY, 120, -222, 36, 80, 492)
    look_up = 33                               # its eyes look up a little, degrees
    ball = turned_on(HOOLEY, "z", (0, 0, 0), [(-22, 30), (-10, 68), (12, 74), (20, 66)], 14, 28)
    eye = slab(DARK._replace(ink=False), "z", oval(-6, -4, 46, 54, 28), 14, 23)
    light = slab(WHITE._replace(ink=False), "z", [(-6, -4), (-50, 0), (-48, 18), (-36, 38)], 18, 26)
    eyes = both(*(p.turned("x", -look_up).moved(108, 96, 520) for p in (ball, eye, light)))
    stalks = both(tube(HOOLEY, [(48, -40, 430, 46, 50), (66, 14, 474, 36, 34), (84, 62, 498, 26, 24), (98, 88, 508, 22, 20)]))
    front, back, middle = ((112, 90), (225, 265)), ((85, -170), (290, -225)), ((130, -15), (335, 85))
    left = lambda foot: tuple((-x, z) for x, z in foot)
    tilted = lambda s, c, z: ((0, 0, 1), (s, -c, 0), (-c, -s, 0)) if z else None
    return {"body": part(0x09D2F98B, MIDDLE, [body.body(), *stalks, *eyes], turn=AHEAD),
            "left front foot": part(0xCBEC0A99, (-85, 16, 93), [hooley_foot(*left(front))], turn=tilted(0.074, 0.997, 1)),
            "right front foot": part(0x89B93A2F, (90, 17, 93), [hooley_foot(*front)], turn=tilted(-0.147, 0.989, 1)),
            "a pair of feet": part(0x9CA25D60, (-132, 15, -225), [hooley_foot(*back), hooley_foot(*left(middle))], turn=((0, 0.049, 0.999), (0.195, -0.98, 0.048), (-0.981, -0.195, 0.01))),
            "the other pair": part(0xA5BDD232, (136, 15, -220), [hooley_foot(*left(back)), hooley_foot(*middle)], turn=tilted(-0.243, 0.97, 1))}


# ---------------------------------------------------------------- the general
def general():
    body = Upright(GENERAL, 122, 1, 402)
    chest = [(-106, 222), (106, 222), (117, 156), (-117, 156)]
    visor = [(-117, 224), (117, 224), (117, 292), (108, 304), (-108, 304), (-117, 292)]
    glass = [(-108, 222), (108, 222), (108, 284), (98, 294), (-98, 294), (-108, 284)]
    grin = [(-112, 229), (-104, 240), (-94, 280), (-80, 256), (-56, 234), (0, 250), (56, 234), (80, 256), (94, 280), (104, 240), (112, 229)]
    eye, pupil = oval(38, 268, 17, 17), oval(35, 266, 6, 7, 12)
    plate = [(-50, 82), (50, 82), (50, 134), (-50, 134)]
    pieces = [body.body(), body.band(HELMET, 222, 410, axis="y"), body.band(DARK, 104, 226, axis="y"), body.band(BUCKLE, 162, 216, 2, axis="y"),
              *body.edged(COAT, chest, 6, 3), body.painted(COAT, visor, layer=2), body.painted(DARK, glass, layer=3), body.painted(WHITE, grin, layer=4),
              body.painted(WHITE, eye, across(eye), layer=5), body.painted(DARK, pupil, across(pupil), layer=6),
              body.painted(DARK, plate, layer=3), body.painted(BUCKLE, [(x * 0.78, 108 + (y - 108) * 0.62) for x, y in plate], layer=4),
              *(body.lines(PALE, [(x, 26), (x, 98)], [(-x, 26), (-x, 98)], width=11, layer=1, on=body.on_rear) for x in (78, 104)),
              turned_on(BUCKLE, "y", (0, 0, 0), [(386, 44), (410, 32), (440, 20), (462, 18)], 6, 20),
              slab(BUCKLE, "z", [(-20, 452), (20, 452), (60, 482), (0, 604), (-60, 482)], -15, 15, 9)]
    heel, toe = [(-22, -49), (80, -27), (108, 20), (58, 46), (-36, 55)], [(0, -28), (153, -28), (122, 76), (50, 104), (0, 50)]
    return {"body": part(0xAE40C1EA, (0, 83, 1), [p.moved(0, 83, 1) for p in pieces], turn=UP),
            "left heel": boot(0x164A6411, heel, 68, 18), "left boot": boot(0xB58C8530, toe, 76, 26),
            "right heel": boot(0x500DBDA3, heel, 68, 18), "right boot": boot(0xBE0F59B8, toe, 76, 26),
            "right hand": hand(0xEE048A67, 1), "right fingers": fingers(0xED162192, 1),
            "left hand": hand(0xC25BBBCA, -1), "left fingers": fingers(0x17076467, -1)}


# ---------------------------------------------------------------- the frozen scientist
class Pictured(Upright):
    """A Buddy's body that wears the drawing of the scientist (SCIENT in game/hd): its paper is that picture, 64 wide and high, which
    goes once around him with his face in the middle. Half of it, from his forehead down, is what is on the body"""
    WRAPS = 20
    AROUND = [(0, 0), (60, 12), (112, 22.5), (180, 32)]      # so far around from the front (degrees) is so far from its middle
    FOREHEAD, BELT, A_DOT = 438, 187, 251 / 24                # how high its lines 32 and 56 are, and how high one of its dots is

    def height(self, v):
        return self.FOREHEAD - (v - 32) * self.A_DOT

    def on_paper(self, p, way):
        turn = math.degrees(math.atan2(p[0], p[2]))
        for (a, u), (b, w) in zip(self.AROUND, self.AROUND[1:]):
            if abs(turn) <= b:
                across_ = u + (w - u) * (abs(turn) - a) / (b - a)
                break
        return math.copysign(across_, turn), p[1]

    def drawn(self, look, *outlines, layer):
        """Outlines as they are in the picture, from its left and its top"""
        return self.painted(look, *([(32 - u, self.height(v)) for u, v in outline] for outline in outlines), layer=layer)

    def strap(self, look, top, high, layer):
        return self.band(look, self.height(top + high), self.height(top), layer, "y")


def frozen_scientist():
    """Stiff with cold, his hands up. He wears his picture as it is: each line here is one of the drawing's"""
    him = Pictured(SHIRT, 132, 108, 536, rows=24, sides=48)
    dots = lambda x, y, w, h: rect(x, x + w, y, y + h)
    collar = [(20.6, 43.8), (20, 46.4), (23, 48), (30, 52.6), (32.4, 52.4), (42.4, 47.4), (43.6, 45.4), (41.4, 43), (32, 41)]
    face = [(18.6, 32), (44.6, 32), (40.6, 34), (40, 37.6), (41, 40.4), (43.6, 42.6), (37.4, 43), (25.4, 43), (19.6, 42.6), (22, 40.4), (23, 37.6), (22.4, 34)]
    two = [(23.2, 49.6), (25.6, 49.6), (25.6, 51.4), (23.4, 51.4), (23.4, 53.4), (25.8, 53.4)]
    brow = [[(32 + k * 7.6, 33), (32 + k * 1.2, 33), (32 + k * 1.2, 35), (32 + k * 6.4, 34.6)] for k in (-1, 1)]
    pieces = [him.body(), him.strap(HAIR, 33, 9, 1), him.strap(DARK, 42, 1.2, 1), him.strap(LAB_SEAM, 45, 1.4, 1), him.strap(LAB_COAT, 46.4, 16.2, 1),
              him.strap(LAB_SEAM, 62.6, 1.4, 1), him.drawn(DARK, *quads([*collar, collar[0]], 1.2), layer=2), him.drawn(SHIRT, collar, layer=3),
              him.drawn(SHIRT, face, layer=4), him.drawn(DARK, *brow, *(oval(32 + k * 2.9, 37.8, 1.7, 3) for k in (-1, 1)), layer=5),
              him.drawn(SHIRT, *(oval(32 + k * 4.3, 36.9, 1.1, 0.9, 12) for k in (-1, 1)), layer=6),
              him.drawn(TIE, [(25, 43), (38.2, 43), (31.8, 50.2)], layer=5), him.drawn(LAB_SEAM, dots(31.2, 52, 1.6, 10.6), layer=4),
              him.drawn(DARK, dots(20.8, 47, 7.4, 9), layer=4), him.drawn(BADGE, dots(21.8, 48, 5.4, 7), layer=5),
              him.drawn(TIE, *quads(two, 1.1), *(oval(u, v, 0.55, 0.55, 12) for u, v in two), layer=6),
              him.drawn(BUTTON, *(oval(34, y, 2, 2, 12) for y in (54, 59)), layer=5)]
    shoe = [(0, 66, -62, 44, 60), (0, 62, 0, 58, 62), (0, 48, 62, 66, 46), (0, 38, 104, 56, 36)]
    foot = lambda x, turn: tube(LAB_BOOT, shoe).turned("y", turn).moved(x, 0, 34)
    fist = lambda x, y, z, tilt: [p.turned("z", tilt).moved(x, y, z)
                                  for p in (tube(SHIRT, [(0, -44, 0, 30, 36), (0, -6, 0, 42, 42), (0, 36, 0, 38, 38)]),
                                            tube(SHIRT, [(-22, -20, 34, 17, 15), (-26, 14, 48, 15, 14)]))]
    leaning = [p.moved(0, -him.BELT, 0).turned("x", 12).moved(-18, him.BELT, 32) for p in pieces]
    return {"whole": part(0x78238A37, MIDDLE, [*leaning, foot(-142, 38), foot(118, -38), *fist(-204, 346, 60, 24), *fist(174, 346, 30, -26)], turn=LEANING)}


# ---------------------------------------------------------------- his machines
SEAM = 396                                     # how high the line between their two halves is
CENTRE = (-7, 0, 18)


def lower_half():
    return turned_on(MECH_LOW, "y", CENTRE, [(94, 112), (182, 188), (SEAM - 2, 188)], 14, 32)


def machine_body(mesh, *upper):
    return part(mesh, (0, 83, 1), [p.moved(0, 83, 1) for p in (lower_half(), *upper)], turn=UP)


def cannon_machine():
    """A round one, with one big barrel"""
    at = (-15, 443, 0)
    dome = turned_on(MECH, "y", CENTRE, [(SEAM + 2, 188), (478, 178), (548, 138)], 14, 32)
    barrel = [turned_on(DARK, "z", at, [(150, 74), (212, 74)], 4), turned_on(STEEL, "z", at, [(180, 44), (262, 44)], 4),
              turned_on(STEEL, "z", at, [(248, 94), (330, 94)], 12), turned_on(DARK._replace(ink=False), "z", at, [(320, 70), (333, 70)])]
    heel, toe = [(-57, -70), (80, -37), (123, 30), (55, 65), (-78, 77)], [(0, -39), (215, -39), (170, 107), (0, 65)]
    return {"body": machine_body(0xE9051269, dome, *barrel),
            "left heel": boot(0x7173A3C1, heel, 96, 20), "left boot": boot(0xC227E8F6, toe, 103, 24),
            "right heel": boot(0xBFF422C8, heel, 96, 20), "right boot": boot(0x6E945C1D, toe, 103, 24)}


def laser_machine():
    """The same with a cabin, and a laser under its window. It walks on the other's boots"""
    base = turned_on(MECH, "y", CENTRE, [(SEAM + 2, 188), (482, 180)], 14, 32)
    foot, roof, front, top = 460, 624, 176, 112   # the cabin: how high it begins and ends, how far ahead its front is there
    narrow = lambda p: (1 - 0.2 * (p[1] - foot) / (roof - foot)) * (1 - 0.36 * max(0, p[2] - 30) / (front - 30))
    cabin = slab(MECH, "x", [(0, foot), (front, foot), (top, roof), (30, roof)], -172, 172, 22).each(lambda p: (p[0] * narrow(p) - 7, p[1], p[2]), lambda n: n)
    lean = math.degrees(math.atan2(front - top, roof - foot))
    window = lambda look, w, h, out: block(look, (-w, w), (-h, h), (-14, out), 8, "z").turned("x", -lean).moved(-7, 556, front - (front - top) * (556 - foot) / (roof - foot))
    gun = [block(MECH, (-55, 41), (412, 500), (150, 268), 14), block(STEEL, (-46, 32), (420, 492), (262, 316), 8),
           turned_on(DARK._replace(ink=False), "z", (-7, 456, 0), [(308, 24), (319, 24)])]
    return {"body": machine_body(0x86E900E5, base, cabin, window(DARK, 62, 44, 4), window(MECH_GLASS._replace(ink=False), 50, 33, 8), *gun)}


MODELS = {"ghost": ghost, "baddie": baddie, "Hooley": hooley, "general": general, "cannon machine": cannon_machine, "laser machine": laser_machine,
          "mittens": mittens, "frozen scientist": frozen_scientist}
