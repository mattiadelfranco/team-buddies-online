"""The tanks a hangar mixes from two: a tank's hull and tracks with the turret of another. Only the parts that no plain tank has."""
from shapes.palette import BLUE, DARK_BLUE, HULL, PANEL, STEALTH, STEEL, YELLOW
from shapes.solid import MIDDLE, block, both, part, rod, slab
from shapes.tank_parts import (MIDDLE_SIZE, MIDDLE_STEALTH, SMALL_AHEAD, SMALL_STEALTH, arrow, arrows_ahead, flame_gun, machine_gun, moved,
                               post_of_gun, rockets, second_gun, shielded_turret, skis, super_hull, super_turret, tracks)
from shapes.vehicle_parts import cannon, mouth, opening

# the way around a track, from the side: [(z, y)...]
SMALL_STEALTH_FROST = [(-128, 0), (44, 0), (152, 108), (76, 204), (-236, 351), (-312, 252)]
MIDDLE_STEALTH_FROST = [(-256, 0), (-44, 0), (114, 154), (16, 280), (-420, 496), (-517, 366)]
MIDDLE_FROST = [(-260, 0), (20, 0), (128, 214), (52, 312), (-292, 431), (-368, 336)]

TILTED = ((0.025, 1, 0), (0, 0, 1), (-1, 0.025, 0))               # how a few meshes lie: turned by a hair around the way ahead


def turrets():
    """Those that go on more than one hull"""
    return {"rockets": part(0xC39650E1, (0, 294, 25), shielded_turret(304, -148) + rockets(304, -148)),
            "flames": part(0x33C395FA, (0, 283, -39), shielded_turret(279, -212) + flame_gun(279, -212), turn=TILTED),
            "second gun": part(0x00711235, (-206, 481, 106), second_gun(-206, 548, 106)),
            "stealth flames": part(0xF11DB9C3, (0, 255, -19), shielded_turret(252, -192, STEALTH) + flame_gun(252, -192, True), turn=TILTED),
            "stealth second gun": part(0xB6DF9B69, (-204, 426, 61), second_gun(-204, 493, 61, STEALTH) + [
                rod(STEALTH, (-204, 480, 50), (-110, 460, 50), 26)])}


def baby_rockets():
    side = [(-116, 70), (196, 70), (292, 188), (208, 307), (-191, 307), (-191, 214)]
    return {"hull": part(0x7B488D00, MIDDLE, [slab(HULL, "x", side, -203, 203, 24, 34), *arrows_ahead((292, 188), (208, 307))])}


def baby_tandem_gatling():
    under = [(-128, 172), (172, 172), (256, 350), (-192, 350)]
    hull = [block(HULL, (-339, 339), (330, 396), (-217, 288), 20), slab(HULL, "x", under, -190, 190, 20, 30), opening((183, 396, 139), 118)]
    return {"hull": part(0x154C15AD, MIDDLE, hull),
            "turret": part(0x5497E1D9, (-155, 397, -25), shielded_turret(396, -196, x=-156) + machine_gun(396, -196, PANEL, x=-156)),
            **tracks(0x9482393A, 0x79D002CE, 172, SMALL_AHEAD, (172, 0))}


def baby_stealth_frost_flames():
    side = [(-116, 70), (128, 70), (254, 150), (156, 254), (-191, 254)]
    hull = [slab(STEALTH, "x", side, -203, 203, 22, 30), *arrows_ahead((254, 150), (156, 254), 0, 58), *skis(207, 200, 584, 244, STEALTH, YELLOW)]
    return {"hull": part(0x2838DC11, MIDDLE, hull),
            **tracks(0xBEE09449, 0x90BCA128, 204, SMALL_STEALTH_FROST, (191, 0), YELLOW)}


def baby_stealth_rockets():
    return {"turret": part(0xE45B0735, (0, 239, -17), shielded_turret(252, -188, STEALTH) + rockets(252, -188, True)),
            **tracks(0x25B28C3B, 0x307D13AD, 204, SMALL_STEALTH, (191, 0), YELLOW)}


def baby_stealth_gatling():
    return {"turret": part(0xE5B4E82D, (0, 254, -16), shielded_turret(253, -188) + machine_gun(253, -188)),
            **tracks(0x07F4A963, 0xEE3E0044, 204, SMALL_STEALTH, (191, 0), YELLOW)}


def baby_frost_rockets():
    return {"turret": part(0x8BD9185A, (0, 296, 25), shielded_turret(304, -148) + rockets(304, -148) + [post_of_gun(-206, 106)])}


def baby_frost_flames():
    return {"turret": part(0x6DD656EA, (0, 306, 20), shielded_turret(304, -152) + flame_gun(304, -152) + [post_of_gun(-218, 106)]),
            "second gun": part(0xE00B263C, (-218, 481, 106), second_gun(-218, 548, 106), turn=TILTED)}


def medium_stealth_rockets():
    return {"turret": part(0xB533A30D, (0, 327, -86), shielded_turret(340, -258, STEALTH) + rockets(340, -258, True)),
            **tracks(0xAC04DC3E, 0x45E1EFF5, 256, MIDDLE_STEALTH, (217, 0), YELLOW, 100)}


def medium_stealth_flames():
    return {"turret": part(0xCADD8023, (0, 339, -86), shielded_turret(336, -258, STEALTH) + flame_gun(336, -258, True), turn=TILTED),
            **tracks(0x87FBFBE8, 0x914D988D, 256, MIDDLE_STEALTH, (217, 0), YELLOW, 100)}


def medium_stealth_frost():
    side = [(-232, 120), (212, 120), (264, 214), (124, 340), (-300, 340)]
    hull = [slab(STEALTH, "x", side, -256, 256, 24, 32), *arrows_ahead((264, 214), (124, 340), 0, 72), *skis(292, 90, 524, 320, STEALTH, YELLOW)]
    return {"hull": part(0xD37D29CF, MIDDLE, hull),
            **tracks(0x72508573, 0xD92BB82C, 256, MIDDLE_STEALTH_FROST, (217, 0), YELLOW, 100)}


def medium_frost():
    side = [(-232, 120), (212, 120), (336, 240), (320, 358), (-300, 358)]
    return {"hull": part(0x1DF8A272, MIDDLE, [slab(HULL, "x", side, -256, 256, 26, 36), *skis(226, 200, 652, 340)]),
            "turret": part(0x31E34C16, (0, 356, 20), shielded_turret(356, -152) + cannon(490, 150, 420, 584, 46, 58, 38, barrel=PANEL) + [
                post_of_gun(-206, 106)]),
            **tracks(0x4BB36F92, 0xB97F8F2C, 255, MIDDLE_FROST, (191, 0))}


def medium_frost_rockets():
    return {"turret": part(0x231EA617, (0, 347, 20), shielded_turret(356, -152) + rockets(356, -152) + [post_of_gun(-206, 106)])}


def medium_tandem_rockets():
    side = [(-248, 120), (260, 120), (331, 358), (-355, 358)]
    right = tracks(0xEF32980C, 0, 256, MIDDLE_SIZE, (217, 0), thick=92, turn=((0.025, 1, 0), (0.025, 0, -1), (1, -0.025, 0.025)))["right track"]
    return {"hull": part(0x68B536CF, MIDDLE, [slab(HULL, "x", side, -256, 256, 26, 36), opening((86, 358, -180), 118)]), "right track": right}


def medium_hulls():
    """Of the medium tank with flames and of the one with rockets: they differ by a hair"""
    side = [(-232, 120), (320, 120), (388, 240), (298, 358), (-300, 358)]
    hull = [slab(HULL, "x", side, -256, 256, 26, 36), *arrows_ahead((388, 240), (298, 358), 130, 48)]
    return {"with flames": part(0x940B4E36, MIDDLE, hull), "with rockets": part(0x54BD2BB2, MIDDLE, hull)}


def super_tanks():
    return {"hull": part(0x0D30F1D5, MIDDLE, super_hull()),
            "rockets": part(0xD402DAAA, (0, 422, 160), super_turret() + rockets(396, 12)),
            "flames": part(0xB70EB94E, (0, 422, 160), super_turret() + flame_gun(394, 12))}


def tyrant_hulls():
    side = [(-300, 212), (276, 212), (376, 416), (-360, 416)]
    hull = [slab(HULL, "x", side, -288, 288, 26, 36), *both(arrow(46).turned("x", 90).turned("y", 30).moved(190, 416, 280))]
    return {"with flames": part(0x2928C640, MIDDLE, hull), "with rockets": part(0x30E89F48, MIDDLE, hull)}


def small_turret():
    """A six-sided box with a short barrel"""
    sides = [(0, -184), (159, -92), (159, 95), (0, 187), (-159, 95), (-159, -92)]
    inner = [(x * 0.96, z * 0.96) for x, z in sides]
    box = [slab(BLUE, "y", sides, -4, 46, 12, 18), slab(DARK_BLUE, "y", inner, 30, 100, 6, 18), slab(BLUE, "y", sides, 84, 132, 12, 18)]
    gun = [rod(STEEL, (4, 60, 148), (4, 60, 320), 46, 5, 20), mouth((4, 60, 320), 32)]
    return {"box": part(0x184C3347, MIDDLE, box, turn=((0, 1, 0.025), (-1, 0, 0), (0, 0.025, -1))),
            "gun": part(0x28135766, (0, 62, 0), gun, turn=((0.021, -0.013, 1), (-0.904, 0.427, 0.024), (0.428, 0.904, 0.003)))}


MODELS = {"turrets": turrets, "baby tank, rockets": baby_rockets, "baby tandem tank, machine gun": baby_tandem_gatling,
          "baby stealth tank, frost and flames": baby_stealth_frost_flames, "baby stealth tank, rockets": baby_stealth_rockets,
          "baby stealth tank, machine gun": baby_stealth_gatling, "baby frost tank, rockets": baby_frost_rockets,
          "baby frost tank, flames": baby_frost_flames, "medium stealth tank, rockets": medium_stealth_rockets,
          "medium stealth tank, flames": medium_stealth_flames, "medium stealth tank, frost": medium_stealth_frost,
          "medium frost tank": medium_frost, "medium frost tank, rockets": medium_frost_rockets,
          "medium tandem tank, rockets": medium_tandem_rockets, "medium tank": medium_hulls, "super tank": super_tanks,
          "tyrant tank": tyrant_hulls, "small turret": small_turret}
