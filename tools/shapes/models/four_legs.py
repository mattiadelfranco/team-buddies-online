"""The animals on four legs. A body with its head is one part, the tail another, and each foot its own: the game moves them.

Bodies and tails lie as the animal stands, feet around the joint they turn about.
"""
import math

from shapes.animal_parts import Barrel, Upright, across, hoof, oval, part, paw, piece, skin, smooth, tube
from shapes.palette import (BAG, BLACK_FUR, BULL, CAMEL, CAMEL_DARK, CAMEL_LINE, CAT, CAT_LINE, CREAM, DARK, DOG, DOG_LINE, ELEPHANT, GRIZZLY, GRIZZLY_BELLY,
                            HOOF, HOOF_LIGHT, HOOP, HORN, HORSE, HORSE_LINE, IVORY, JAW, LION, LION_FOOT, LION_LINE, LIP, LIZARD, LIZARD_BAND,
                            LIZARD_FOOT, LIZARD_LINE, MANE_BROWN, MANE_DARK, MANE_GOLD, MONKEY, MONKEY_BELLY, MONKEY_FACE, MONKEY_MUZZLE,
                            MONKEY_SEAT, PALE, PIG, PIG_LINE, RED, SHEEP, SHEEP_LINE, STEEL, STRAP, TEAM, WHITE, WHITE_BEAR, WHITE_BEAR_BELLY,
                            WOLF, WOLF_EAR, WOLF_EYE, WOLF_LINE, WOLF_MASK, WOOD, flat)
from shapes.solid import MIDDLE, block, both, rod, slab, turned_on

# How the axes of a mesh lie as the animal stands (solid.part), where they do not lie straight
AHEAD = ((0, 0, 1), (0, 1, 0), (1, 0, 0))     # its first axis ahead
STANDING = ((0, 1, 0), (0, 0, -1), (1, 0, 0)) # its first axis up
DOG_BODY = ((0.001, 0.025, 1), (0.147, 0.989, -0.024), (0.989, -0.147, 0.003))
DOG_TAIL = ((0, 0.893, -0.45), (0, 0.45, 0.893), (-1, 0, 0))
CAT_TAIL = ((0, 0.707, -0.707), (0, 0.707, 0.707), (-1, 0, 0))
PIG_BODY = ((0, 0.074, 0.997), (0.122, 0.99, -0.073), (0.992, -0.122, 0.009))
SHEEP_BODY = ((0, 0.025, 1), (0.122, 0.992, -0.024), (0.992, -0.122, 0.003))
LEVEL_BODY = ((0, -0.025, 1), (0, 1, 0.025), (1, 0, 0))
BULL_BODY = ((0, 0.049, 0.999), (0, 0.999, -0.049), (1, 0, 0))
BAGGAGE_BODY = ((0.001, 0.049, 0.999), (0.025, 0.998, -0.049), (1, -0.025, 0))


def feet(make, look, *places, **more):
    """places: for each foot its name, its mesh, and from where to where it goes in x, y and z"""
    return {name + " foot": make(mesh, look, x, y, z, **more) for name, mesh, x, y, z in places}


# ---------------------------------------------------------------- dogs
def dog_tail(mesh):
    return part(mesh, (0, 320, -135), [tube(BLACK_FUR, [(3, 294, -106, 14, 14), (3, 340, -150, 37, 23), (6, 408, -174, 34, 20), (13, 488, -164, 5, 5)])], turn=DOG_TAIL)


def dog_ears():
    """Out to the side, then hanging down"""
    return both(tube(BLACK_FUR, [(48, 350, 134, 42, 13), (100, 376, 134, 40, 12), (137, 384, 134, 30, 11), (160, 326, 134, 7, 7)], side=(0, 0, 1)))


def dog_body(mesh, *more):
    """more: what the dog wears, each made for its barrel"""
    body = Barrel(DOG, 122, 127, 374, -157, 264)
    whiskers = [(-32, 45), (-22, 49), (-12, 45)]
    face = [*body.jaw(JAW, LIP), *body.eyes(19, 66), *body.nose(42), body.lines(DOG_LINE, whiskers, across(whiskers), width=1.6)]
    return part(mesh, (0, 220, -224), [body.body(), *face, *dog_ears(), *(piece for wear in more for piece in wear(body))], turn=DOG_BODY)


def dog():
    return {"body": dog_body(0x34E8D69A), "tail": dog_tail(0x63EAC31C),
            **feet(paw, DOG, ("right front", 0x638B76D5, (-67, 34), (-27, 56), (-29, 112)), ("left front", 0x21EEC9DE, (-39, 63), (-27, 55), (-28, 110)),
                   ("left hind", 0xF01385D4, (-45, 58), (-25, 60), (22, 163)), ("right hind", 0x128B21FF, (-55, 45), (-24, 59), (23, 163)), toes=DOG_LINE)}


# The others share the dog's feet, the team's dog its tail too
def team_dog():
    collar = lambda body: [body.band(DARK, -48, 30), body.band(TEAM, -38, 20, layer=2)]
    return {"body": dog_body(0xBF4EE7B2, collar)}


def target_dog():
    def boards(_):
        rings = [(DARK, 100), (RED, 92), (DARK, 54), (WHITE, 47), (DARK, 27), (RED, 21)]
        discs = [slab(flat(look), "x", oval(25, 208, r, r, 32), 140, 151.5 + 1.5 * k) for k, (look, r) in enumerate(rings)]
        return both(block(WHITE, (126, 150), (93, 323), (-85, 135), 7, axis="x"), *discs)
    return {"body": dog_body(0x954370DE, boards), "tail": dog_tail(0xC05E011C)}


def barrel_dog():
    """A wooden barrel in place of its body, with two holes to see through"""
    middle, wide, narrow = 245, 145, 124
    at = lambda z: narrow + (wide - narrow) * (1 - ((z - 69) / 179) ** 2)            # how far the staves are from the middle
    lengths = [-110 + 358 * k / 10 for k in range(11)]
    staves = turned_on(WOOD, "z", (0, middle, 0), [(z, at(z)) for z in lengths], 5, 24)
    hoops = [turned_on(HOOP, "z", (0, middle, 0), [(a, at(a) - 6), (b, at(b) - 6), (b, at(b) + 4), (a, at(a) + 4)], 3, 24, loop=True, steps=2)
             for a, b in ((-108, -82), (56, 82), (220, 246))]
    gaps = []
    for k in range(8):
        turn = math.tau * (k + 0.5) / 8
        line = [(at(z) * math.cos(turn), middle + at(z) * math.sin(turn), z) for z in (-82, -36, 10, 56, 82, 128, 174, 220)]
        gaps += [rod(flat(DARK), a, b, 2.4, 0, 6) for a, b in zip(line, line[1:]) if b[2] != 82]
    lids = [rod(flat(DARK), (x, middle - h, z), (x, middle + h, z), 2, 0, 6) for z in (-110, 248) for x, h in ((-72, 92), (-24, 114), (24, 114), (72, 92))]
    holes = both(slab(flat(DARK), "z", oval(33, 300, 21, 31), 246, 250))
    return {"body": part(0xB1E506A4, (0, 220, -224), [staves, *hoops, *gaps, *lids, *holes, *dog_ears()], turn=DOG_BODY), "tail": dog_tail(0x8188E352)}


# ---------------------------------------------------------------- the wolf
def wolf():
    body = Barrel(WOLF, 149, 141, 435, -199, 306)
    mask = [(0, 26), (30, 27), (50, 32), (66, 41), (84, 58), (80, 84), (52, 97), (20, 98), (0, 98)]
    stripe = [(0, 60), (7, 72), (9, 100), (0, 100)]
    along_back = [(-22, -140), (22, -140), (26, 0), (22, 180), (17, 290), (-17, 290), (-22, 180), (-26, 0)]
    face = [body.painted(WOLF_MASK, mask, across(mask)), body.painted(WOLF, oval(0, 39, 23, 14), layer=2), *body.jaw(JAW, LIP, layer=3),
            body.painted(PALE, stripe, across(stripe), layer=2), *body.eyes(28, 62, 8.5, 16, WOLF_EYE, lean=14), *body.nose(37, 12, 10)]
    ears = both(tube(WOLF_EAR, [(56, 418, 165, 50, 15), (122, 446, 165, 48, 14), (168, 452, 165, 36, 13), (194, 392, 165, 8, 8)], side=(0, 0, 1)))
    tail = tube(WOLF, [(6, 362, -132, 18, 18), (6, 425, -196, 46, 28), (6, 505, -226, 41, 25), (6, 588, -208, 6, 6)])
    return {"body": part(0x85C486C2, (0, 247, -251), [body.body(), body.painted(PALE, along_back, layer=2, on=body.on_back), *face, *ears], turn=LEVEL_BODY),
            "tail": part(0xDF0163F2, (0, 353, -204), [tail], turn=((0, 0.992, -0.122), (0, 0.122, 0.992), (-1, 0, 0))),
            **feet(paw, WOLF, ("left hind", 0xB3F5ECC1, (-28, 115), (-43, 81), (38, 211)), ("right hind", 0xA59537AE, (-80, 49), (-31, 92), (62, 236)),
                   ("left front", 0x84902F44, (-67, 67), (-24, 88), (-46, 124)), ("right front", 0x201042B2, (-93, 31), (-29, 86), (-33, 142)), toes=WOLF_LINE)}


# ---------------------------------------------------------------- cats
def cat():
    body = Barrel(CAT, 97, 81, 271, -164, 165)
    patch = oval(24, 65, 15, 21)
    dots = [oval(x, y, 1.3, 1.6, 8) for x, y in ((12, 34), (20, 35), (16, 28))]
    face = [body.painted(WHITE, patch, across(patch), layer=2), *body.eyes(24, 65), *body.nose(47, 12, 8), *body.jaw(JAW, LIP),
            body.lines(CAT_LINE, [(0, 38), (0, 30), (0, 21)], width=1.6), body.painted(CAT_LINE, *dots, *map(across, dots), layer=2)]
    ears = both(tube(CAT, [(48, 236, 92, 34, 20), (62, 262, 98, 21, 14), (72, 296, 104, 5, 5)]))
    tail = tube(CAT, [(8, 222, -124, 23, 18), (-6, 286, -138, 21, 17), (18, 326, -160, 17, 12), (26, 356, -180, 5, 5)])
    paws = feet(paw, CAT, ("right front", 0x20743B5C, (-22, 56), (-8, 57), (-5, 100)), ("left hind", 0xBB883F67, (-81, -2), (-10, 56), (-2, 107)),
                ("right hind", 0x9468D0A9, (1, 79), (-16, 52), (0, 105)), toes=CAT_LINE)
    white_paw = feet(paw, CREAM, ("left front", 0x36008BD0, (-64, 14), (-8, 57), (-6, 101)), toes=CAT)
    return {"body": part(0xA83691C0, (0, 170, -163), [body.body(), *face, *ears], turn=AHEAD),
            "tail": part(0x921FDED8, (0, 229, -148), [tail], turn=CAT_TAIL), **paws, **white_paw}


def mane():
    """A collar that stands away from the lion's neck, highest and widest at its back, in three colours one before the other"""
    outline = smooth([(0, 470), (78, 424), (182, 338), (170, 270), (128, 206), (0, 176), (-128, 206), (-170, 270), (-182, 338), (-78, 424)], True, 4)
    inner = smooth([(0, 368), (62, 350), (116, 300), (128, 240), (112, 190), (0, 170), (-112, 190), (-128, 240), (-116, 300), (-62, 350)], True, 4)
    lean = lambda y: (y - 336) * -0.32                        # its top leans back
    ring = lambda share, z, far=1: [(i[0] + (o[0] - i[0]) * share, i[1] + (o[1] - i[1]) * share, z + far * lean(o[1])) for o, i in zip(outline, inner)]
    rings = [ring(0, 6), ring(0.93, 4), ring(1, 14), ring(0.92, 28), ring(0.68, 52), ring(0.42, 80), ring(0.2, 104, 0.6), ring(-0.06, 130, 0.3)]
    faces, each = skin(rings), 2 * len(outline)
    return [piece(look, faces[a * each:b * each]) for look, a, b in ((MANE_DARK, 0, 4), (MANE_BROWN, 4, 5), (MANE_GOLD, 5, 7))]


def lion():
    body = Barrel(LION, 139, 108, 385, -236, 237)
    freckles = [(-22, 32), (-19, 27), (-14, 25)]
    face = [*body.jaw(JAW, LIP, chin=10), *body.eyes(28, 53, 7.5, 13), *body.nose(29, 12, 7), body.lines(LION_LINE, freckles, across(freckles), width=2)]
    ears = both(tube(LION, [(66, 340, 140, 34, 18), (86, 380, 148, 23, 13), (104, 422, 156, 5, 5)]))
    tail = [tube(LION, [(6, 352, -158, 14, 14), (6, 410, -198, 11, 11), (8, 450, -232, 9, 9)]),
            tube(BLACK_FUR, [(8, 440, -228, 10, 10), (8, 470, -258, 32, 24), (8, 498, -266, 24, 18), (8, 530, -262, 5, 5)])]
    return {"body": part(0x9233869C, (0, 246, -237), [body.body(), *face, *mane(), *ears], turn=LEVEL_BODY),
            "tail": part(0xCB5583F0, (0, 375, -171), tail, turn=((0, 0.989, -0.147), (0, 0.147, 0.989), (-1, 0, 0))),
            **feet(paw, LION_FOOT, ("left hind", 0xE0A03FFA, (-56, 74), (-31, 87), (-11, 143)), ("right hind", 0x1671A438, (-69, 59), (-26, 90), (-11, 144)),
                   ("left front", 0xC7A60E79, (-53, 68), (-21, 84), (-16, 139)), ("right front", 0x5AC3C512, (-66, 58), (-21, 85), (-15, 139)), toes=LION_LINE)}


# ---------------------------------------------------------------- pigs
def pig_body(mesh, at, *more, size=1):
    body = Barrel(PIG, 131, 112, 371, -225, 222)
    snout = [slab(PIG, "z", [(-34, 136), (34, 136), (66, 182), (56, 244), (0, 268), (-56, 244), (-66, 182)], 180, 274, 14, 26)]
    snout += both(slab(flat(DARK), "z", oval(28, 200, 15, 22), 270, 275))
    ears = both(tube(PIG, [(66, 332, 128, 42, 22), (84, 366, 136, 27, 16), (100, 412, 146, 6, 6)]))
    tail = tube(PIG, [(0, 344, -170, 17, 17), (8, 358, -206, 15, 14), (14, 384, -214, 12, 11), (4, 402, -198, 9, 9), (-16, 408, -214, 5, 5)])
    pieces = [body.body(), *body.jaw(JAW, LIP), *body.eyes(22, 64), *snout, *ears, tail, *(piece for mark in more for piece in mark(body))]
    return part(mesh, at, [p.each(lambda c: tuple(v * size for v in c), lambda n: n) for p in pieces], turn=PIG_BODY)


def pig():
    return {"body": pig_body(0xD6C02C52, (0, 222, -263)),
            **feet(hoof, PIG, ("right front", 0x22098AAD, (-38, 37), (-29, 33), (10, 115)), ("left front", 0xF96AE71B, (-40, 33), (-29, 33), (11, 115)),
                   ("left hind", 0xFD32B942, (-40, 35), (-30, 32), (27, 130)), ("right hind", 0x2F5309FA, (-41, 34), (-30, 32), (22, 125)))}


def team_pig():
    def badge(body):
        x, z = -66, -92
        cross = [[(x + s * a * 26 - s * b * 6, z + b * 34 + a * 6) for a, b in ((-1, -1), (1, 1))] for s in (1, -1)]
        return [body.painted(DARK, oval(x, z, 45, 56, 28), layer=1, on=body.on_back), body.painted(TEAM, oval(x, z, 41, 52, 28), layer=2, on=body.on_back),
                body.painted(PIG, oval(x, z, 32, 42, 28), layer=3, on=body.on_back), body.lines(TEAM, *cross, width=15, layer=4, on=body.on_back)]
    return {"body": pig_body(0xB8F9A1D7, (0, 209, -247), badge, size=0.943),
            **feet(hoof, PIG, ("right front", 0x4EB812FF, (-36, 35), (-27, 31), (10, 108)), ("left front", 0x5C1788A3, (-38, 31), (-27, 31), (12, 108)),
                   ("left hind", 0x9C103E6C, (-38, 33), (-28, 30), (25, 122)), ("right hind", 0xD649C344, (-38, 32), (-28, 30), (21, 118)))}


# ---------------------------------------------------------------- sheep
def sheep_body(mesh, *marks):
    body = Barrel(SHEEP, 125, 100, 346, -215, 203)
    ears = both(tube(SHEEP, [(78, 292, 100, 13, 17), (124, 312, 101, 17, 17), (168, 318, 104, 4, 4)], side=(0, 0, 1)))
    tail = tube(SHEEP, [(0, 306, -204, 52, 34), (0, 262, -212, 60, 40), (0, 214, -204, 40, 26)])
    return part(mesh, (0, 217, -232), [body.body(), *(piece for mark in marks for piece in mark(body)), *ears, tail], turn=SHEEP_BODY)


def sheep():
    def face(body):
        cheek = [(17, 62), (13, 46), (7, 32)]
        return [*body.eyes(36, 63, 5.5, 8.5), body.lines(SHEEP_LINE, cheek, across(cheek), width=2), body.lines(DARK, [(-8, 33), (-5, 26), (0, 24), (5, 26), (8, 33)], width=3.2),
                body.lines(DARK, [(-31, 20), (-16, 14), (0, 12), (16, 14), (31, 20)], width=2)]
    return {"body": sheep_body(0xCBA1294E, face),
            **feet(hoof, HOOF, ("right front", 0xC84BFC0B, (-40, 20), (-27, 23), (-8, 75)), ("left front", 0x6A8247E2, (-29, 30), (-27, 23), (-7, 75)),
                   ("left hind", 0xBBCDD34C, (-25, 35), (-28, 22), (5, 88)), ("right hind", 0x53520628, (-40, 21), (-28, 22), (5, 88)), mark=HOOF_LIGHT)}


def team_sheep():
    """With the other sheep's feet"""
    def face(body):
        bridge = [(4, 80), (4, 60), (3, 44)]
        return [*body.eyes(30, 58, 6.5, 13), *body.nose(29, 9, 7), body.lines(SHEEP_LINE, bridge, across(bridge), width=2.4),
                body.lines(SHEEP_LINE, [(-46, 28), (-30, 17), (0, 11), (30, 17), (46, 28)], width=2.4)]

    def patches(body):
        top = smooth([(98, -150), (40, -163), (12, -150), (10, -90), (22, -28), (56, -38), (92, -50)], True, 4)
        flank = smooth([(-124, 72), (-129, 60), (-127, 46), (-120, 57)], True, 4)
        grown = lambda outline, by: [(x + (x - sum(p[0] for p in outline) / len(outline)) * by, y + (y - sum(p[1] for p in outline) / len(outline)) * by) for x, y in outline]
        return [body.painted(DARK, grown(top, 0.09), on=body.on_back), body.painted(TEAM, top, layer=2, on=body.on_back),
                body.painted(DARK, grown(flank, 0.2)), body.painted(TEAM, flank, layer=2)]
    return {"body": sheep_body(0xF74D6860, face, patches)}


def ram():
    body = Barrel(SHEEP, 142, 116, 398, -249, 235)
    bridge = [(5, 82), (5, 62), (4, 46)]
    face = [*body.jaw(JAW, LIP), *body.eyes(33, 55, 7, 17, lean=16), *body.nose(34, 12, 11), body.lines(SHEEP_LINE, bridge, across(bridge), width=2.6)]
    horns = both(tube(HORN, [(84, 352, 200, 26, 26), (92, 408, 226, 26, 25), (94, 462, 228, 23, 23), (88, 496, 196, 18, 17), (76, 494, 150, 12, 11), (58, 446, 106, 4, 4)]))
    return {"body": part(0x5A36B43C, (0, 217, -232), [body.body(), *face, *horns], turn=SHEEP_BODY),
            **feet(hoof, HOOF, ("right front", 0x222C964F, (-61, 40), (-27, 56), (-33, 106)), ("left front", 0x66729DC5, (-50, 50), (-27, 56), (-32, 106)),
                   ("left hind", 0x59D304AD, (-45, 56), (-29, 56), (-16, 122)), ("right hind", 0xCC6C92CD, (-61, 40), (-29, 55), (-16, 122)), mark=HOOF_LIGHT)}


# ---------------------------------------------------------------- cattle, horses, camels
def bull():
    body = Barrel(BULL, 190, 173, 546, -321, 325)
    cheek = smooth([(107, 6), (108, 34), (108, 58), (98, 68), (84, 60), (66, 36), (80, 25), (98, 10)], True, 3)
    frown = [(0, 34), (8, 41), (18, 42), (30, 50)]
    face = [*body.edged(PALE, cheek, 4), *body.edged(PALE, across(cheek), 4), *body.eyes(21, 27, 9, 11, lean=30),
            body.lines(HORN, frown, across(frown), width=2.6)]
    horns = both(tube(BLACK_FUR, [(82, 452, 236, 44, 40), (120, 456, 330, 40, 36), (152, 428, 404, 32, 32), (178, 364, 446, 24, 22), (216, 338, 530, 5, 5)]))
    tail = [tube(BULL, [(3, 500, -236, 20, 20), (3, 556, -300, 13, 13), (3, 602, -362, 10, 10)]),
            tube(BLACK_FUR, [(3, 598, -354, 12, 12), (3, 596, -404, 46, 26), (3, 572, -448, 40, 24), (3, 556, -490, 14, 10)])]
    return {"body": part(0x9A8BD065, (0, 335, -322), [body.body(), *face, *horns], turn=BULL_BODY),
            "tail": part(0xA7EE2A01, (0, 508, -228), tail, turn=((0, 0.672, -0.741), (0, 0.741, 0.672), (-1, 0, 0))),
            **feet(hoof, BLACK_FUR, ("left front", 0x9B0F5564, (-77, 86), (-25, 116), (-22, 188)), ("right front", 0xE773E0B4, (-91, 76), (-27, 118), (-22, 188)),
                   ("left hind", 0xA4E84F99, (-78, 99), (-36, 120), (-15, 195)), ("right hind", 0x0E8DA416, (-103, 73), (-33, 121), (-15, 196)), mark=HOOF_LIGHT)}


def horse():
    body = Barrel(HORSE, 179, 136, 495, -294, 312)
    nostril, cheek, lip = oval(30, 21, 9, 7.5), [(109, 72), (96, 54), (80, 33), (98, 20), (106, 8)], [(58, 26), (64, 15), (56, 8)]
    blaze = [(-4, 44), (4, 44), (5, 98), (-5, 98)]
    stripes = [[(-46, z), (46, z), (46, z + 20), (-46, z + 20)] for z in (0, 34, 68, 102)]
    face = [*body.eyes(29, 62, 7, 14), body.painted(DARK, nostril, across(nostril), layer=3), body.lines(HORSE_LINE, cheek, across(cheek), lip, across(lip), width=2.2),
            body.painted(HORSE_LINE, blaze)]
    mane_ = [body.painted(DARK, *stripes, on=body.on_back)]
    ears = both(tube(BLACK_FUR, [(88, 440, 170, 40, 28), (106, 492, 188, 38, 24), (118, 528, 206, 26, 17), (128, 566, 226, 6, 6)]))
    tail = tube(BLACK_FUR, [(3, 470, -196, 30, 30), (3, 554, -262, 52, 40), (3, 556, -340, 53, 38), (3, 480, -388, 40, 24), (3, 398, -410, 8, 8)])
    return {"body": part(0x2BA1552C, (0, 315, -303), [body.body(), *face, *mane_, *ears], turn=LEVEL_BODY),
            "tail": part(0xF325DED5, (0, 480, -217), [tail], turn=((0, 0, -1), (0, 1, 0), (-1, 0, 0))),
            **feet(hoof, BLACK_FUR, ("left front", 0xF28D6317, (-90, 63), (-21, 111), (1, 200)), ("right front", 0x12C5CF52, (-66, 90), (-23, 113), (1, 200)),
                   ("left hind", 0x5A20376A, (-121, 46), (-24, 123), (6, 205)), ("right hind", 0xBAC59EC4, (-44, 121), (-20, 125), (7, 206)))}


def camel_body(mesh, at, turn, *more, lift=0, size=1):
    """lift and size: the camel with bags is a little smaller"""
    body = Barrel(CAMEL, 190, 159, 530, -353, 291)
    brow, crease, mouth = [(12, 88), (24, 84), (38, 72)], [(4, 53), (4, 45)], oval(74, 20, 17, 8)
    face = [*body.eyes(31, 52, 8.5, 15), body.lines(CAMEL_DARK, brow, across(brow), width=3.4), body.lines(CAMEL_LINE, crease, across(crease), [(0, 46), (0, 8)], width=1.8),
            body.painted(DARK, mouth, across(mouth), layer=2)]
    hump = tube(CAMEL, [(0, 470, -84, 118, 132), (0, 540, -76, 88, 108), (0, 600, -74, 74, 86), (0, 640, -74, 58, 66)], sides=20)
    ears = both(tube(CAMEL_DARK, [(76, 488, 104, 60, 18), (150, 540, 104, 58, 17), (204, 556, 104, 46, 16), (248, 436, 104, 8, 8)], side=(0, 0, 1)))
    pieces = [p.each(lambda c: (c[0] * size, c[1] * size + lift, c[2] * size), lambda n: n) for p in (body.body(), *face, hump, *ears)]
    return part(mesh, at, [*pieces, *more], turn=turn)


def camel_tail(mesh, at, turn, line, tuft):
    return part(mesh, at, [tube(CAMEL, line), tube(CAMEL_DARK, tuft)], turn=turn)


def camel():
    tail = camel_tail(0x901CF2A3, (0, 520, -232), ((0, -0.383, -0.924), (-0.025, 0.924, -0.383), (-1, -0.023, 0.009)),
                      [(-6, 504, -244, 18, 18), (-8, 488, -340, 13, 13), (-12, 458, -420, 11, 11), (-12, 444, -444, 10, 10)],
                      [(-12, 454, -430, 12, 12), (-12, 424, -476, 50, 28), (-12, 380, -488, 40, 22), (-12, 306, -500, 6, 6)])
    return {"body": camel_body(0x4ECCF9DB, (0, 335, -322), AHEAD), "tail": tail,
            **feet(hoof, CAMEL_DARK, ("left front", 0x97EC460B, (-88, 75), (-26, 118), (-16, 195)), ("right front", 0x02372268, (-84, 84), (-28, 119), (-17, 195)),
                   ("left hind", 0x9F5E473B, (-80, 97), (-37, 121), (-18, 193)), ("right hind", 0xA3C96B50, (-76, 100), (-29, 127), (-17, 193)), mark=IVORY)}


def bags():
    """One on each side, hanging from two straps over the camel's back"""
    out = []
    for z in (-164, 88):
        strap = [(192, 340, z), (178, 420, z), (120, 486, z), (0, 516, z), (-120, 486, z), (-178, 420, z), (-192, 340, z)]
        out.append(tube(STRAP, [(*p, 22, 7) for p in strap], side=(0, 0, 1), sides=8))
        out += both(block(STRAP, (226, 246), (268, 346), (z - 20, z + 20), 5, axis="x"), block(STEEL, (240, 250), (278, 316), (z - 17, z + 17), 4, axis="x"),
                    block(DARK, (244, 252), (288, 306), (z - 8, z + 8), 2, axis="x"))
    return out + both(block(BAG, (158, 236), (160, 344), (-208, 134), 18, axis="z"), block(CAMEL_DARK, (200, 239), (238, 250), (-206, 132), 3, axis="z"))


def loaded_camel():
    tail = camel_tail(0xB9606F11, (0, 493, -227), ((0, -0.556, -0.831), (-0.025, 0.831, -0.555), (-1, -0.02, 0.014)),
                      [(-6, 478, -240, 17, 17), (-8, 466, -344, 12, 12), (-12, 446, -424, 10, 10), (-12, 436, -452, 9, 9)],
                      [(-12, 446, -440, 11, 11), (-12, 424, -484, 48, 27), (-12, 390, -498, 38, 21), (-12, 330, -510, 6, 6)])
    return {"body": camel_body(0xC92651BC, (0, 315, -303), BAGGAGE_BODY, *bags(), lift=-2, size=0.941), "tail": tail,
            **feet(hoof, CAMEL_DARK, ("left front", 0xE06B6324, (-83, 71), (-24, 111), (-15, 183)), ("right front", 0x0AAF0EF1, (-79, 79), (-26, 112), (-16, 183)),
                   ("left hind", 0xCCB3B9A0, (-75, 91), (-35, 114), (-17, 181)), ("right hind", 0x3ED8FCF4, (-72, 94), (-27, 120), (-16, 182)), mark=IVORY)}


# ---------------------------------------------------------------- the lizard
def lizard():
    body = Barrel(LIZARD, 91, -7, 176, -153, 157)
    grin, nostril = [(0, 12), (20, 14), (38, 21), (50, 37), (60, 52), (72, 63), (94, 63)], [(11, 27), (17, 30)]
    face = [body.painted(LIZARD_BAND, [(-34, 48), (34, 48), (34, 56), (-34, 56)]), *body.eyes(33, 60, 7, 14),
            body.lines(LIZARD_LINE, grin, across(grin), width=3.4), body.lines(LIZARD_LINE, nostril, across(nostril), width=2.8)]
    tail = tube(LIZARD, [(-3, 84, -134, 36, 46), (-3, 106, -180, 27, 32), (-3, 124, -240, 17, 17), (-3, 134, -322, 4, 4)])
    return {"body": part(0x1EB70DF3, (0, 99, -153), [body.body(), *face], turn=LEVEL_BODY),
            "tail": part(0xBD10073A, (0, 103, -155), [tail], turn=((0, 0.243, -0.97), (0, 0.97, 0.243), (-1, 0, 0))),
            **feet(hoof, LIZARD_FOOT, ("left front", 0xD10483AB, (-38, 37), (-7, 56), (-9, 92)), ("right front", 0x1D1DA173, (-38, 38), (-7, 56), (-9, 92)),
                   ("left hind", 0x85E2A1D9, (-40, 38), (-7, 56), (-12, 92)), ("right hind", 0x6432CE87, (-39, 37), (-6, 56), (-11, 92)))}


# ---------------------------------------------------------------- the elephant: each of its parts lies along its own axes
def elephant():
    own = lambda mesh, *pieces: part(mesh, MIDDLE, pieces, turn=AHEAD)
    body = Barrel(ELEPHANT, 53, -53, 48, 0, 168)
    tusks = both(tube(IVORY, [(28, -34, 150, 9, 7), (42, -36, 164, 7, 6), (53, -26, 174, 2, 2)]))
    toes = lambda x0, x1, z0: block(ELEPHANT, (x0, x1), (-32, 7), (z0, z0 + 55), 9, axis="y")
    ear = lambda s: tube(ELEPHANT, [(0, 0, 2, 16, 5), (0, 0, 16, 31, 7), (0, 0, 32, 34, 8), (0, 0, 50, 27, 6), (0, 0, 60, 12, 4)]).turned("z", 18 * s)
    return {"body": own(0x3308075A, body.body(), *tusks),
            "tail": own(0xCA9483E9, tube(ELEPHANT, [(0, -2, -2, 6, 4), (0, -5, 22, 4, 4), (0, -9, 46, 3, 3)]), tube(ELEPHANT, [(0, -9, 44, 4, 4), (0, -20, 55, 14, 9), (0, -40, 66, 3, 3)])),
            "one ear": own(0x542E29A4, ear(-1)), "other ear": own(0xC2C0F8C5, ear(1)),
            "trunk": own(0x49904C30, tube(ELEPHANT, [(0, -1, 12, 17, 12), (0, -1, 34, 18, 13), (0, -1, 56, 17, 12)])),
            **{name + " foot": own(mesh, toes(x0, x1, z0)) for name, mesh, x0, x1, z0 in
               (("right hind", 0xCAB14DDC, -27, 21, -6), ("left hind", 0xD56B38CD, -27, 21, -6), ("right front", 0xD707E583, -30, 18, -4), ("left front", 0x95CB79E0, -25, 22, -3))}}


# ---------------------------------------------------------------- those that stand on two legs
def arm(look, side, x=0, y=0, z=0):
    """From the shoulder up, out and down to the hand. x, y, z: how far it is from the bears'"""
    line = [(168, 252, 30, 34, 16), (182, 288, 30, 48, 18), (212, 284, 29, 58, 22), (222, 238, 28, 58, 22), (212, 194, 27, 48, 20), (204, 170, 26, 38, 13)]
    return tube(look, [((p + x) * side, q + y, r + z, a, b) for p, q, r, a, b in line], side=(0, 0, 1))


def big_foot(mesh, look, x, y, z, **place):
    return hoof(mesh, look, x, y, z, narrow=0.82, **place)


RIGHT_ARM, LEFT_ARM = ((0.425, -0.9, 0.098), (0.873, 0.437, 0.218), (0.239, 0.007, -0.971)), ((-0.551, -0.825, 0.122), (-0.796, 0.564, 0.217), (0.249, -0.022, 0.968))


def bear_body(look, belly):
    body = Upright(look, 131, 0, 445)
    muzzle = oval(0, 196, 66, 50, 28)
    tummy = [(-62, 14), (62, 14), (68, 60), (58, 102), (30, 120), (-30, 120), (-58, 102), (-68, 60)]
    face = [*body.edged(belly, muzzle, 9), *body.edged(belly, tummy, 9), *body.eyes(34, 304, 19, 42), body.painted(DARK, oval(0, 166, 18, 14), layer=3),
            body.painted(DARK, smooth([(-28, 244), (0, 250), (28, 244), (18, 222), (0, 206), (-18, 222)], True, 4), layer=3),
            body.painted(WHITE, oval(-9, 237, 7, 4, 10), layer=4), body.lines(look, [(-18, 56), (0, 42), (18, 56)], width=6, layer=2)]
    ears = both(tube(look, [(56, 408, 0, 36, 22), (72, 444, 0, 42, 22), (76, 462, 0, 36, 17)]))
    return [body.body(), *face, *ears]


def bear(name, look, belly, right_arm, left_foot):
    """The two bears share the meshes of their bodies, left arms and right feet: the name of the loaded model says whose it is"""
    return {"body": part(0x714B7D89, MIDDLE, bear_body(look, belly), turn=STANDING, only=(name, 2084)),
            "right arm": part(right_arm, (201, 316, 33), [arm(look, 1)], turn=RIGHT_ARM),
            "left arm": part(0x429611D5, (-195, 316, 33), [arm(look, -1)], turn=LEFT_ARM, only=(name, 1096)),
            "left foot": big_foot(left_foot, look, (-77, 83), (-38, 77), (2, 270)),
            "right foot": big_foot(0x3D2825AB, look, (-83, 77), (-37, 77), (13, 270), only=(name, 4140))}


def polar_bear():
    return bear("POBE", WHITE_BEAR, WHITE_BEAR_BELLY, 0x29EBE2DE, 0x07DC9BEB)


def grizzly():
    return bear("GRIZ", GRIZZLY, GRIZZLY_BELLY, 0xC7ED1AC0, 0x1F85899F)


def monkey():
    body = Upright(MONKEY, 124, 5, 426, 26)
    brow = smooth([(-98, 300), (-60, 318), (-24, 306), (0, 312), (24, 306), (60, 318), (98, 300), (92, 238), (52, 206), (0, 196), (-52, 206), (-92, 238)], True, 3)
    muzzle = smooth([(-90, 188), (-50, 214), (-18, 214), (0, 202), (18, 214), (50, 214), (90, 188), (70, 154), (0, 140), (-70, 154)], True, 3)
    tummy = [(-72, 24), (72, 24), (80, 76), (66, 116), (30, 126), (-30, 126), (-66, 116), (-80, 76)]
    seat = [(-70, 26), (70, 26), (84, 84), (70, 134), (32, 140), (0, 128), (-32, 140), (-70, 134), (-84, 84)]
    face = [*body.edged(MONKEY_FACE, brow, 5), *body.edged(MONKEY_MUZZLE, muzzle, 5), *body.edged(MONKEY_BELLY, tummy, 8), *body.eyes(28, 258, 17, 34),
            body.painted(DARK, oval(4, 174, 32, 10), layer=3), body.painted(MONKEY_MUZZLE, oval(0, 42, 8, 7, 10), layer=2)]
    rear = [body.painted(DARK, seat, on=body.on_rear), body.painted(MONKEY_SEAT, [(x * 0.9, y * 0.94 + 2) for x, y in seat], layer=2, on=body.on_rear)]
    away = {"x": -13, "y": -113, "z": -8}
    return {"body": part(0xEE9388AA, MIDDLE, [body.body(), *face, *rear], turn=STANDING),
            "right arm": part(0x10D69025, (188, 201, -6), [arm(MONKEY, 1, **away)], turn=((0.445, -0.884, 0.147), (0.863, 0.467, 0.193), (0.239, -0.041, -0.97))),
            "left arm": part(0x17E6E0FC, (-183, 201, -7), [arm(MONKEY, -1, **away)], turn=((-0.527, -0.832, 0.171), (-0.811, 0.553, 0.192), (0.255, 0.037, 0.966))),
            **feet(big_foot, MONKEY, ("left", 0x291DC976, (-84, 78), (-32, 78), (30, 278)), ("right", 0x9F82D2D9, (-87, 64), (-31, 75), (38, 279)))}


MODELS = {"dog": dog, "team dog": team_dog, "target dog": target_dog, "barrel dog": barrel_dog, "wolf": wolf, "cat": cat, "lion": lion, "pig": pig, "team pig": team_pig,
          "sheep": sheep, "team sheep": team_sheep, "ram": ram, "bull": bull, "horse": horse, "camel": camel, "loaded camel": loaded_camel, "lizard": lizard,
          "elephant": elephant, "polar bear": polar_bear, "grizzly": grizzly, "monkey": monkey}
