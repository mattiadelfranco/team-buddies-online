"""The tanks: a hull, two tracks and a turret with a gun."""
import math
from shapes.palette import DARK, HULL, PALE, STEALTH, STEEL, flat
from shapes.solid import MIDDLE, block, both, part, rod, slab, turned_on
from shapes.tank_parts import (LARGE, MIDDLE_SIZE, MIDDLE_STEALTH, SMALL, SMALL_AHEAD, SMALL_FROST, SMALL_LOW, SMALL_STEALTH, arrow,
                               arrows_ahead, machine_gun, moved, post_of_gun, second_gun, shielded_turret, skis, stealth_gun, super_hull,
                               super_turret, tracks, turret)
from shapes.vehicle_parts import cannon, opening


def baby_tank():
    side = [(-116, 70), (128, 70), (284, 222), (212, 307), (-191, 307), (-191, 214)]
    return {"hull": part(0x2C20ECDB, MIDDLE, [slab(HULL, "x", side, -203, 203, 24, 34), *arrows_ahead((284, 222), (220, 298))]),
            "turret": part(0xE35939CF, (0, 307, 25), turret(191, -147, 197, 307, 447, 23) + cannon(377, 170, 390, 588, 50, 58, 38)),
            **tracks(0x5C1F5BDA, 0x61C6B5E6, 204, SMALL, (191, 0))}


def gatling_tank():
    side = [(-116, 70), (128, 70), (284, 222), (212, 307), (-191, 307), (-191, 214)]
    return {"hull": part(0x1484F238, MIDDLE, [slab(HULL, "x", side, -203, 203, 24, 34), *arrows_ahead((284, 222), (220, 298))]),
            "turret": part(0x5D61A86E, (0, 307, 0), shielded_turret(307, -172) + machine_gun(307, -172)),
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
    return {"hull": part(0x17BA8B25, MIDDLE, super_hull()),
            "turret": part(0xDFF25345, (0, 422, 160), super_turret() + cannon(492, 300, 696, 883, 56, 76, 54, 160, 74)),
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
    return {"hull": part(0xA7703D22, MIDDLE, [slab(HULL, "x", side, -203, 203, 24, 34), *skis(206, 124, 504, 296)]),
            "turret": part(0x870E8C2D, (0, 307, 25), turret(191, -147, 197, 307, 447, 23) + cannon(377, 170, 390, 588, 50, 58, 38) + [post_of_gun(-218, 106)]),
            "second gun": part(0xB09F1779, (-218, 481, 106), second_gun(-218, 548, 106)),
            **tracks(0xD7733A9B, 0x1C2BF09B, 204, SMALL_FROST, (191, 0))}


MODELS = {"baby tank": baby_tank, "gatling tank": gatling_tank, "medium tank": medium_tank, "tyrant tank": tyrant_tank,
          "killer tank": killer_tank, "super tank": super_tank, "baby tandem tank": baby_tandem_tank,
          "medium tandem tank": medium_tandem_tank, "baby stealth tank": baby_stealth_tank, "medium stealth tank": medium_stealth_tank,
          "frost tank": frost_tank}
