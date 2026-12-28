"""What many vehicles have: wheels, tracks, the opening a Buddy sits in, guns."""
import math
from shapes.palette import DARK, HULL, IRON, PALE, RUBBER, STEEL, TYRE, flat
from shapes.solid import along, around, block, rounded, slab, turned_on


def wheel(at, r, half, hub=0.47, ring=0.66, rubber=TYRE):
    """A wheel on an axle along x: a fat round tyre, and on both sides a black ring and a pale hub (how wide, of its radius). These
    have five sides, as the originals': on a round one it would not show that the wheel turns."""
    def plate(look, wide, inner, outer, edge):
        corners = [(wide * r * math.sin(math.tau * k / 5), wide * r * math.cos(math.tau * k / 5)) for k in range(5)]
        return slab(flat(look), "x", corners, inner, outer, edge, wide * r * 0.4).moved(*at)
    tyre = turned_on(rubber, "x", at, [(-half, r * 0.76), (-half * 0.72, r), (half * 0.72, r), (half, r * 0.76)], r * 0.2, 28)
    sides = []
    for s in (-1, 1):
        sides += [plate(DARK, ring * 1.12, s * half * 0.8, s * (half + 1.5), 0), plate(PALE, hub * 1.12, s * half * 0.8, s * (half + 7), 5)]
    return [tyre, *sides]


def track(x, outline, pads=18, thick=74, grip=7, corner=84):
    """A track from x[0] to x[1] (the outer side) around an outline [(z, y)...], where its pads end; inside it the hull's plate"""
    low, high = sorted(x)
    outer = x[1] > x[0]
    line = rounded(outline, corner, 4)
    round_ = 14
    belt = around(RUBBER, "x", line, rounded([(low, -thick), (low, -grip), (high, -grip), (high, -thick)], round_, 3), loop=True)
    out = [belt]
    for (z, y), (w, u), step in along(line, pads):
        half = step * 0.34
        pad = slab(IRON, "x", [(-half, -grip - 4), (half, -grip - 4), (half, 0), (-half, 0)], low + 3, high - 3, 5, steps=2)
        out.append(pad.turned("x", math.degrees(math.atan2(w, u))).moved(0, y, z))
    plate = (low + 14, high - 40) if outer else (low + 40, high - 14)
    out.append(around(flat(HULL), "x", line, [((plate[0], -thick + 3), (0, 1)), ((plate[1], -thick + 3), (0, 1))]))
    return out


def opening(at, r):
    """The round black opening that a Buddy sits in"""
    return turned_on(flat(DARK), "y", at, [(-6, r), (2, r)], 0, 32)


def cannon(y, start, neck, end, r, half, bore):
    """A gun that looks ahead: a steel barrel from start to neck, then a block that ends where the shot starts, with a black mouth"""
    return [turned_on(STEEL, "z", (0, y, 0), [(start, r), (neck + 10, r)], 4),
            block(HULL, (-half, half), (y - half, y + half), (neck, end), 14, "z"),
            turned_on(flat(DARK), "z", (0, y, 0), [(end - 8, bore), (end + 1.5, bore)], 0)]
