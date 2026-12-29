"""What the tanks are put together from, the plain ones (models/tanks.py) and the mixed ones (models/mixed_tanks.py)."""
import math
from shapes.palette import DARK, HULL, PALE, PANEL, RUBBER, STEALTH, STEEL, YELLOW, flat
from shapes.solid import MIDDLE, around, block, both, part, rod, rounded, slab, turned_on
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

TILTED = ((0.025, 1, 0), (0, 0, 1), (-1, 0.025, 0))               # how a few meshes lie: turned by a hair around the way ahead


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


def shielded_turret(floor, back, look=HULL, x=0):
    """The turret of the guns that fire fast: smaller, its opening further back, a leaning shield ahead of it. back: where it begins"""
    shield = slab(look, "x", [(back + 278, floor + 133), (back + 318, floor + 268), (back + 344, floor + 268), (back + 344, floor + 23),
                              (back + 278, floor + 23)], -132, 132, 10, 12)
    return moved([*turret(180, back, back + 344, floor, floor + 149, back + 155, 116, look), shield], x)


# The guns of a shielded turret. floor and back: the turret's.

def machine_gun(floor, back, look=STEEL, x=0):
    """One thick barrel"""
    end = (0, floor + 129, back + 642)
    hole = turned_on(flat(DARK), "z", MIDDLE, [(-8, 46), (3, 46)]).turned("x", -7.6).moved(*end)
    return moved([rod(look, (0, floor + 171, back + 328), end, 66, 6, 20), hole], x)


def rockets(floor, back, stealth=False):
    """A box with four holes. A stealth tank's is dark with a yellow band, the others have marks and an end of the second colour"""
    low, high, start, end = floor + 28, floor + 220, back + 300, back + 664
    box = lambda look, a, b, by=0, r=14: block(look, (-88 - by, 88 + by), (low - by, high + by), (a, b), r, "z")
    if stealth:
        out = [box(YELLOW, start, back + 418), box(RUBBER, back + 410, back + 432, 1, 6), box(STEALTH, back + 424, end)]
    else:
        side = [(back + 380, 26), (back + 440, 26), (back + 440, 56), (back + 510, 0), (back + 440, -56), (back + 440, -26), (back + 380, -26)]
        mark = slab(PALE, "x", [(z, floor + 124 + y) for z, y in side], 86, 91)
        out = [box(HULL, start, end - 62), box(RUBBER, end - 72, end - 48, 1, 6), box(PANEL, end - 56, end), *both(mark),
               arrow(52).turned("x", 90).moved(0, high, back + 450)]
    for y in (floor + 78, floor + 170):
        out += both(mouth((42, y, end), 31))
    return out


def flame_gun(floor, back, stealth=False):
    """A fat six-sided barrel, widest in its middle, an edge at the top"""
    middle, end = floor + 136, back + 640
    six = [(math.sin(math.tau * k / 6), math.cos(math.tau * k / 6)) for k in range(6)]

    def ring(look, *profile, r=0):
        """profile: [(how far ahead of the turret's back, how far from the barrel's middle to an edge)...]"""
        least = min(w for _, w in profile)
        section = [(back + z, (w - least) * 0.87) for z, w in profile]
        return around(look, "z", rounded([(x * least, y * least) for x, y in six], 24), rounded([*section, (section[-1][0], -r - 6)], r or 1, 3,
                                                                                               ends=True)).moved(0, middle, 0)

    body, tip = (STEALTH, STEALTH) if stealth else (HULL, PANEL)
    out = [ring(body, (300, 98), (472, 130), (596, 98), r=10), ring(RUBBER, (582, 104), (600, 100)), ring(tip, (592, 99), (640, 86), r=8),
           mouth((0, middle, end), 52)]
    if stealth:
        out.append(ring(YELLOW, (466, 132), (478, 131), (548, 113), (552, 106)))
    slope = math.degrees(math.atan2(28, 172))                    # its first half, where the marks lie, widens by so much
    mark = arrow(34).turned("x", 90 + slope).moved(0, 102, back + 404)
    return out + [mark.turned("z", turn).moved(0, middle, 0) for turn in (-90, -30, 30, 90)]


def stealth_gun(y, start, neck, end, r, half, bore):
    """A dark gun, the end of its block yellow"""
    return cannon(y, start, neck, end - 72, r, half - 4, 1, look=STEALTH, barrel=STEALTH) + [
        block(RUBBER, (-half, half), (y - half, y + half), (end - 88, end - 62), 6, "z"),
        block(YELLOW, (-half, half), (y - half, y + half), (end - 70, end), 14, "z"), mouth((0, y, end), bore)]


def post_of_gun(x, z):
    """What the second gun stands on, beside the turret"""
    return rod(STEEL, (x, 380, z), (x, 500, z), 26)


def second_gun(x, y, z, look=HULL):
    """The small gun beside a frost tank's turret, its middle at x, y, z"""
    return [turned_on(look, "z", (x, y, z), [(-90, 34), (-42, 62), (44, 50)], 12), rod(STEEL, (x, y, z - 6), (x, y, z + 204), 36, 5, 18),
            mouth((x, y, z + 204), 24)]


def super_hull():
    """With two more openings at the back"""
    side = [(-320, 230), (280, 230), (404, 422), (-396, 422)]
    return [slab(HULL, "x", side, -320, 320, 26, 36), *both(opening((149, 422, -230), 118))]


def super_turret():
    """With the two boxes that stand on it"""
    pods = both(block(HULL, (172, 256), (540, 751), (120, 232), 14, "z"))
    for y in (620, 700):
        pods += both(mouth((214, y, 232), 30))
    return turret(214, -24, 340, 422, 580, 138) + pods


def skis(x, start, end, top, body=HULL, tip=PANEL):
    """The two skis under the front of a frost tank, with a mark on each, and the legs that hold them: from x on, 150 wide, from start
    to end. top: how high the legs go"""
    turn = end - 120                                             # where a ski begins to bend up
    ski = slab(body, "x", [(start, 0), (turn + 16, 0), (turn + 16, 80), (start, 80)], x, x + 150, 14, 16)
    nose = slab(tip, "x", [(turn, 0), (turn + 62, 20), (end, 76), (end, 136), (turn + 56, 92), (turn, 80)], x, x + 150, 12, 16)
    leg = slab(RUBBER, "z", [(x - 56, 100), (x + 34, 60), (x + 134, 60), (x + 124, 90), (x - 16, top), (x - 56, top)], start + 30, start + 96, 10, 12)
    mark = arrow(44).turned("x", 90).moved(x + 75, 80, (start + 106 + turn) / 2 + 8)
    return both(ski, nose, leg, mark)
