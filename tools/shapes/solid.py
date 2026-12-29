"""Pieces that the port's own models are built of: blocks with round edges, round things, bars.

A model is a list of pieces and lies as it stands in the world: x to its right, y up, z ahead, the ground at y = 0, 512 to a tile.
A piece is one closed shape in one colour (a Look); it gets its own ink around it. Its faces are flat and convex, and `packed`
makes of them the drawing that game/hd/models/hd_arms.cpp reads.
"""
import math, struct
from collections import namedtuple

from hd_arms import cross, dot, norm, sub

# rgb: its colour in the light; low: how much of it is left where it is turned away, 0..1; ink: has it a black line around it;
# paint: which colour of a vehicle it is, for one that is painted anew (0: none, 1: its hull, 2: the hull's darker one, 3: the panels);
# team: a team's own colour takes its place on a thing that belongs to one, or a darker one where it is 2
Look = namedtuple("Look", "rgb low ink paint team", defaults=(0, False))
AXES = {"x": (0, 2, 1), "y": (1, 0, 2), "z": (2, 0, 1)}  # an axis, and the two that an outline across it is drawn in


def facing(points):
    """The way a flat face looks from which its corners go around to the left"""
    n = [0, 0, 0]
    for a, b in zip(points[1:], points[2:]):
        n = [x + y for x, y in zip(n, cross(sub(a, points[0]), sub(b, points[0])))]
    return norm(n)


class Piece:
    """faces: [(corners, the way out at each)...]"""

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


class Row:
    """One piece many times over, one after the other on a way that closes, and all of them go along it: the pads of a track.

    steps: for each of the steps that take one to where the next stood, the places [where a point of the piece goes...]; length: how
    far that is"""

    def __init__(self, piece, steps, length):
        self.piece, self.steps, self.length = piece, steps, length

    def mirrored(self):
        flip = lambda p: (-p[0], p[1], p[2])
        return Row(self.piece.mirrored(), [[lambda p, put=put: flip(put(flip(p))) for put in step] for step in self.steps], self.length)


def both(*pieces):
    """The pieces and the same on the other side"""
    return [q for p in pieces for q in (p, p.mirrored())]


# ---------------------------------------------------------------- outlines: [(u, v)...] around
def area(outline):
    return sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(outline, outline[1:] + outline[:1])) / 2


def rect(u0, u1, v0, v1):
    return [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]


def rounded(outline, r, steps=4, ends=False):
    """The outline with round corners: [(point, the way out there)...]. A straight side keeps one way along all of it.
    ends: the line does not close, its two ends stay where they are."""
    way, n = 1 if area(outline) > 0 else -1, len(outline)
    sides = []                                   # from each corner to the next: its way out, how long it is
    for a, b in zip(outline, outline[1:] + outline[:1]):
        l = math.dist(a, b)
        sides.append((((b[1] - a[1]) / l * way, (a[0] - b[0]) / l * way), l))
    out = []
    for i, p in enumerate(outline):
        (m, before), (k, after) = sides[i - 1], sides[i]
        if ends and i in (0, n - 1):
            out.append((p, k if i == 0 else m))
            continue
        turn = math.atan2(m[0] * k[1] - m[1] * k[0], m[0] * k[0] + m[1] * k[1])
        if abs(turn) < 0.02:
            out.append((p, k))
            continue
        most = min(before * (1 if ends and i == 1 else 0.5), after * (1 if ends and i == n - 2 else 0.5))
        radius = min(r, most / math.tan(abs(turn) / 2)) * (1 if turn * way > 0 else -1)
        far = radius / math.cos(turn / 2)        # from the corner to the middle of its arc
        half = math.atan2(m[1], m[0]) + turn / 2
        middle = (p[0] - far * math.cos(half), p[1] - far * math.sin(half))
        for step in range(steps + 1):
            a = half + turn * (step / steps - 0.5)
            w = (math.cos(a), math.sin(a))
            out.append(((middle[0] + radius * w[0], middle[1] + radius * w[1]), w))
    return out


def folds(line, by):
    """Would a rounded outline cross itself where it is moved in by so much?"""
    moved = [(p[0] - w[0] * by, p[1] - w[1] * by) for p, w in line]
    return any((line[k][0][0] - line[k - 1][0][0]) * (moved[k][0] - moved[k - 1][0]) + (line[k][0][1] - line[k - 1][0][1]) * (moved[k][1] - moved[k - 1][1]) < -1e-6 for k in range(len(line)))


def convex_parts(outline):
    """The numbers of an outline's corners, as one face where it is convex, else as triangles (its ears, one by one)"""
    way = 1 if area(outline) > 0 else -1
    turn = lambda a, b, c: way * ((outline[b][0] - outline[a][0]) * (outline[c][1] - outline[a][1]) - (outline[b][1] - outline[a][1]) * (outline[c][0] - outline[a][0]))
    left = [k for k in range(len(outline)) if math.dist(outline[k], outline[k - 1]) > 1e-4]
    if len(left) < 3:
        return []
    if all(turn(left[i - 2], left[i - 1], left[i]) > -1e-6 for i in range(len(left))):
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
def around(look, axis, outline, section, loop=False, grow=False):
    """The one way pieces are made: a section, led around an outline that lies across the axis. Both as `rounded` gives them; the
    section's points are (how far along the axis, how far out from the outline). loop: the section closes on itself, as a ring's;
    else the two openings that are left get a flat face. grow: the section's points are (how far along, how many times the outline's
    size), which keeps the corners of a small end like those of a large one."""
    k, i, j = AXES[axis]

    def put(h, q):
        p = [0, 0, 0]
        p[k], p[i], p[j] = h, *q
        return tuple(p)
    lie = (lambda p, w, r: (p[0] * r, p[1] * r)) if grow else (lambda p, w, r: (p[0] + w[0] * r, p[1] + w[1] * r))
    rows = [[(put(h, lie(p, w, r)), put(t[0], (w[0] * t[1], w[1] * t[1]))) for p, w in outline] for (h, r), t in section]
    faces, n = [], len(outline)

    def face(corners):
        kept = [c for at, c in enumerate(corners) if math.dist(c[0], corners[at - 1][0]) > 1e-4]
        if len(kept) > 2:
            flat = facing([c[0] for c in kept])
            whole = len(kept) == 3 or abs(dot(flat, sub(kept[3][0], kept[0][0]))) < 0.2
            for part in ([kept] if whole else [kept[:3], [kept[0], *kept[2:]]]):  # a quad that is not flat: two triangles
                faces.append(([c[0] for c in part], [c[1] for c in part]))
    for a, b in list(zip(rows, rows[1:])) + ([(rows[-1], rows[0])] if loop else []):
        for c in range(n):
            face([a[c], a[(c + 1) % n], b[(c + 1) % n], b[c]])
    if not loop:
        for row, up in ((rows[0], -1), (rows[-1], 1)):
            corners = [(p[i], p[j]) for p, _ in row]
            if max(math.dist(corners[0], c) for c in corners) > 1e-4:
                sign = up if section[-1][0][0] > section[0][0][0] else -up
                faces.extend(([row[c][0] for c in part], [put(sign, (0, 0))] * len(part)) for part in convex_parts(corners))
    return Piece(look, faces)


def lofted(look, axis, stations, r, end=8):
    """What changes its shape along the axis, as a fuselage or a wing: stations [(how far along, outline)...], all with as many corners.
    r: how round the edges along it are; end: those of its two ends"""
    k, i, j = AXES[axis]
    lines = [(h, rounded(outline, r, 3)) for h, outline in sorted(stations)]
    n = len(lines[0][1])
    assert all(len(line) == n for _, line in lines), "a corner is lost on the way"

    def smaller(line, by):
        middle = [sum(p[c] for p, _ in line) / n for c in (0, 1)]
        size = max(0.1, 1 - by / max(math.dist(p, middle) for p, _ in line))
        return [(tuple(m + (q - m) * size for q, m in zip(p, middle)), w) for p, w in line]
    (low, first), (high, last) = lines[0], lines[-1]             # at each end the edge: how far along, the line, how much it looks that way
    rows = [(low, smaller(first, end), -1), (low + end * 0.3, smaller(first, end * 0.3), -0.7), (low + end, first, 0), *((h, line, 0) for h, line in lines[1:-1]),
            (high - end, last, 0), (high - end * 0.3, smaller(last, end * 0.3), 0.7), (high, smaller(last, end), 1)]

    def put(h, q):
        p = [0, 0, 0]
        p[k], p[i], p[j] = h, *q
        return tuple(p)

    def way_out(at, c):
        (_, line, ahead), before, after = rows[at], rows[max(at - 1, 0)], rows[min(at + 1, len(rows) - 1)]
        w = line[c][1]
        if not ahead:                                            # it leans as the sides grow or shrink there
            ahead = -dot(sub(after[1][c][0], before[1][c][0]), w) / (after[0] - before[0])
            return norm(put(ahead, w))
        return norm(put(ahead, [v * (1 - abs(ahead)) for v in w]))
    corner = lambda at, c: (put(rows[at][0], rows[at][1][c % n][0]), way_out(at, c % n))
    faces = []
    for at in range(len(rows) - 1):
        for c in range(n):
            a, b, d, e = corner(at, c), corner(at, c + 1), corner(at + 1, c + 1), corner(at + 1, c)
            faces += [([p for p, _ in three], [w for _, w in three]) for three in ((a, b, d), (a, d, e)) if min(math.dist(three[m][0], three[m - 1][0]) for m in range(3)) > 1e-3]
    for (h, line, _), up in ((rows[0], -1), (rows[-1], 1)):
        faces.extend(([put(h, line[c][0]) for c in some], [put(up, (0, 0))] * len(some)) for some in convex_parts([p for p, _ in line]))
    return Piece(look, faces)


def slab(look, axis, outline, a, b, r=0, corner=None, steps=4):
    """An outline made thick, from a to b along the axis. r: how round its edges are; corner: how round the outline's corners"""
    corner = r if corner is None else corner
    if not corner:
        return around(look, axis, rounded(outline, 1e-3, 1), [((a, 0), (0, 1)), ((b, 0), (0, 1))])
    line = rounded(outline, corner, steps)
    r = min(r, corner, abs(b - a) / 2)
    while r > 0.1 and folds(line, r):            # a short side of the outline leaves less room
        r *= 0.8
    return around(look, axis, line, rounded([(a, -r), (a, 0), (b, 0), (b, -r)], r, steps, ends=True) if r else [((a, 0), (0, 1)), ((b, 0), (0, 1))])


def block(look, x, y, z, r=8, axis="y"):
    """A block from corner to corner, x = (from, to) and so on, its edges round (less so where it is thin)"""
    sides = dict(x=x, y=y, z=z)
    k = "xyz".index(axis)
    u, v = ("xyz"[n] for n in AXES[axis][1:])
    return slab(look, axis, rect(*sides[u], *sides[v]), *sides["xyz"[k]], min(r, 0.45 * min(b - a for a, b in (x, y, z))))


def turned_on(look, axis, at, profile, r=0, sides=24, loop=False, steps=3):
    """What a lathe makes: a profile [(how far along the axis, how far from it)...] around the axis through `at`, its corners
    rounded by r. loop: the profile closes on itself, as a ring's; else it is closed towards the axis."""
    if not loop:
        profile = [(profile[0][0], 0), *profile, (profile[-1][0], 0)]
    circle = [((0, 0), (math.cos(math.tau * (k + 0.5) / sides), math.sin(math.tau * (k + 0.5) / sides))) for k in range(sides)]
    line = rounded(profile, r, steps, ends=not loop) if r else hard(profile, loop)
    return around(look, axis, circle, line, loop).moved(*at)


def many_sided(look, axis, sides, profile, r, corner=0.3, first=0, loop=False):
    """As turned_on, around the axis through the model's middle, with so many flat sides. The profile gives how far a corner is from the
    axis; corner: how round they are, of that; first: where the first lies, in degrees from the outline's second axis"""
    turns = [math.radians(first) + math.tau * k / sides for k in range(sides)]
    if not loop:
        profile = [*profile, (profile[-1][0], profile[-1][1] - r * 1.2)]
    return around(look, axis, rounded([(math.sin(t), math.cos(t)) for t in turns], corner), rounded(profile, r, 3, ends=not loop), loop, True)


def hard(profile, loop):
    """A profile with sharp corners: each is there twice, with the way out of either side"""
    way = 1 if area(profile) > 0 else -1
    out = []
    for a, b in list(zip(profile, profile[1:])) + ([(profile[-1], profile[0])] if loop else []):
        l = math.dist(a, b)
        w = ((b[1] - a[1]) / l * way, (a[0] - b[0]) / l * way)
        out += [(a, w), (b, w)]
    return out


def rod(look, a, b, r, end=3, sides=14):
    """A round bar from a to b; end: how round its two edges are"""
    way, l = norm(sub(b, a)), math.dist(a, b)
    u = norm(cross(way, (0, 1, 0) if abs(way[1]) < 0.9 else (1, 0, 0)))
    v = cross(way, u)
    turn = lambda p: tuple(p[0] * u[k] + p[1] * v[k] + p[2] * way[k] for k in range(3))
    return turned_on(look, "z", (0, 0, 0), [(0, r), (l, r)], end, sides).each(lambda p: tuple(q + o for q, o in zip(turn(p), a)), turn)


def along(line, count, back=0):
    """Places at equal steps along a rounded outline: [(point, the way out there, how far to the next)...]. back: how much of a step
    before the usual ones"""
    sides = list(zip(line, line[1:] + line[:1]))
    whole = sum(math.dist(a[0], b[0]) for a, b in sides)
    out = []
    for k in range(count):
        t = whole * ((k + 0.5 - back) % count) / count
        for (p, m), (q, w) in sides:
            l = math.dist(p, q)
            if t <= l and l:
                s = t / l
                out.append(((p[0] + (q[0] - p[0]) * s, p[1] + (q[1] - p[1]) * s), norm((m[0] + (w[0] - m[0]) * s, m[1] + (w[1] - m[1]) * s)), whole / count))
                break
            t -= l
    return out


# ---------------------------------------------------------------- to the game's file
MIDDLE = (0, 0, 0)
TURN_AT_REST = ((0, 1, 0), (0, 0, 1), (-1, 0, 0))  # how the disc's meshes lie, most of them


def part(mesh, at, pieces, **place):
    """A part of a model: the hash of the disc's mesh that it stands for, where that mesh's middle lies in the model, its pieces.
    `turn`, where it is given: how the mesh's axes lie in the model (in_mesh). `only`: of two models with the same mesh the one meant,
    as (the first four letters of its name in the game, how far before the mesh the loaded model keeps them)."""
    return {"mesh": mesh, "at": at, **place}, pieces


LOOSE = 32  # the record's flag for faces in no order: the depth buffer sorts them
ROW = 64    # and for a Row: the last of its faces are those of the piece, and its places follow


def in_mesh(piece, place):
    """The piece's faces [(corner, normal, way out for the ink)...], in the axes of the disc's mesh that it stands for. place: "at"
    where the mesh's middle lies in the model (x, y, z), "turn" how its axes lie there, a row for each of the mesh's (its first
    is up, its second ahead, its third to the left where the model says no other)."""
    rows, middle = place.get("turn", TURN_AT_REST), place["at"]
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


def row_places(row, faces, place):
    """How a Row ends its record: how many faces it has, how often it is there, in how many steps, the length; then for each time in
    each step a matrix in the mesh's axes and where its middle goes"""
    rows, middle = place.get("turn", TURN_AT_REST), place["at"]
    to_mesh = lambda v: [dot(r, v) for r in rows]
    out = struct.pack("<3Hf", faces, len(row.steps[0]), len(row.steps), row.length)
    for step in row.steps:
        for put in step:
            zero = put(middle)
            ways = [to_mesh(sub(put(tuple(m + r for m, r in zip(middle, axis))), zero)) for axis in rows]
            turn = [round(ways[c][r] * 32767) for r in range(3) for c in range(3)]
            out += struct.pack("<9h3h", *(max(-32767, min(32767, t)) for t in turn), *(round(v * 16) for v in to_mesh(sub(zero, middle))))
    return out


def packed(pieces, place):
    """The drawing as game/hd/models/hd_arms.cpp reads it (it says there what is what), and how many triangles it has"""
    small = lambda v, k, top: [max(-top, min(top, round(x * k))) for x in v]
    looks, points, faces, triangles = [], {}, b"", 0
    count, rows = 0, [p for p in pieces if isinstance(p, Row)]
    assert len(rows) < 2, "one row to a part"
    for piece in [p for p in pieces if p not in rows] + [r.piece for r in rows]:
        if piece.look not in looks:
            looks.append(piece.look)
        for face in in_mesh(piece, place):
            faces += struct.pack("<BB", looks.index(piece.look), len(face))
            for at, way, out in face:
                raw = struct.pack("<3h3b3b", *small(at, 16, 32767), *small(way, 127, 127), *small(out, 64, 127))
                faces += struct.pack("<H", points.setdefault(raw, len(points)))
            count += 1
            triangles += len(face) - 2
    name, before = place.get("only", ("", 0))
    assert len(looks) < 128 and len(points) < 65536 and count < 65536, "too much for one drawing"
    ends = b"".join(row_places(r, sum(1 for _ in r.piece.faces), place) for r in rows)
    head = struct.pack("<IH4s4H", place["mesh"], before + 2 if name else 0, name.encode(), LOOSE | (ROW if rows else 0), len(looks), len(points), 1)
    colours = b"".join(struct.pack("<5B", *l.rgb, round(l.low * 255), l.ink | l.team << 1 | l.paint << 3) for l in looks)
    return head + colours + b"".join(points) + struct.pack("<4f2h2H", 0, 0, 1, 0, -1, -1, count, 0) + faces + ends, triangles
