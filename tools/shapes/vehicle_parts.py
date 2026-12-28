"""What many vehicles have: wheels, tracks, hatches, lamps, guns."""
import math
from shapes.palette import CHROME, DARK, HULL, IRON, LAMP, RUBBER, STEEL, TRIM, TYRE, flat
from shapes.solid import along, closed, cut, inset, ring, slab, turned_on


def wheel(at, r, half, lugs=14, bolts=5):
    """A wheel on an axle along x: tyre with lugs, rim, hub and bolts on both sides"""
    x, y, z = at
    grip = r * 0.07  # the lugs stand out this much
    b = r - grip
    out = [turned_on(TYRE, "x", at, [(-half, b * 0.60), (-half, b * 0.80), (-half * 0.66, b), (half * 0.66, b), (half, b * 0.80), (half, b * 0.60)], 24)]
    lug = [(-half * 0.98, b * 0.84), (-half * 0.66, r), (half * 0.66, r), (half * 0.98, b * 0.84), (half * 0.6, b * 0.9), (-half * 0.6, b * 0.9)]
    wide = math.pi * r / lugs * 0.56
    for k in range(lugs):
        out.append(slab(flat(TYRE), "z", lug, -wide, wide).turned("x", 360 * k / lugs).moved(*at))
    for s in (-1, 1):
        out.append(turned_on(flat(DARK), "x", at, [(s * half * 0.9, b * 0.62), (s * (half + 1), b * 0.62)], 24))
        out.append(turned_on(CHROME, "x", at, [(s * half * 0.9, b * 0.50), (s * (half + 1), b * 0.50), (s * (half + 5), b * 0.42)], 20))
        out.append(turned_on(flat(STEEL), "x", at, [(s * half, b * 0.20), (s * (half + 11), b * 0.20), (s * (half + 15), b * 0.14)], 12))
        for q in ring(b * 0.32, bolts):
            out.append(turned_on(flat(IRON), "x", (x, y + q[1], z + q[0]), [(s * half, r * 0.045), (s * (half + 9), r * 0.045)], 6))
    return out


def track(x, outline, wheels, pads=26, thick=34, grip=12, plate=HULL):
    """A track from x[0] to x[1] (the outer side) around an outline [(z, y)...], and the wheels inside it [(z, y, r)...].
    The outline is where its pads end."""
    a, b = x
    away = 1 if b > a else -1
    belt = inset(cut(outline, 46, 3), grip)
    hole = inset(belt, thick)
    n, faces = len(belt), []
    # the belt, a ring: four sides around the hole
    corner = lambda q, h: (h, q[1], q[0])
    for k in range(n):
        p, q, r, s = belt[k], belt[(k + 1) % n], hole[(k + 1) % n], hole[k]
        faces += [[corner(p, a), corner(q, a), corner(q, b), corner(p, b)], [corner(s, a), corner(s, b), corner(r, b), corner(r, a)],
                  [corner(p, a), corner(s, a), corner(r, a), corner(q, a)], [corner(p, b), corner(q, b), corner(r, b), corner(s, b)]]
    out = [closed(RUBBER, faces)]
    for (z, y), way, step in along(belt, pads, 0.5):
        pad = [(-step * 0.33, -3), (step * 0.33, -3), (step * 0.24, grip), (-step * 0.24, grip)]
        turn = way + 180 if sum(p[0] * q[1] - q[0] * p[1] for p, q in zip(belt, belt[1:] + belt[:1])) > 0 else way
        out.append(slab(IRON, "x", pad, min(a, b) + 5, max(a, b) - 5).turned("x", turn).moved(0, y, z))
    inner = inset(belt, thick - 2)
    out.append(slab(flat(plate), "x", inner, *sorted((a + away * 16, b - away * 44))))
    for z, y, r in wheels:
        side = lambda h: b - away * h
        out.append(turned_on(TYRE, "x", (0, y, z), [(side(46), r), (side(16), r), (side(10), r - 6)], 18))
        out.append(turned_on(CHROME, "x", (0, y, z), [(side(12), r * 0.62), (side(5), r * 0.62), (side(2), r * 0.52)], 14))
        out.append(turned_on(flat(IRON), "x", (0, y, z), [(side(6), r * 0.22), (side(-3), r * 0.22)], 8))
    return out


def hatch(at, r, look=TRIM):
    """The opening that a Buddy sits in: a black round hole with a collar around it, on the top of what it is in"""
    x, y, z = at
    return [turned_on(flat(DARK), "y", at, [(-6, r), (1.5, r)], 28),
            turned_on(flat(look), "y", at, [(-6, r), (5, r), (7, r + 4), (7, r + 13), (2, r + 19), (-6, r + 19)], 28, loop=True)]


def lamp(at, r, look=LAMP, rim=IRON):
    """A lamp that looks ahead"""
    return [turned_on(rim, "z", at, [(-8, r + 9), (6, r + 9), (10, r + 4)], 18), turned_on(flat(look), "z", at, [(0, r), (12, r), (17, r * 0.6)], 18)]
