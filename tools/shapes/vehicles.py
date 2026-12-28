"""The vehicles. Each part stands in place of a mesh of the disc's: its hash, and where its middle lies in the vehicle ("at").

What the rules measure stays the game's: where a Buddy sits, where a shot leaves, how big the thing is. So a hatch has the
height of the seat, a barrel ends where the shot starts, and wheels and tracks reach the ground where the game's do.
"""
import math
from shapes.palette import CHROME, DARK, HULL, IRON, LAMP, PALE, PANEL, STEEL, TAIL_LAMP, TRIM, flat
from shapes.solid import block, both, cut, layers, rect, ring, rod, slab, turned_on
from shapes.vehicle_parts import hatch, lamp, track, wheel

MIDDLE = (0, 0, 0)


def part(mesh, at, pieces):
    return {"mesh": mesh, "at": at}, pieces


def arrow(x, y, z, size):
    """The mark on the tanks' front, on a face that looks ahead; its point is down"""
    s = size
    return slab(PALE, "z", [(x - s * 0.42, y + s), (x + s * 0.42, y + s), (x + s * 0.42, y), (x + s, y), (x, y - s), (x - s, y), (x - s * 0.42, y)], z, z + 5)


def baby_tank():
    side = [(-116, 70), (128, 70), (282, 222), (212, 306), (-190, 306), (-190, 214)]
    hull = [
        slab(HULL, "x", cut(side, 16), -203, 203, 12),
        block(TRIM, (-150, 150), (300, 309), (-168, 190), 4),
        # the engine's lid at the back, its slits, two exhausts
        block(TRIM, (-104, 104), (226, 294), (-202, -186), 6),
        *[block(flat(DARK), (-88, 88), (y, y + 9), (-205, -196), 0) for y in (238, 256, 274)],
        *both(rod(STEEL, (148, 262, -180), (148, 262, -226), 17, 12, 3), rod(flat(DARK), (148, 262, -224), (148, 262, -228), 11, 12)),
    ]
    hull += [arrow(x, 0, 0, 40).turned("x", 40).moved(0, 252, 252) for x in (-118, 118)]  # as the plate leans
    belt = [(-179, 0), (179, 0), (287, 214), (212, 320), (-212, 320), (-288, 214)]
    wheels = [(-128, 74, 42), (0, 74, 42), (128, 74, 42), (-190, 214, 46), (190, 214, 46), (-64, 240, 26), (64, 240, 26)]
    right = track((205, 396), belt, wheels)
    crown = [(-104, -147), (104, -147), (191, -60), (191, 100), (96, 197), (-96, 197), (-191, 100), (-191, -60)]
    turret = [
        turned_on(IRON, "y", (0, 0, 25), [(300, 150), (322, 150)], 24),
        layers(HULL, "y", [(314, [(x * 0.93, z * 0.93 + 2) for x, z in crown]), (330, crown), (424, [(x * 0.96, z * 0.96 + 1) for x, z in crown]), (447, [(x * 0.84, z * 0.84 + 4) for x, z in crown])]),
        *hatch((0, 447, 23), 112),
        *both(block(TRIM, (176, 200), (340, 404), (-40, 78), 7)),
        block(TRIM, (-78, 78), (338, 410), (-172, -138), 9),
        # the gun
        turned_on(IRON, "z", (0, 377, 0), [(176, 84), (206, 84), (222, 70)], 20),
        turned_on(STEEL, "z", (0, 377, 0), [(196, 54), (400, 54)], 20),
        turned_on(flat(IRON), "z", (0, 377, 0), [(300, 57), (318, 57)], 20),
        slab(HULL, "z", cut(rect(-58, 58, 319, 435), 16), 388, 588, 10),
        *both(block(flat(DARK), (52, 60), (352, 402), (426, 450), 0), block(flat(DARK), (52, 60), (352, 402), (468, 492), 0)),
        turned_on(flat(DARK), "z", (0, 377, 0), [(580, 38), (589.5, 38)], 20),
    ]
    return {"hull": part(0x2C20ECDB, MIDDLE, hull),
            "left track": part(0x61C6B5E6, (-204, 191, 0), [p.mirrored() for p in right]),
            "right track": part(0x5C1F5BDA, (204, 192, 0), right),
            "turret": part(0xE35939CF, (0, 307, 25), turret)}


def motorbike():
    tank = [(92, 250), (246, 322), (318, 448), (346, 456), (484, 346), (474, 330), (336, 304), (270, 196), (140, 196)]
    seat = [(-66, 316), (2, 384), (56, 376), (238, 330), (214, 296), (84, 262)]
    tail = [(-92, 258), (-70, 314), (84, 258), (76, 232)]
    body = [
        slab(HULL, "x", cut(tank, 12), -60, 60, 14),
        slab(PANEL, "x", cut(seat, 22, 2), -66, 66, 16),
        slab(HULL, "x", cut(tail, 8), -56, 56, 10),
        block(TAIL_LAMP, (-30, 30), (268, 296), (-96, -78), 5),
        # the engine: a block, its cooling fins, the cover on its side
        block(IRON, (-44, 44), (108, 212), (118, 268), 10),
        *[block(flat(STEEL), (-52, 52), (y, y + 8), (128, 258), 2) for y in (156, 172, 188)],
        *both(turned_on(STEEL, "x", (0, 142, 196), [(40, 36), (60, 36), (66, 28)], 16)),
        # an exhaust on each side
        *both(rod(CHROME, (72, 150, 236), (76, 128, 120), 13, 10), rod(CHROME, (76, 128, 124), (82, 176, -86), 19, 12, 4),
              rod(flat(DARK), (82, 175, -84), (82, 177, -90), 12, 12)),
        # the foot rests
        rod(STEEL, (-136, 112, 200), (136, 112, 200), 14, 10),
        *both(rod(IRON, (92, 112, 200), (140, 112, 200), 22, 10, 5)),
        # the front mudguard and the two struts that hold it
        slab(HULL, "x", [(152 * c + 469, 152 * s + 146) for c, s in ARCH] + [(168 * c + 469, 168 * s + 146) for c, s in ARCH[::-1]], -52, 52, 4),
        *both(rod(CHROME, (46, 400, 372), (46, 292, 436), 12, 10)),
    ]
    headlamp = [turned_on(IRON, "z", MIDDLE, [(-14, 52), (8, 52), (14, 46)], 22), turned_on(flat(LAMP), "z", MIDDLE, [(0, 42), (16, 42), (24, 26)], 22)]
    body += [p.turned("x", TILT).moved(0, 398, 420) for p in headlamp]
    bar = [
        rod(STEEL, (-104, 497, 347), (104, 497, 347), 14, 10),
        *both(rod(PANEL, (70, 497, 347), (140, 497, 347), 22, 12, 5)),
        rod(IRON, (0, 430, 372), (0, 500, 346), 20, 10),
        block(IRON, (-34, 34), (488, 516), (330, 372), 7),
    ]
    return {"body": part(0x2DD28878, MIDDLE, body),
            "front wheel": part(0xC8EE2B8C, (0, 146, 469), wheel((0, 146, 469), 146, 52, 16)),
            "rear wheel": part(0xA33DE8B6, (0, 126, -7), wheel((0, 126, -7), 126, 58, 14)),
            "handlebar": part(0x8FF03E30, (0, 495, 347), bar)}


ARCH = [(math.cos(math.radians(d)), math.sin(math.radians(d))) for d in range(60, 136, 15)]  # over the front wheel
TILT = 52  # degrees: the lamp looks up along the nose


def jeep():
    wall = [(-129, 238), (-129, 344), (-112, 358), (404, 358), (404, 238)]
    bonnet = [(388, 262), (388, 358), (486, 358), (546, 330), (546, 262)]
    body = [
        block(TRIM, (-186, 186), (238, 292), (-122, 420), 6),
        slab(HULL, "x", cut([(112, 250), (146, 168), (322, 168), (356, 250)], 10), -184, 184, 10),
        *both(slab(HULL, "x", wall, 164, 191, 7)),
        block(HULL, (-170, 170), (238, 336), (-129, -104), 7),
        slab(HULL, "x", cut(bonnet, 10), -190, 190, 12),
        block(TRIM, (-60, 60), (354, 364), (404, 484), 4),
        *[block(flat(DARK), (x, x + 14), (360, 366), (416, 472), 0) for x in (-45, -21, 3, 27)],
        *hatch((0, 292, 25), 112, HULL), *hatch((0, 292, 285), 100, HULL),
        # doors: a line and a handle
        *both(block(TRIM, (188, 195), (262, 340), (196, 332), 3), block(flat(CHROME), (194, 200), (312, 322), (212, 244), 0)),
        # the nose, its grille and lamps, a bumper
        block(HULL, (-94, 94), (172, 276), (330, 562), 10),
        block(TRIM, (-88, 88), (184, 270), (552, 570), 6),
        *[block(flat(DARK), (x, x + 11), (194, 260), (566, 573), 0) for x in (-28, -6, 16)],
        *both(*lamp((60, 230, 566), 21)),
        block(STEEL, (-92, 92), (168, 190), (566, 590), 6),
        # the spare wheel on the back, two tail lamps
        *[p.turned("y", 90).moved(0, 290, -148) for p in wheel(MIDDLE, 62, 22, 12)],
        *both(block(TAIL_LAMP, (124, 158), (296, 322), (-137, -124), 4)),
    ]
    return {"body": part(0xFF61C553, MIDDLE, body),
            "front wheels": part(0x942C9B98, (168, 137, 484), wheel((168, 137, 484), 137, 62)),
            "rear wheels": part(0x4F394153, (153, 127, -1), wheel((153, 127, -1), 127, 56))}


MODELS = {"baby tank": baby_tank, "motorbike": motorbike, "jeep": jeep}
