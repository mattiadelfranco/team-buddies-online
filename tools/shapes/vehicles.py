"""The vehicles: the original's simple shape and parts, with round edges. No parts that the original does not have, but for a
few small ones on the motorbike and the jeep.

Each part stands in place of a mesh of the disc's: its hash, and where its middle lies in the vehicle ("at"). What the rules
measure stays the game's: where a Buddy sits, where a shot leaves, how big the thing is.
"""
from shapes.palette import DARK, HULL, LAMP, PALE, PANEL, STEEL, TAIL_LAMP, flat
from shapes.solid import block, both, rod, slab, turned_on
from shapes.vehicle_parts import cannon, opening, track, wheel

MIDDLE = (0, 0, 0)


def part(mesh, at, pieces):
    return {"mesh": mesh, "at": at}, pieces


def arrow(x, y, z, s):
    """The mark on a tank's front, on a face that looks ahead; its point is down"""
    b = s * 0.42
    return slab(PALE, "z", [(x - b, y + s), (x + b, y + s), (x + b, y), (x + s, y), (x, y - s), (x - s, y), (x - b, y)], z, z + 4)


def baby_tank():
    side = [(-116, 70), (128, 70), (284, 222), (212, 307), (-191, 307), (-191, 214)]
    hull = [slab(HULL, "x", side, -203, 203, 24, 34)]
    hull += [arrow(x, 0, 0, 44).turned("x", 40).moved(0, 254, 254) for x in (-112, 112)]  # as the plate leans
    right = track((205, 396), [(-179, 0), (179, 0), (287, 214), (212, 320), (-212, 320), (-288, 214)])
    crown = [(-104, -147), (104, -147), (191, -60), (191, 100), (96, 197), (-96, 197), (-191, 100), (-191, -60)]
    turret = [slab(HULL, "y", crown, 300, 447, 28, 54), opening((0, 447, 23), 122), *cannon(377, 170, 390, 588, 50, 58, 38)]
    return {"hull": part(0x2C20ECDB, MIDDLE, hull),
            "left track": part(0x61C6B5E6, (-204, 191, 0), [p.mirrored() for p in right]),
            "right track": part(0x5C1F5BDA, (204, 192, 0), right),
            "turret": part(0xE35939CF, (0, 307, 25), turret)}


def motorbike():
    frame = [(88, 236), (148, 128), (258, 128), (330, 306), (490, 336), (326, 454), (252, 316), (88, 262)]
    tail = [(-90, 246), (90, 240), (96, 264), (-34, 330)]
    seat = [(-40, 326), (4, 386), (254, 326), (82, 250)]
    body = [
        slab(HULL, "x", frame, -58, 58, 14, 18),
        slab(HULL, "x", tail, -58, 58, 12, 14),
        slab(PANEL, "x", seat, -68, 68, 18, 24),
        # the foot rests
        rod(HULL, (-100, 110, 200), (100, 110, 200), 17), *both(rod(PANEL, (94, 110, 200), (140, 110, 200), 23, 7)),
        # a little more than the original: the two struts of the front wheel, a tail lamp
        *both(rod(STEEL, (34, 380, 392), (34, 290, 446), 11)),
        block(TAIL_LAMP, (-26, 26), (262, 288), (-88, -70), 7),
    ]
    lamp = [turned_on(flat(DARK), "z", MIDDLE, [(-10, 46), (3, 46)]), turned_on(flat(LAMP), "z", MIDDLE, [(0, 35), (8, 35)], 5)]
    body += [p.each(lambda q: (q[0], q[1] * 1.35, q[2]), lambda n: n).turned("x", 55).moved(0, 394, 408) for p in lamp]  # along the nose
    bar = [rod(HULL, (-90, 497, 347), (90, 497, 347), 17), *both(rod(PANEL, (82, 497, 347), (140, 497, 347), 24, 8)),
           rod(STEEL, (0, 420, 340), (0, 497, 347), 15)]
    return {"body": part(0x2DD28878, MIDDLE, body),
            "front wheel": part(0xC8EE2B8C, (0, 146, 469), wheel((0, 146, 469), 146, 58)),
            "rear wheel": part(0xA33DE8B6, (0, 126, -7), wheel((0, 126, -7), 126, 62)),
            "handlebar": part(0x8FF03E30, (0, 495, 347), bar)}


def jeep():
    body = [
        slab(HULL, "x", [(-124, 240), (110, 240), (110, 168), (376, 168), (376, 294), (-124, 294)], -188, 188, 12, 14),
        *both(block(HULL, (166, 192), (238, 358), (-129, 410), 12)),
        slab(HULL, "x", [(364, 254), (364, 294), (394, 358), (500, 358), (546, 334), (546, 254)], -191, 191, 20, 24),
        block(HULL, (-94, 94), (170, 290), (330, 572), 16),
        opening((0, 294, 20), 114), opening((0, 294, 254), 105),
        # the two lamps; a little more than the original: a bumper, two tail lamps
        *both(turned_on(flat(DARK), "z", (48, 228, 0), [(560, 32), (574, 32)]), turned_on(flat(LAMP), "z", (48, 228, 0), [(566, 24), (579, 24)], 5)),
        block(STEEL, (-90, 90), (170, 194), (562, 590), 10),
        *both(block(TAIL_LAMP, (118, 154), (254, 280), (-132, -116), 7)),
    ]
    return {"body": part(0xFF61C553, MIDDLE, body),
            "front wheels": part(0x942C9B98, (168, 137, 484), wheel((168, 137, 484), 137, 66)),
            "rear wheels": part(0x4F394153, (153, 127, -1), wheel((153, 127, -1), 127, 60))}


MODELS = {"baby tank": baby_tank, "motorbike": motorbike, "jeep": jeep}
