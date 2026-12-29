"""What floats: the hover tanks and the flying saucers, and the vehicles of the missions that share their parts."""
import math
from shapes.palette import DARK, ENAMEL, HULL, PALE, PANEL, STEEL, flat
from shapes.solid import MIDDLE, around, block, both, many_sided, part, rod, rounded, slab, turned_on
from shapes.tank_parts import TILTED, rockets, shielded_turret, super_turret
from shapes.vehicle_parts import cannon, mouth, opening


# ---------------------------------------------------------------- hover tanks
def rings(look, outline, section, r, corner):
    """A thing seen from above as an outline [(x, z)...] that grows and shrinks with its height: section [(y, how far out)...], its edges
    rounded by r"""
    top, out = section[-1]
    return around(look, "y", rounded(outline, corner), rounded([*section, (top, out - r * 1.2)], r, ends=True))


def small_hover():
    skirt = [(-305, -262), (-225, -299), (225, -299), (305, -262), (305, 60), (218, 184), (0, 248), (-218, 184), (-305, 60)]
    hull = [(-203, -230), (203, -230), (203, 62), (148, 146), (0, 184), (-148, 146), (-203, 62)]
    turret = [(-102, -209), (102, -209), (191, -36), (102, 137), (-102, 137), (-191, -36)]
    return {"hull": part(0x5096982C, MIDDLE, [rings(ENAMEL, skirt, [(0, 0), (90, 40), (130, 4)], 18, 50),
                                              rings(HULL, hull, [(118, 38), (281, 0)], 22, 34)]),
            "turret": part(0xB186A8C9, (0, 284, -36), [slab(HULL, "y", turret, 277, 424, 26, 46), opening((0, 424, -36), 124),
                                                       *cannon(354, 110, 328, 527, 50, 58, 38)])}


def mortar(foot, end, r=57):
    """A short thick pipe that opens at `end`"""
    way = [b - a for a, b in zip(foot, end)]
    just = lambda by: tuple(e + w / math.hypot(*way) * by for e, w in zip(end, way))
    return [rod(STEEL, foot, end, r, 6, 18), rod(flat(DARK), just(-8), just(2), r * 0.7, 0)]


def large_hover():
    """The hull of all the super hover tanks, with four mortars"""
    skirt = [(-383, -364), (383, -364), (383, 330), (282, 470), (0, 528), (-282, 470), (-383, 330)]
    hull = [(-287, -296), (287, -296), (287, 338), (224, 430), (0, 472), (-224, 430), (-287, 338)]
    return [rings(ENAMEL, skirt, [(0, 0), (84, 45), (130, 2)], 20, 54),
            rings(HULL, hull, [(118, 34), (281, 0)], 24, 38),
            *both(*mortar((186, 262, -212), (244, 432, -272)), *mortar((186, 262, -122), (244, 432, -60)))]


def super_hover():
    turret = [(-105, 19), (105, 19), (217, 210), (105, 400), (-105, 400), (-217, 210)]
    block_ = [(-78, 702), (78, 702), (160, 752), (160, 935), (-160, 935), (-160, 752)]
    gun = both(rod(STEEL, (40, 358, 380), (40, 358, 716), 39, 4), mouth((76, 358, 935), 50))
    return {"hull": part(0xA3F28507, MIDDLE, large_hover()),
            "turret": part(0xAA3DB116, (0, 282, 219), [slab(HULL, "y", turret, 274, 407, 26, 50), opening((0, 407, 210), 128),
                                                       slab(HULL, "y", block_, 281, 435, 18, 22), *gun])}


def lamp_rockets(floor, back):
    """The rockets of the guided kind: a box as `rockets` has, with four holes, and white lamps on its sides and its top"""
    low, high, start, end = floor + 28, floor + 220, back + 300, back + 664
    out = [block(HULL, (-89, 89), (low, high), (start, end), 16, "z")]
    for z in (start + 124, start + 254):
        rim, lamp = (slab(flat(look), "y", [(-u, z - v), (u, z - v), (u, z + v), (-u, z + v)], high - 6, high + up, 0, corner, 6)
                     for look, u, v, up, corner in ((DARK, 52, 50, 2, 40), (PALE, 38, 36, 5, 30)))
        out += [rim, lamp]
        for look, u, v, up, corner in ((DARK, 46, 66, 2, 38), (PALE, 32, 52, 5, 27)):
            middle = (low + high) / 2
            out += both(slab(flat(look), "x", [(z - u, middle - v), (z + u, middle - v), (z + u, middle + v), (z - u, middle + v)], 82, 89 + up, 0, corner, 6))
    for y in (floor + 78, floor + 170):
        out += both(mouth((42, y, end), 33))
    return out


def guided_rockets():
    """On a super tank and on a killer tank"""
    return {"super tank": part(0x4045AD8A, (0, 422, 160), super_turret() + lamp_rockets(396, 12)),
            "killer tank": part(0x81F63865, (0, 415, 164), shielded_turret(416, -8) + lamp_rockets(416, -8), turn=TILTED)}


# ---------------------------------------------------------------- saucers
def saucer():
    """A round bowl, on its lid four lamps, two aerials and the opening"""
    side = lambda look, *profile, r=8: turned_on(look, "y", MIDDLE, profile, r, 40)
    out = [side(HULL, (0, 90), (36, 190), (92, 262), (168, 304), r=60), side(DARK, (160, 299), (184, 311), r=3), side(PANEL, (180, 308), (209, 326), r=10)]
    disc = lambda look, x, z, r, up: turned_on(flat(look), "y", (x, 209, z), [(-6, r), (up, r)], 0, 32)
    out += [disc(DARK, 0, 0, 300, 1), disc(HULL, 0, 0, 286, 3), disc(DARK, 0, 0, 152, 5)]
    for x, z in ((1, 1), (1, -1), (-1, 1), (-1, -1)):
        out += [disc(DARK, 158 * x, 158 * z, 62, 5), disc(PALE, 158 * x, 158 * z, 43, 8)]
    aerial = [turned_on(PANEL, "y", (89, 0, 249), [(206, 5), (346, 29)], 2, 8), turned_on(flat(HULL), "y", (89, 0, 249), [(340, 25), (354, 8)], 2, 8)]
    return out + both(*aerial)


def flying_saucer():
    return {"saucer": part(0xCEA24A70, MIDDLE, saucer())}


def frost_saucer():
    arm = [(-312, 200), (-202, 200), (-386, 512), (-454, 512)]
    elbow = [(-455, 526), (-385, 526), (-368, 556), (-318, 640), (-424, 612)]
    nozzle = many_sided(HULL, "z", 4, [(-268, 26), (-226, 72), (-184, 58)], 8).moved(5, 608, 0)
    return {"saucer": part(0xEDEA9DB4, MIDDLE, saucer()),
            "arm": part(0x19EC8777, (0, 209, -265), [
                slab(HULL, "x", arm, -44, 54, 16, 18), slab(DARK, "x", [(-452, 506), (-388, 506), (-388, 532), (-452, 532)], -34, 44, 5),
                slab(HULL, "x", elbow, -38, 48, 16, 18), rod(PANEL, (5, 610, -360), (5, 610, -250), 25), nozzle, mouth((5, 608, -184), 34)])}


# ---------------------------------------------------------------- the machine that sucks sheep in
def sheep_sucker():
    funnel = many_sided(STEEL, "z", 6, [(330, 150), (658, 285), (668, 208), (480, 105), (330, 105)], 10, 0.16, loop=True).moved(0, 343, 0)
    side = [(-333, 214), (333, 214), (378, 640), (-360, 640)]
    pipe = [(-340, 620), (-212, 620), (-212, 806), (-375, 895), (-375, 735)]
    hole = slab(flat(DARK), "z", [(152, 738), (244, 738), (244, 878), (152, 878)], -378, -366, 0, 45, 6)
    pod = [(-26, 640), (104, 640), (62, 790), (-26, 790)]          # beside the turret, its front leans back
    lean = math.degrees(math.atan2(42, 150))
    eye = mouth(MIDDLE, 40).turned("x", lean).moved(268, 715, 84)
    return {"hull": part(0x482BE65B, MIDDLE, [slab(HULL, "x", side, -288, 288, 26, 34), funnel, mouth((0, 343, 492), 92),
                                              *both(slab(STEEL, "x", pipe, 135, 262, 14, 18), hole)]),
            "turret": part(0xE03B90A1, (0, 639, 0), [*shielded_turret(638, -172), *rockets(638, -172),
                                                     *both(slab(PANEL, "x", pod, 140, 326, 16, 20), eye)], turn=TILTED)}


MODELS = {"small hover tank": small_hover, "super hover tank": super_hover,
          "super hover tank, rockets": lambda: {"hull": part(0x44C3C32A, MIDDLE, large_hover())},
          "super hover tank, flames": lambda: {"hull": part(0xEBEC282E, MIDDLE, large_hover())},
          "guided rockets": guided_rockets, "flying saucer": flying_saucer, "frost saucer": frost_saucer, "sheep sucker": sheep_sucker}
