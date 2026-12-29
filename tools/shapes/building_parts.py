"""What buildings are built of: courses of stone, roofs, chimneys, and what is on a wall: windows, doors, arches.

What is on a wall is made lying flat, as somebody in front of it sees it: u to the right, v up from the ground, out towards them;
`on_wall` puts it on a side of the building.
"""
import math

from shapes.palette import WINDOW_GLASS, GLINT, HOLE, INK, flat
from shapes.solid import Piece, around, convex_parts, cross, folds, norm, rect, rounded, slab, sub, turned_on

GAP = 13  # how wide the dark lines between stones and planks are

SIDES = {"right": lambda u, v, out: (out, v, u), "left": lambda u, v, out: (-out, v, -u),   # the side of x above 0, and below
         "ahead": lambda u, v, out: (-u, v, out), "back": lambda u, v, out: (u, v, -out)}   # of z above 0, and below


def on_wall(side, far, pieces):
    """The pieces on that side, the wall so far from the building's middle"""
    put = SIDES[side]
    return [p.each(lambda q: put(q[0], q[1], q[2] + far), lambda w: put(*w)) for p in pieces]


def on_walls(far, pieces, *without):
    """The same on all four sides but those"""
    return [q for side in SIDES if side not in without for q in on_wall(side, far, pieces)]


def facing(way, far, pieces, middle=(0, 0)):
    """The same on a side that looks any way (x, z)"""
    l = math.hypot(*way)
    x, z = way[0] / l, way[1] / l
    put = lambda u, v, out: (x * out - z * u, v, z * out + x * u)
    return [p.each(lambda q: put(q[0], q[1], q[2] + far), lambda w: put(*w)).moved(middle[0], 0, middle[1]) for p in pieces]


# ---------------------------------------------------------------- blocks
def stone(look, x, y, z, r=14, axis="y"):
    """A block with round edges, x = (from, to) and so on, of fewer faces than `block`: buildings have many"""
    sides = {"x": (z, y, x), "y": (x, z, y), "z": (x, y, z)}[axis]
    return slab(look, axis, rect(*sides[0], *sides[1]), *sides[2], min(r, 0.4 * min(b - a for a, b in (x, y, z))), steps=2)


def stretched(pieces, x, y, z):
    """The same thing as many times as wide, tall and long"""
    return [p.each(lambda q: (q[0] * x, q[1] * y, q[2] * z), lambda w: norm((w[0] / x, w[1] / y, w[2] / z))) for p in pieces]


def dark(x, y, z):
    """What one sees between the stones"""
    return slab(flat(INK), "y", rect(*x, *z), *y)


def inner(side, by=12):
    return side[0] + by, side[1] - by


def courses(look, x, z, low, high, count, r=14):
    """Rows of planks or stone on each other, each around the whole building, dark lines between them"""
    tall = (high - low) / count
    rows = [stone(look, x, (low + tall * k + GAP / 2, low + tall * (k + 1) - GAP / 2), z, r) for k in range(count)]
    return [dark(inner(x), (low, high - GAP), inner(z)), *rows]


def bricks(look, x, z, low, high, count, across=2, r=12):
    """The same, with a dark line between one brick and the next, not over the one below"""
    pieces, tall = courses(look, x, z, low, high, count, r), (high - low) / count
    for (a, b), ways in ((x, (("back", -z[0], 1), ("ahead", z[1], -1))), (z, (("right", x[1], 1), ("left", -x[0], -1)))):
        for k in range(count):
            for step in range(1, across + k % 2):
                u = a + (b - a) * (step - (k % 2) / 2) / across
                v = low + tall * k + GAP * 0.4, low + tall * (k + 1) - GAP * 0.4
                pieces += [q for side, far, way in ways for q in on_wall(side, far, [plate(flat(INK), rect(way * u - GAP / 2, way * u + GAP / 2, *v), -6, 2)])]
    return pieces


def tapered(look, sections, r=14):
    """A block that gets narrower upwards: [(height, x from, x to, z from, z to)...]"""
    return loft(look, [(y, rect(*x)) for y, *x in sections], min(r, *(0.3 * (b - a) for _, *x in sections for a, b in (x[:2], x[2:]))))


def loft(look, sections, r=14, steps=2):
    """A block through outlines lying over each other, each of as many corners: [(height, [(x, z)...])...], its upright edges round"""
    rows = [(y, rounded(outline, r, steps)) for y, outline in sections]
    faces, n = [], len(rows[0][1])
    for (y, a), (t, b) in zip(rows, rows[1:]):
        for k in range(n):
            q = (k + 1) % n
            corners = [(a[k][0][0], y, a[k][0][1]), (a[q][0][0], y, a[q][0][1]), (b[q][0][0], t, b[q][0][1]), (b[k][0][0], t, b[k][0][1])]
            way = norm(cross(sub(corners[1], corners[0]), sub(corners[3], corners[0])))
            if way[0] * (a[k][1][0] + a[q][1][0]) + way[2] * (a[k][1][1] + a[q][1][1]) < 0:
                way = tuple(-w for w in way)
            aside = math.hypot(way[0], way[2])
            normals = [norm((w[0] * aside, way[1], w[1] * aside)) for w in (a[k][1], a[q][1], b[q][1], b[k][1])]
            faces += [([corners[i] for i in three], [normals[i] for i in three]) for three in ((0, 1, 2), (0, 2, 3))]
    for (y, row), way in ((rows[0], -1), (rows[-1], 1)):
        faces.append(([(p[0], y, p[1]) for p, _ in row], [(0, way, 0)] * n))
    return Piece(look, faces)


def sheet(look, corners, way, lift=4):
    """Something painted on a flat side; way: the side's way out"""
    return Piece(flat(look), [([tuple(p[i] + way[i] * lift for i in range(3)) for p in corners], [way] * len(corners))])


def seam(look, a, b, way, wide=9, lift=4):
    """A line painted on something flat from a to b; way: the flat thing's way out"""
    side = norm(cross(sub(b, a), way))
    put = lambda p, s: tuple(p[i] + side[i] * s * wide / 2 for i in range(3))
    return sheet(look, [put(a, -1), put(a, 1), put(b, 1), put(b, -1)], way, lift)


def plate(look, outline, a, b, r=0.0, corner=None):
    """A flat thing on a wall, from a to b outwards. It has no back; what is only painted (`flat`, no r) is its front alone"""
    if look.ink or r:
        line, r = rounded(outline, corner or r or 1e-3, 2 if corner or r else 1), min(r, (b - a) / 2)
        while r > 0.1 and folds(line, r):        # a short side of the outline leaves less room
            r *= 0.8
        whole = around(look, "z", line, rounded([(a, 0), (b, 0), (b, -r)], r, 2, ends=True) if r else [((a, 0), (0, 1)), ((b, 0), (0, 1))])
        return Piece(look, [f for f in whole.faces if any(w[2] > -0.5 for w in f[1])])
    return Piece(look, [([(*outline[k], b) for k in part], [(0, 0, 1)] * len(part)) for part in convex_parts(outline)])


def painted(look, outline, out):
    return plate(flat(look), outline, 0, out)


def bar(look, u, v, out=(0, 20), r=5):
    return plate(look, rect(*u, *v), *out, r)


# ---------------------------------------------------------------- windows and doors
def arch(u, half, low, spring, count=8):
    """The outline of a doorway: straight up to `spring`, half a circle above"""
    return [(u - half, low), (u + half, low)] + [(u + half * math.cos(math.pi * k / count), spring + half * math.sin(math.pi * k / count)) for k in range(count + 1)]


def glints(u, v, wide, tall, look=GLINT, out=7):
    """Two strokes of light that lean, on the glass in the middle of (u, v)"""
    stroke = lambda at, w: [(at - w - tall / 4, v - tall / 2), (at + w - tall / 4, v - tall / 2), (at + w + tall / 4, v + tall / 2), (at - w + tall / 4, v + tall / 2)]
    return [plate(flat(look), stroke(u - wide * 0.1, wide * 0.07), 2, out), plate(flat(look), stroke(u + wide * 0.12, wide * 0.03), 2, out)]


def framed(frame, u, v, out):
    """A bar with a dark line around it"""
    return [plate(flat(INK), rect(u[0] - 7, u[1] + 7, v[0] - 7, v[1] + 7), 0, 7), bar(frame, u, v, (0, out))]


def window(frame, u, v, across=(), up=(), thick=13, glass=WINDOW_GLASS):
    """Dark glass from u[0] to u[1] and v[0] to v[1], a sill under it, bars across at these heights and up at these places"""
    pieces = [plate(flat(glass), rect(*u, *v), 0, 4)]
    if u[1] - u[0] > 240:
        pieces += glints((u[0] + u[1]) / 2, (v[0] + v[1]) / 2, min(u[1] - u[0], 260), (v[1] - v[0]) * 0.6)
    for p in up:
        pieces += framed(frame, (p - thick, p + thick), v, 17)
    for h in (v[0], *across):
        pieces += framed(frame, (u[0] - 6, u[1] + 6), (h - thick, h + thick), 22)
    return pieces


def arch_stones(look, u, half, spring, wide, legs=3, top=7, low=0, out=(0, 30)):
    """Stones around a doorway: `legs` on each side, `top` over it, each `wide`, on something dark"""
    outlines = []
    for k in range(legs):
        v = [low + (spring - low) * (k + s) / legs for s in (0, 1)]
        outlines += [rect(u - half - wide, u - half, *v), rect(u + half, u + half + wide, *v)]
    for k in range(top):
        a, b = math.pi * k / top, math.pi * (k + 1) / top
        ring = lambda r, t: (u + r * math.cos(t), spring + r * math.sin(t))
        outlines.append([ring(half, a), ring(half + wide, a), ring(half + wide, (a + b) / 2), ring(half + wide, b), ring(half, b)])

    def smaller(outline):
        x, y = (sum(p[i] for p in outline) / len(outline) for i in (0, 1))
        share = 1 - GAP / wide
        return [(x + (a - x) * share, y + (b - y) * share) for a, b in outline]
    return [plate(flat(INK), arch(u, half + wide + 8, low, spring), 0, 6), *(plate(look, smaller(o), *out, 9) for o in outlines)]


def doorway(outline, look=HOLE, out=6):
    return plate(flat(look), outline, 0, out)


# ---------------------------------------------------------------- roofs and chimneys
def thick_line(line, thick):
    """A line that goes over a building from its right to its left, made `thick` inwards: an outline"""
    n = len(line)
    ways = []
    for k in range(n):
        a, b = line[max(k - 1, 0)], line[min(k + 1, n - 1)]
        if 0 < k < n - 1:
            (p, q), (r, s) = unit(line[k - 1], line[k]), unit(line[k], line[k + 1])
            m = ((p + r) / 2, (q + s) / 2)
            l = m[0] * m[0] + m[1] * m[1]
            ways.append((m[0] / l, m[1] / l))
        else:
            ways.append(unit(a, b))
    return list(line) + [(p[0] + w[1] * -thick, p[1] + w[0] * thick) for p, w in zip(line, ways)][::-1]


def unit(a, b):
    l = math.dist(a, b)
    return (b[0] - a[0]) / l, (b[1] - a[1]) / l


def roof(look, line, z, thick=0, r=26):
    """A roof over the whole length: its line from right to left as one looks at the gable, (x, y)...; thick: open below, so thick"""
    return slab(look, "z", thick_line(line, thick) if thick else line, *z, r, steps=2)


def chimney(look, x, z, low, high, rows, hole=0.36, across=2):
    """Rows of stones with a dark hole on top"""
    wide = min(x[1] - x[0], z[1] - z[0])
    middle = ((x[0] + x[1]) / 2, high, (z[0] + z[1]) / 2)
    return [*bricks(look, x, z, low, high, rows, across), turned_on(flat(HOLE), "y", middle, [(-4, wide * hole), (5, wide * hole)], 0, 16)]
