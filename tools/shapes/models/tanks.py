"""The tanks: a hull, two tracks and a turret with a gun, all made by the same few functions."""
import math
from shapes.palette import DARK, HULL, PALE, PANEL, RUBBER, STEALTH, STEEL, YELLOW, flat
from shapes.solid import MIDDLE, block, both, part, rod, slab, turned_on
from shapes.vehicle_parts import cannon, mouth, opening, track

# the way around a track, from the side: [(z, y)...]
SMALL = [(-179, 0), (179, 0), (287, 214), (212, 320), (-212, 320), (-288, 214)]
SMALL_LOW = [(-212, 0), (212, 0), (288, 96), (180, 320), (-180, 320), (-288, 96)]
SMALL_AHEAD = [(z + 32, y) for z, y in SMALL]
SMALL_STEALTH = [(-128, 0), (228, 0), (336, 110), (260, 206), (-236, 351), (-312, 252)]
SMALL_FROST = [(-240, 0), (-20, 0), (87, 168), (10, 264), (-272, 380), (-347, 284)]
MIDDLE_SIZE = [(-256, 0), (256, 0), (384, 254), (288, 384), (-288, 384), (-384, 254)]
MIDDLE_STEALTH = [(-256, 0), (256, 0), (413, 154), (316, 280), (-420, 496), (-517, 366)]
LARGE = [(-308, 0), (308, 0), (473, 326), (384, 448), (-384, 448), (-473, 326)]


def tracks(right, left, inner, outline, at, plate=HULL, thick=74, **place):
    """The two parts, by the hashes of the disc's meshes: 192 wide, the right one from `inner` on. at: (y, z) of the meshes' middle"""
    pieces = track((inner, inner + 192), outline, plate=plate, thick=thick)
    return {"right track": part(right, (inner, *at), pieces, **place),
            "left track": part(left, (-inner, *at), [p.mirrored() for p in pieces], **place)}


def arrow(s):
    """The mark on a hull, on a face that looks ahead; its point is down"""
    b = s * 0.42
    return slab(PALE, "z", [(-b, s), (b, s), (b, 0), (s, 0), (0, -s), (-s, 0), (-b, 0)], 0, 4)


def arrows_ahead(low, high, x=112, s=44):
    """Two marks on the leaning plate at the front, which goes from low to high, each (z, y). x = 0: one in its middle"""
    lean = math.atan2(low[0] - high[0], high[1] - low[1])
    middle = [(a + b) / 2 for a, b in zip(low, high)]
    one = arrow(s).turned("x", math.degrees(lean)).moved(0, middle[1] + 3 * math.sin(lean), middle[0] + 3 * math.cos(lean))
    return both(one.moved(x, 0, 0)) if x else [one]


def turret(half, back, front, low, high, seat, r=122, look=HULL):
    """An eight-sided box with the opening for a Buddy at z = seat"""
    crown = [(-0.54 * half, back), (0.54 * half, back), (half, back + 0.46 * half), (half, front - 0.5 * half),
             (0.5 * half, front), (-0.5 * half, front), (-half, front - 0.5 * half), (-half, back + 0.46 * half)]
    return [slab(look, "y", crown, low - 7, high, 28, 54), opening((0, high, seat), r)]


def moved(pieces, x):
    return [p.moved(x, 0, 0) for p in pieces]


def baby_tank():
    side = [(-116, 70), (128, 70), (284, 222), (212, 307), (-191, 307), (-191, 214)]
    return {"hull": part(0x2C20ECDB, MIDDLE, [slab(HULL, "x", side, -203, 203, 24, 34), *arrows_ahead((284, 222), (220, 298))]),
            "turret": part(0xE35939CF, (0, 307, 25), turret(191, -147, 197, 307, 447, 23) + cannon(377, 170, 390, 588, 50, 58, 38)),
            **tracks(0x5C1F5BDA, 0x61C6B5E6, 204, SMALL, (191, 0))}


def gatling_tank():
    side = [(-116, 70), (128, 70), (284, 222), (212, 307), (-191, 307), (-191, 214)]
    shield = slab(HULL, "x", [(-10, 440), (150, 575), (172, 575), (172, 330), (60, 330)], -128, 128, 14, 18)
    gun = [rod(STEEL, (0, 482, 120), (0, 436, 470), 66, 6, 20),
           turned_on(flat(DARK), "z", MIDDLE, [(-8, 46), (3, 46)]).turned("x", 7.5).moved(0, 436, 470)]
    return {"hull": part(0x1484F238, MIDDLE, [slab(HULL, "x", side, -203, 203, 24, 34), *arrows_ahead((284, 222), (220, 298))]),
            "turret": part(0x5D61A86E, (0, 307, 0), turret(180, -172, 172, 307, 456, -17, 116) + [shield, *gun]),
            **tracks(0xD30E4A0C, 0x9F15A621, 204, SMALL_LOW, (191, 0))}


def medium_tank():
    side = [(-232, 120), (300, 120), (386, 246), (302, 358), (-300, 358)]
    return {"hull": part(0xD34B298B, MIDDLE, [slab(HULL, "x", side, -256, 256, 26, 36), *arrows_ahead((386, 246), (302, 358), 130, 48)]),
            "turret": part(0xD069DD98, (0, 358, 0), turret(207, -184, 184, 358, 500, 0, 128) + cannon(441, 150, 460, 716, 58, 80, 56)),
            **tracks(0x9FA10D23, 0xA11E83DB, 256, MIDDLE_SIZE, (217, 0), thick=92)}


def tyrant_tank():
    side = [(-300, 212), (276, 212), (376, 416), (-360, 416)]
    marks = both(arrow(46).turned("x", 90).moved(190, 416, 250))
    return {"hull": part(0xFAC4699F, MIDDLE, [slab(HULL, "x", side, -288, 288, 26, 36), *marks]),
            "turret": part(0xDEB64C8B, (0, 416, -123), turret(215, -311, 70, 416, 563, -171, 118) + cannon(488, 40, 676, 863, 88, 136, 92, 160)),
            **tracks(0xF45C2A41, 0xA082179C, 288, LARGE, (255, 0), thick=104)}


def killer_tank():
    side = [(-300, 212), (276, 212), (376, 416), (-360, 416)]
    mortars = []
    for z, end in ((-200, -132), (-256, -322)):                  # two on each side, one leans ahead, one back
        lean = -math.degrees(math.atan2(end - z, 168))
        mortars += both(rod(STEEL, (242, 400, z), (242, 568, end), 48, 5, 18))
        mortars += both(turned_on(flat(DARK), "y", MIDDLE, [(-8, 33), (2, 33)]).turned("x", lean).moved(242, 568, end))
    return {"hull": part(0x0E633646, MIDDLE, [slab(HULL, "x", side, -288, 288, 26, 36), *mortars]),
            "turret": part(0xE03C41CD, (0, 416, 150), turret(212, -36, 330, 416, 550, 129) + cannon(492, 290, 680, 866, 56, 76, 54, 160, 74)),
            **tracks(0xB22439E0, 0xFBF7333F, 288, LARGE, (255, 0), thick=104)}


def super_tank():
    side = [(-320, 230), (280, 230), (404, 422), (-396, 422)]
    seats = both(opening((149, 422, -227), 104))
    pods = both(block(HULL, (172, 256), (540, 751), (120, 232), 14, "z"))
    for y in (620, 700):
        pods += both(mouth((214, y, 232), 30))
    return {"hull": part(0x17BA8B25, MIDDLE, [slab(HULL, "x", side, -320, 320, 26, 36), *seats]),
            "turret": part(0xDFF25345, (0, 422, 160), turret(214, -24, 340, 422, 580, 138) + pods + cannon(492, 300, 696, 883, 56, 76, 54, 160, 74)),
            **tracks(0x2B033537, 0x2F8426F1, 320, LARGE, (255, 0), thick=104)}


def baby_tandem_tank():
    under = [(-128, 172), (172, 172), (256, 350), (-192, 350)]
    hull = [block(HULL, (-339, 339), (330, 396), (-217, 288), 20), slab(HULL, "x", under, -190, 190, 20, 30), opening((183, 396, 139), 118)]
    top = turret(191, -203, 140, 396, 536, -30) + cannon(467, 110, 334, 532, 50, 58, 38)
    return {"hull": part(0x03F46AC5, MIDDLE, hull),
            "turret": part(0xADB14085, (-140, 403, -31), moved(top, -140)),
            **tracks(0xAB9D7B04, 0x14827CCE, 172, SMALL_AHEAD, (172, 0))}


def medium_tandem_tank():
    side = [(-248, 120), (260, 120), (331, 358), (-355, 358)]
    top = turret(192, -36, 310, 358, 512, 139) + cannon(436, 270, 560, 816, 58, 80, 56)
    around = {"turn": ((0, 1, 0), (0, 0, -1), (1, 0, 0))}
    return {"hull": part(0xFCB536CF, MIDDLE, [slab(HULL, "x", side, -256, 256, 26, 36), opening((86, 358, -180), 118)]),
            "turret": part(0x1154AC44, (-63, 358, 137), moved(top, -64), **around),
            **tracks(0xCF806246, 0x1F9B77D7, 256, MIDDLE_SIZE, (217, 0), thick=92, **around)}


def stealth_gun(y, start, neck, end, r, half, bore):
    """A dark gun, the end of its block yellow"""
    return cannon(y, start, neck, end - 72, r, half - 4, 1, look=STEALTH, barrel=STEALTH) + [
        block(RUBBER, (-half, half), (y - half, y + half), (end - 88, end - 62), 6, "z"),
        block(YELLOW, (-half, half), (y - half, y + half), (end - 70, end), 14, "z"), mouth((0, y, end), bore)]


def baby_stealth_tank():
    side = [(-116, 70), (128, 70), (254, 150), (156, 254), (-191, 254)]
    return {"hull": part(0x85459172, MIDDLE, [slab(STEALTH, "x", side, -203, 203, 22, 30), *arrows_ahead((254, 150), (156, 254), 0, 58)]),
            "turret": part(0x607E75BA, (0, 257, -16), turret(191, -188, 156, 257, 397, -18, look=STEALTH) + stealth_gun(328, 130, 350, 547, 50, 58, 38)),
            **tracks(0x75E8DB89, 0xD90DA780, 204, SMALL_STEALTH, (191, 0), PALE)}


def medium_stealth_tank():
    side = [(-232, 120), (212, 120), (264, 214), (124, 340), (-300, 340)]
    return {"hull": part(0x0A9C570A, MIDDLE, [slab(STEALTH, "x", side, -256, 256, 24, 32), *arrows_ahead((264, 214), (124, 340), 0, 72)]),
            "turret": part(0x9C897812, (0, 340, -84), turret(192, -254, 90, 340, 500, -84, look=STEALTH) + stealth_gun(424, 60, 376, 632, 58, 80, 56)),
            **tracks(0x687BBFED, 0xDC4D70A2, 256, MIDDLE_STEALTH, (217, 0), PALE, 100)}


def frost_tank():
    side = [(-116, 70), (128, 70), (256, 200), (240, 307), (-191, 307), (-191, 214)]
    ski = slab(HULL, "x", [(124, 0), (400, 0), (400, 80), (124, 80)], 206, 356, 14, 16)
    tip = slab(PANEL, "x", [(384, 0), (446, 20), (504, 76), (504, 136), (440, 92), (384, 80)], 206, 356, 12, 16)
    leg = slab(RUBBER, "z", [(150, 100), (240, 60), (340, 60), (330, 90), (190, 296), (150, 296)], 140, 230, 10, 12)
    mark = arrow(44).turned("x", 90).moved(281, 80, 316)
    post = rod(STEEL, (-218, 380, 106), (-218, 500, 106), 26)
    gun = [turned_on(HULL, "z", (-218, 548, 0), [(16, 34), (64, 62), (150, 50)], 12), rod(STEEL, (-218, 548, 100), (-218, 548, 310), 36, 5, 18),
           mouth((-218, 548, 310), 24)]
    return {"hull": part(0xA7703D22, MIDDLE, [slab(HULL, "x", side, -203, 203, 24, 34), *both(ski), *both(tip), *both(leg), *both(mark)]),
            "turret": part(0x870E8C2D, (0, 307, 25), turret(191, -147, 197, 307, 447, 23) + cannon(377, 170, 390, 588, 50, 58, 38) + [post]),
            "second gun": part(0xB09F1779, (-218, 481, 106), gun),
            **tracks(0xD7733A9B, 0x1C2BF09B, 204, SMALL_FROST, (191, 0))}


MODELS = {"baby tank": baby_tank, "gatling tank": gatling_tank, "medium tank": medium_tank, "tyrant tank": tyrant_tank,
          "killer tank": killer_tank, "super tank": super_tank, "baby tandem tank": baby_tandem_tank,
          "medium tandem tank": medium_tandem_tank, "baby stealth tank": baby_stealth_tank, "medium stealth tank": medium_stealth_tank,
          "frost tank": frost_tank}
