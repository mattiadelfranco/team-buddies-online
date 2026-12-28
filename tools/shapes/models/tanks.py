"""The tanks."""
from shapes.palette import HULL, PALE
from shapes.solid import MIDDLE, part, slab
from shapes.vehicle_parts import cannon, opening, track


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


MODELS = {"baby tank": baby_tank}
