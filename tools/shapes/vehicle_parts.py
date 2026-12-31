"""What many vehicles have: wheels, tracks, the opening a Buddy sits in, guns."""
import math
from hd_arms import cross, sub
from shapes.palette import DARK, HULL, IRON, PALE, RUBBER, STEEL, TYRE, flat
from shapes.solid import Row, along, around, block, rounded, slab, turned_on


def wheel(at, r, half, hub=0.47, ring=0.66, rubber=TYRE):
    """A wheel on an axle along x: a fat round tyre, and on both sides a black ring and a pale hub (how wide, of its radius). The hub
    has five sides, as the originals', and the tyre broad marks across it: on a round thing of one colour it would not show that it turns."""
    def plate(look, wide, inner, outer, edge):
        corners = [(wide * r * math.sin(math.tau * k / 5), wide * r * math.cos(math.tau * k / 5)) for k in range(5)]
        return slab(flat(look), "x", corners, inner, outer, edge, wide * r * 0.4).moved(*at)
    tyre = turned_on(rubber, "x", at, [(-half, r * 0.76), (-half * 0.72, r), (half * 0.72, r), (half, r * 0.76)], r * 0.2, 28)
    profile, mark = [(-half - 1, 0), (-half - 1, r * 0.76), (-half * 0.72, r + 1.5), (half * 0.72, r + 1.5), (half + 1, r * 0.76), (half + 1, 0)], DARK if rubber is TYRE else TYRE
    sides = []
    for k in range(6):                                           # each a slice of a tyre a little larger
        turns = [math.radians(60 * k + by) for by in (-8, 0, 8)]
        slice_ = [((0, 0), (0, 0)), *(((0, 0), (math.sin(t), math.cos(t))) for t in turns)]
        sides.append(around(flat(mark), "x", slice_, rounded(profile, r * 0.2, 3, ends=True)).moved(*at))
    for s in (-1, 1):
        sides += [plate(DARK, ring * 1.12, s * half * 0.8, s * (half + 1.5), 0), plate(PALE, hub * 1.12, s * half * 0.8, s * (half + 7), 5)]
    return [tyre, *sides]


def on_way(at, out):
    """Where a point goes of what lies at (z, y) with its upper side turned to (z, y)"""
    (z, y), (w, u) = at, out
    return lambda p: (p[0], y + p[1] * u - p[2] * w, z + p[1] * w + p[2] * u)


def track(x, outline, pads=18, thick=74, grip=7, plate=HULL):
    """A track from x[0] to x[1] (the outer side) around an outline [(z, y)...], where its pads end; inside it a plate of the hull, seen from
    outside only: the other side is dark"""
    low, high = sorted(x)
    outer = x[1] > x[0]
    line = rounded(outline, thick + 10, 4)
    round_ = 14
    belt = around(DARK, "x", line, rounded([(low, -thick), (low, -grip), (high, -grip), (high, -thick)], round_, 3), loop=True)
    length = along(line, pads)[0][2]
    half = length * 0.34
    pad = slab(IRON, "x", [(-half, -grip - 4), (half, -grip - 4), (half, 0), (-half, 0)], low + 3, high - 3, 5, steps=2)
    STEPS = 8                                                    # the lower side runs ahead along the line, so its pads go against it
    out = [belt, Row(pad, [[on_way(*place) for *place, _ in along(line, pads, step / STEPS)] for step in range(STEPS)], length)]
    ends = (low + 14, high - 40) if outer else (low + 40, high - 14)
    middle = sum(ends) / 2
    for look, a, b in ((plate, middle, ends[outer]), (RUBBER, ends[not outer], middle)):
        out.append(around(flat(look), "x", line, [((x, -thick + 3), (0, 1)) for x in sorted((a, b))]))
    return out


def opening(at, r):
    """The round black opening that a Buddy sits in"""
    return turned_on(flat(DARK), "y", at, [(-6, r), (2, r)], 0, 32)


def cannon(y, start, neck, end, r, half, bore, wide=None, apart=0, look=HULL, barrel=STEEL):
    """A gun that looks ahead: a barrel from start to neck, then a block that ends where the shot starts, with a black mouth. wide: half
    the block's width where it is not a square; apart: two barrels and mouths, so far from the middle"""
    out = [block(look, (-(wide or half), wide or half), (y - half, y + half), (neck, end), 14, "z")]
    for x in (-apart, apart) if apart else (0,):
        out += [turned_on(barrel, "z", (x, y, 0), [(start, r), (neck + 10, r)], 4), mouth((x, y, end), bore)]
    return out


def mouth(at, bore):
    """The black hole of a gun that looks ahead and ends at `at`"""
    return turned_on(flat(DARK), "z", at, [(-8, bore), (1.5, bore)])


def lying_on(look, outline, a, b, c, thick=6):
    """A mark seen from above as an outline [(x, z)...], on the plane through three points"""
    n = cross(sub(b, a), sub(c, a))
    height = lambda x, z: a[1] - (n[0] * (x - a[0]) + n[2] * (z - a[2])) / n[1]
    return slab(flat(look), "y", outline, -30, thick).each(lambda p: (p[0], p[1] + height(p[0], p[2]), p[2]), lambda w: w)
