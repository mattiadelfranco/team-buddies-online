"""What grows: crowns and trunks, leaves and snow that lie on them. For trees, plants, rocks and mushrooms.

Most of them are round about an upright axis. Their side is a line [((height, how far from the axis), the way out there)...] from
below to above, as `side` makes it; what lies on them is placed on that line by how far along it is, 0 below to 1 above.
"""
import math

from shapes.solid import Piece, cross, dot, norm, rounded, sub

LIFT = 6  # how far what is painted on a thing lies off it


# ---------------------------------------------------------------- round things
def side(profile, r, steps=2):
    """The side of a round thing with soft corners"""
    return rounded([(profile[0][0], 0), *profile, (profile[-1][0], 0)] if profile[-1][1] else [(profile[0][0], 0), *profile], r, steps, ends=True)


def drape(profile, r, steps=2):
    """The same for a thing open below, as an umbrella: its line begins at its edge"""
    return rounded([*profile, (profile[-1][0], 0)], r, steps, ends=True)


def round_thing(look, at, line, sides=18):
    """The whole of it, closed"""
    return wrapped(look, at, line, lambda a: 0, lambda a: 1, 0, sides)


def spot_on(line, along):
    """The point and the way out there, so far along the line"""
    lengths = [math.dist(a[0], b[0]) for a, b in zip(line, line[1:])]
    left = max(0, min(1, along)) * sum(lengths)
    for (p, m), (q, w), l in zip(line, line[1:], lengths):
        if left <= l and l:
            s = left / l
            return tuple(a + (b - a) * s for a, b in zip(p, q)), norm((m[0] + (w[0] - m[0]) * s, m[1] + (w[1] - m[1]) * s, 0))[:2]
        left -= l
    return line[-1]


def at_height(line, height):
    """How far along the line the side is so high (the last place where it is)"""
    lengths = [math.dist(a[0], b[0]) for a, b in zip(line, line[1:])]
    walked, found = 0, 0
    for (p, _), (q, _), l in zip(line, line[1:], lengths):
        if min(p[0], q[0]) <= height <= max(p[0], q[0]) and p[0] != q[0]:
            found = walked + l * (height - p[0]) / (q[0] - p[0])
        walked += l
    return found / walked


def in_world(at, turn, point, way, lift=0):
    """A place of the line, `turn` around the axis, as (corner, normal)"""
    c, s = math.cos(turn), math.sin(turn)
    h, r = point[0] + way[0] * lift, point[1] + way[1] * lift
    return (at[0] + r * c, at[1] + h, at[2] + r * s), (way[1] * c, way[0], way[1] * s)


def joined(rows, closed=True):
    """The faces between rows of (corner, normal), each row going around"""
    faces, n = [], len(rows[0])
    for a, b in zip(rows, rows[1:]):
        for k in range(n if closed else n - 1):
            quad = [a[k], a[(k + 1) % n], b[(k + 1) % n], b[k]]
            corners = [c for i, c in enumerate(quad) if math.dist(c[0], quad[i - 1][0]) > 0.05]
            if len(corners) == 4 and abs(dot(norm(cross(sub(corners[1][0], corners[0][0]), sub(corners[2][0], corners[0][0]))), sub(corners[3][0], corners[0][0]))) > 0.2:
                parts = [corners[:3], [corners[0], *corners[2:]]]
            else:
                parts = [corners] if len(corners) > 2 else []
            faces += [([c[0] for c in p], [c[1] for c in p]) for p in parts]
    return faces


def places(line):
    """How far along the line each of its points is"""
    walked = [0]
    for a, b in zip(line, line[1:]):
        walked.append(walked[-1] + math.dist(a[0], b[0]))
    return [w / walked[-1] for w in walked]


def rows_of(at, line, low, high, lift, columns, steps):
    """Rows of (corner, normal) between two edges, each a function of the turn that says how far along the line it is. Where an
    edge goes up and down there are `steps` rows, between the two the line's own points."""
    turns = [math.tau * k / columns for k in range(columns)]
    lows, highs = [low(t) for t in turns], [high(t) for t in turns]
    calm = max(lows), min(highs)
    row = lambda alongs: [in_world(at, t, *spot_on(line, s), lift) for t, s in zip(turns, alongs)]
    between = lambda ends, others, share: [a + (b - a) * share for a, b in zip(ends, others)]
    if calm[0] >= calm[1]:                       # the edges come too near each other
        return [row(between(lows, highs, i / steps)) for i in range(steps + 1)]
    wavy = lambda edge: max(edge) - min(edge) > 1e-4
    below = [row(between(lows, [calm[0]] * columns, i / steps)) for i in range(steps if wavy(lows) else 1)]
    above = [row(between([calm[1]] * columns, highs, (i + 1) / steps)) for i in range(steps if wavy(highs) else 0)]
    middle = [calm[0]] * wavy(lows) + [s for s in places(line) if calm[0] < s < calm[1]] + [calm[1]]
    return below + [row([s] * columns) for s in middle] + above


def wrapped(look, at, line, low, high, lift=LIFT, columns=48, steps=4):
    """A skin on a round thing between two edges"""
    return Piece(look, joined(rows_of(at, line, low, high, lift, columns, steps)))


def bows(count, high, deep, sharp=1, turn=0.0):
    """An edge in bows that hang down: at `high` where two meet, `deep` lower in the middle of each. sharp: above 1 the bows are
    pointed, below 1 broad"""
    return lambda a: high - deep * abs(math.sin((a + turn) * count / 2)) ** sharp


def hat(look, at, line, edge, thick=16, columns=40, steps=4):
    """A shell like an umbrella, from its edge (a function of the turn: how far along the line) to the line's end above, closed below"""
    over, under = (rows_of(at, line, edge, lambda a: 1, lift, columns, steps) for lift in (0, -thick))
    under = [*under[:steps + 1], under[-1]]      # nobody looks up into it: flat from where its edge ends
    inside = [[(p, tuple(-x for x in n)) for p, n in row] for row in under]
    rim = [[(p, (0, -1, 0)) for p, _ in inside[0]], [(p, (0, -1, 0)) for p, _ in over[0]]]
    return Piece(look, joined(over) + joined(inside) + joined(rim))


def button(look, at, line, turn, along, wide, tall, out, sides=10, low=0.0):
    """A thing like half a ball on a round thing: a fruit, a petal. wide, tall: half its size; out: how far it stands out; low: how
    far below the skin its edge is"""
    middle, up = in_world(at, turn, *spot_on(line, along))
    right = (-math.sin(turn), 0, math.cos(turn))
    ahead = cross(up, right)
    place = lambda u, v, w: tuple(middle[i] + right[i] * u + ahead[i] * v + up[i] * w for i in range(3))
    rows = []
    for bend in (0.0, 0.62, 1.15):
        c, s = math.cos(bend), math.sin(bend)
        row = []
        for k in range(sides):
            u, v = wide * c * math.cos(math.tau * k / sides), tall * c * math.sin(math.tau * k / sides)
            row.append((place(u, v, out * s - low), norm([right[i] * u / wide ** 2 + ahead[i] * v / tall ** 2 + up[i] * s / out for i in range(3)])))
        rows.append(row)
    return Piece(look, joined([*rows, [(place(0, 0, out - low), up)] * sides]))


def spot(look, at, line, turn, along, wide, tall, sides=12, rings=3, lift=LIFT):
    """An oval that is painted on a round thing: it follows its skin"""
    rows = []
    for ring in range(rings, -1, -1):
        row = []
        for k in range(sides):
            u, v = (size * ring / rings * f(math.tau * k / sides) for size, f in ((wide, math.cos), (tall, math.sin)))
            point, way = spot_on(line, along + v / length(line))
            row.append(in_world(at, turn + u / max(point[1], 1), point, way, lift))
        rows.append(row)
    return Piece(look, joined(rows))


def length(line):
    return sum(math.dist(a[0], b[0]) for a, b in zip(line, line[1:]))


# ---------------------------------------------------------------- things that bend
def bough(look, stations, sides=12, end=0.6, bend=3):
    """A round limb through stations [(its middle, how thick)...], soft where it bends. end: how round its last end is, of its thickness"""
    line = smooth(stations, bend)
    last, before = line[-1], line[-2]
    way, r = norm(sub(last[0], before[0])), last[1]
    if end:                                      # a cap: three rings and its tip
        line = [s for s in line[:-1] if math.dist(s[0], last[0]) > r * end * 1.2] + [(tuple(last[0][i] + way[i] * r * end * (math.sin(a) - 1) for i in range(3)), r * math.cos(a)) for a in (0, 0.55, 1.05)] + [(last[0], 0.01)]
    rows, side_ = [], None
    for k, (p, r) in enumerate(line):
        ahead = norm(sub(line[min(k + 1, len(line) - 1)][0], line[max(k - 1, 0)][0]))
        first = side_ or (0, 0, 1)
        u = norm(sub(first, tuple(x * dot(first, ahead) for x in ahead)))
        v, side_ = cross(ahead, u), u
        a, b = line[max(k - 1, 0)], line[min(k + 1, len(line) - 1)]
        slope = (b[1] - a[1]) / max(math.dist(a[0], b[0]), 1e-6)
        row = []
        for j in range(sides):
            c, s = math.cos(math.tau * j / sides), math.sin(math.tau * j / sides)
            out = tuple(u[i] * c + v[i] * s for i in range(3))
            row.append((tuple(p[i] + out[i] * r for i in range(3)), norm([out[i] - ahead[i] * slope for i in range(3)])))
        rows.append(row)
    faces = joined(rows)
    down = tuple(-x for x in norm(sub(line[1][0], line[0][0])))
    faces.append(([p for p, _ in rows[0]], [down] * sides))
    if not end:
        faces.append(([p for p, _ in rows[-1]], [way] * sides))
    return Piece(look, faces)


def smooth(stations, bend):
    """The stations with `bend` more between two of them, on a curve through all"""
    if len(stations) < 3 or not bend:
        return list(stations)
    flat = [(*p, r) for p, r in stations]
    out = []
    for k in range(len(flat) - 1):
        a, b, c, d = flat[max(k - 1, 0)], flat[k], flat[k + 1], flat[min(k + 2, len(flat) - 1)]
        for step in range(bend + 1):
            t = step / (bend + 1)
            q = [0.5 * (2 * b[i] + (c[i] - a[i]) * t + (2 * a[i] - 5 * b[i] + 4 * c[i] - d[i]) * t * t + (3 * b[i] - a[i] - 3 * c[i] + d[i]) * t ** 3) for i in range(4)]
            out.append((tuple(q[:3]), q[3]))
    return out + [stations[-1]]


def on_the_way(way, share):
    """The place on a limb's way so far up, and how thick it is there"""
    line = smooth(way, 9)
    height = way[0][0][1] + share * (way[-1][0][1] - way[0][0][1])
    for (p, r), (q, s) in zip(line, line[1:]):
        if p[1] <= height <= q[1]:
            t = (height - p[1]) / (q[1] - p[1])
            return tuple(a + (b - a) * t for a, b in zip(p, q)), r + (s - r) * t
    return line[-1]


def sized(pieces, by):
    """The same, larger or smaller"""
    return [p.each(lambda q: tuple(x * by for x in q), lambda n: n) for p in pieces]
