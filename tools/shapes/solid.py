"""Pieces that the port's own models are built of: blocks with their edges taken off, round things, tubes, plates.

A model is a list of pieces and lies as it stands in the world: x to its right, y up, z ahead, the ground at y = 0, 512 to a tile.
A piece is one closed shape in one colour (a Look); it gets its own ink around it. Its faces are flat and convex, and `packed`
makes of them the drawing that runtime/hd_arms.cpp reads.
"""
import math, struct
from collections import namedtuple

from hd_arms import cross, dot, norm, sub

# rgb: its colour in the light; low: how much of it is left where it is turned away, 0..1; ink: has it a black line around it;
# paint: which colour of a vehicle it is, for one that is painted anew (0: none, 1: its hull, 2: the hull's darker one, 3: the panels)
Look = namedtuple("Look", "rgb low ink paint", defaults=(0,))
AXES = {"x": (0, 2, 1), "y": (1, 0, 2), "z": (2, 0, 1)}  # an axis, and the two that an outline across it is drawn in


def facing(points):
    """The way a flat face looks from which its corners go around to the left"""
    n = [0, 0, 0]
    for a, b in zip(points[1:], points[2:]):
        n = [x + y for x, y in zip(n, cross(sub(a, points[0]), sub(b, points[0])))]
    return norm(n)


class Piece:
    """faces: [(corners, their normals)...], the corners in any order around: `closed` turns them outwards."""

    def __init__(self, look, faces):
        self.look, self.faces = look, faces

    def each(self, point, way):
        return Piece(self.look, [([point(p) for p in c], [way(n) for n in m]) for c, m in self.faces])

    def moved(self, x=0, y=0, z=0):
        return self.each(lambda p: (p[0] + x, p[1] + y, p[2] + z), lambda n: n)

    def turned(self, axis, degrees, about=(0, 0, 0)):
        k, i, j = AXES[axis]
        c, s = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))

        def turn(v):
            o = list(v)
            o[i], o[j] = c * v[i] - s * v[j], s * v[i] + c * v[j]
            return tuple(o)
        return self.each(lambda p: tuple(a + b for a, b in zip(turn(sub(p, about)), about)), turn)

    def mirrored(self):
        """The same on the other side"""
        flip = lambda v: (-v[0], v[1], v[2])
        return self.each(flip, flip)


def both(*pieces):
    """The pieces and the same on the other side"""
    return [q for p in pieces for q in (p, p.mirrored())]


# ---------------------------------------------------------------- outlines: [(u, v)...] around
def area(outline):
    return sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(outline, outline[1:] + outline[:1])) / 2


def inset(outline, by):
    """The outline with every side moved in"""
    way, n, out = 1 if area(outline) > 0 else -1, len(outline), []
    for i, p in enumerate(outline):
        lines = []
        for a, b in ((outline[i - 1], p), (p, outline[(i + 1) % n])):
            u, v = b[0] - a[0], b[1] - a[1]
            l = math.hypot(u, v)
            m = (-v / l * way, u / l * way)
            lines.append((*m, m[0] * a[0] + m[1] * a[1] + by))
        (a, b, c), (d, e, f) = lines
        det = a * e - b * d
        out.append((p[0] + a * by, p[1] + b * by) if abs(det) < 1e-6 else ((c * e - b * f) / det, (a * f - c * d) / det))
    return out


def same_sides(a, b):
    """Does every side of an outline still run the way it did?"""
    n = len(a)
    return all((a[k][0] - a[k - 1][0]) * (b[k][0] - b[k - 1][0]) + (a[k][1] - a[k - 1][1]) * (b[k][1] - b[k - 1][1]) > 0 for k in range(n))


def cut(outline, by, steps=1):
    """The outline with its corners taken off, `by` from each; more steps make them round"""
    out, n = [], len(outline)
    for i, p in enumerate(outline):
        ends = []
        for q in (outline[i - 1], outline[(i + 1) % n]):
            l = math.dist(p, q)
            t = min(by, l * 0.45) / l
            ends.append((p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t))
        a, b = ends
        for k in range(steps + 1):
            t = k / steps
            out.append(tuple((1 - t) ** 2 * a[j] + 2 * t * (1 - t) * p[j] + t * t * b[j] for j in (0, 1)))
    return out


def rect(u0, u1, v0, v1):
    return [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]


def ring(r, sides, u=0, v=0, start=0.0):
    return [(u + r * math.cos(2 * math.pi * (k + start) / sides), v + r * math.sin(2 * math.pi * (k + start) / sides)) for k in range(sides)]


def convex_parts(points, outline):
    """The numbers of an outline's corners, as one face where it is convex, else as triangles (its ears, one by one)"""
    way = 1 if area(outline) > 0 else -1
    turn = lambda a, b, c: way * ((outline[b][0] - outline[a][0]) * (outline[c][1] - outline[a][1]) - (outline[b][1] - outline[a][1]) * (outline[c][0] - outline[a][0]))
    left = list(range(len(outline)))
    if all(turn(left[i - 2], left[i - 1], left[i]) > -1e-6 for i in left):
        return [left]
    out = []
    while len(left) > 3:
        for i in range(len(left)):
            a, b, c = left[i - 1], left[i], left[(i + 1) % len(left)]
            if turn(a, b, c) > 1e-9 and not any(turn(a, b, p) >= 0 and turn(b, c, p) >= 0 and turn(c, a, p) >= 0 for p in left if p not in (a, b, c)):
                out.append([a, b, c])
                left.pop(i)
                break
        else:
            raise ValueError("an outline that crosses itself")
    return out + [left]


# ---------------------------------------------------------------- pieces
def closed(look, faces, ways=None):
    """A piece of flat faces, all turned outwards: the space they close in is positive. ways: the normals, for a round one."""
    volume = sum(dot(f[0], cross(f[i], f[i + 1])) for f in faces for i in range(1, len(f) - 1))
    out = []
    for i, f in enumerate(faces):
        m = list(ways[i]) if ways and ways[i] else None
        if volume < 0:
            f, m = f[::-1], m and m[::-1]
        parts = [range(len(f))]
        if len(f) == 4:  # a quad that is not flat: two triangles
            n = norm(cross(sub(f[1], f[0]), sub(f[2], f[0])))
            if abs(dot(n, sub(f[3], f[0]))) > 0.2:
                parts = [(0, 1, 2), (0, 2, 3)]
        for p in parts:
            c = [tuple(f[k]) for k in p]
            n = facing(c)
            if n != [0, 0, 0]:
                out.append((c, [tuple(m[k]) for k in p] if m else [tuple(n)] * len(c)))
    return Piece(look, out)


def layers(look, axis, levels):
    """A closed piece through outlines of as many corners, one over the other: [(how far along the axis, outline)...]"""
    k, i, j = AXES[axis]

    def at(h, q):
        p = [0, 0, 0]
        p[k], p[i], p[j] = h, *q
        return tuple(p)
    rows = [[at(h, q) for q in outline] for h, outline in levels]
    n, faces = len(rows[0]), []
    for a, b in zip(rows, rows[1:]):
        faces += [[a[c], a[(c + 1) % n], b[(c + 1) % n], b[c]] for c in range(n)]
    first, last = levels[0][1], levels[-1][1]
    faces += [[rows[0][c] for c in part][::-1] for part in convex_parts(rows[0], first)]
    faces += [[rows[-1][c] for c in part] for part in convex_parts(rows[-1], last)]
    return closed(look, faces)


def slab(look, axis, outline, a, b, edge=0):
    """An outline made thick, from a to b along the axis; edge: how much is taken off where its two flat sides end"""
    if not edge:
        return layers(look, axis, [(a, outline), (b, outline)])
    small, by = inset(outline, edge), edge
    while not same_sides(outline, small):  # a short side would turn around: less is taken off
        by *= 0.8
        small = inset(outline, by)
    return layers(look, axis, [(a, small), (a + edge, outline), (b - edge, outline), (b, small)])


def block(look, x, y, z, edge=8):
    """A block from corner to corner, x = (from, to) and so on, all its edges taken off (less of them where it is thin)"""
    edge = min(edge, 0.28 * min(b - a for a, b in (x, y, z)))
    return slab(look, "y", cut(rect(*x, *z), edge) if edge else rect(*x, *z), *y, edge)


def turned_on(look, axis, at, profile, sides=20, loop=False, start=0.5):
    """What a lathe makes: a profile [(how far along the axis, how far from it)...] around the axis through `at`. Smooth around,
    with an edge at each step of the profile. loop: the profile closes on itself, as a tyre's or a ring's."""
    k, i, j = AXES[axis]
    around = ring(1, sides, start=start)

    def put(h, r, q):
        p = [0, 0, 0]
        p[k], p[i], p[j] = h, r * q[0], r * q[1]
        return tuple(p)
    faces, ways = [], []
    steps = list(zip(profile, profile[1:] + profile[:1])) if loop else list(zip(profile, profile[1:]))
    turn = sum((b[0] - a[0]) * (a[1] + b[1]) for a, b in steps)
    side = 1 if turn > 0 else -1  # the profile's outer side
    for (h, r), (g, s) in steps:
        l = math.hypot(g - h, s - r)
        way = [put(-(s - r) / l * side, (g - h) / l * side, q) for q in around]
        for c in range(sides):
            d = (c + 1) % sides
            f = [put(h, r, around[c]), put(h, r, around[d]), put(g, s, around[d]), put(g, s, around[c])]
            w = [way[c], way[d], way[d], way[c]]
            keep = [n for n in range(4) if not (n == 1 and r < 1e-6 or n == 3 and s < 1e-6)]
            faces.append([f[n] for n in keep])
            ways.append([w[n] for n in keep])
    if not loop:
        for (h, r), flip in ((profile[0], True), (profile[-1], False)):
            if r > 1e-6:
                f = [put(h, r, q) for q in around]
                faces.append(f[::-1] if flip else f)
                ways.append(None)
    return closed(look, faces, ways).moved(*at)


def rod(look, a, b, r, sides=10, end=0):
    """A round bar from a to b; end: how much is taken off its two edges"""
    way, l = norm(sub(b, a)), math.dist(a, b)
    u = norm(cross(way, (0, 1, 0) if abs(way[1]) < 0.9 else (1, 0, 0)))
    v = cross(way, u)
    base = turned_on(look, "z", (0, 0, 0), [(0, r - end), (end, r), (l - end, r), (l, r - end)] if end else [(0, r), (l, r)], sides)
    turn = lambda p: tuple(p[0] * u[k] + p[1] * v[k] + p[2] * way[k] for k in range(3))
    return base.each(lambda p: tuple(q + o for q, o in zip(turn(p), a)), turn)


def along(outline, count, start=0.0):
    """Places at equal steps along an outline: [((u, v), the way along it in degrees, how far to the next)...]"""
    sides = list(zip(outline, outline[1:] + outline[:1]))
    whole = sum(math.dist(a, b) for a, b in sides)
    out = []
    for k in range(count):
        t = whole * ((k + start) / count % 1)
        for a, b in sides:
            l = math.dist(a, b)
            if t <= l:
                out.append(((a[0] + (b[0] - a[0]) * t / l, a[1] + (b[1] - a[1]) * t / l), math.degrees(math.atan2(b[1] - a[1], b[0] - a[0])), whole / count))
                break
            t -= l
    return out


# ---------------------------------------------------------------- to the game's file
LOOSE = 32  # the record's flag for faces in no order: the depth buffer sorts them


def in_mesh(piece, place):
    """The piece's faces [(corner, normal, way out for the ink)...], in the axes of the disc's mesh that it stands for. place: "at"
    where the mesh's middle lies in the model (x, y, z), "turn" how its axes lie there, a row for each of the mesh's (its first
    is up, its second ahead, its third to the left where the model says no other)."""
    rows, middle = place.get("turn", ((0, 1, 0), (0, 0, 1), (-1, 0, 0))), place["at"]
    turn = lambda v: [dot(r, v) for r in rows]
    key = lambda v: tuple(round(x, 1) for x in v)
    faces, meet = [], {}
    for corners, ways in piece.faces:
        p, m = [turn(sub(c, middle)) for c in corners], [turn(w) for w in ways]
        n = facing(p)
        if dot(n, [sum(w) for w in zip(*m)]) < 0:
            p, m, n = p[::-1], m[::-1], [-x for x in n]
        faces.append((p, m))
        for q in p:
            meet.setdefault(key(q), set()).add(tuple(round(x, 2) for x in n))
    out = {}  # a corner's way out is longer where it is sharp
    for k, around in meet.items():
        way = norm([sum(x) for x in zip(*around)])
        c = sum(dot(way, f) for f in around) / len(around)
        out[k] = [x * min(1.9, 1 / max(c, 0.3)) for x in way]
    return [[(v, w, out[key(v)]) for v, w in zip(p, m)] for p, m in faces]


def packed(pieces, place):
    """The drawing as runtime/hd_arms.cpp reads it (it says there what is what), and how many triangles it has"""
    small = lambda v, k, top: [max(-top, min(top, round(x * k))) for x in v]
    looks, points, faces, triangles = [], {}, b"", 0
    count = 0
    for piece in pieces:
        if piece.look not in looks:
            looks.append(piece.look)
        for face in in_mesh(piece, place):
            faces += struct.pack("<BB", looks.index(piece.look), len(face))
            for at, way, out in face:
                raw = struct.pack("<3h3b3b", *small(at, 16, 32767), *small(way, 127, 127), *small(out, 64, 127))
                faces += struct.pack("<H", points.setdefault(raw, len(points)))
            count += 1
            triangles += len(face) - 2
    assert len(looks) < 128 and len(points) < 65536 and count < 65536, "too much for one drawing"
    head = struct.pack("<IH4s4H", place["mesh"], 0, bytes(4), LOOSE, len(looks), len(points), 1)
    colours = b"".join(struct.pack("<5B", *l.rgb, round(l.low * 255), l.ink | l.paint << 3) for l in looks)
    return head + colours + b"".join(points) + struct.pack("<4f2h2H", 0, 0, 1, 0, -1, -1, count, 0) + faces, triangles
