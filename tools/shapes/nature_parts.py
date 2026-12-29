"""What grows: crowns and trunks, leaves and snow that lie on them. For trees, plants, rocks and mushrooms.

Most of them are round about an upright axis. Their side is a line [((height, how far from the axis), the way out there)...] from
below to above, as `side` makes it; what lies on them is placed on that line by how far along it is, 0 below to 1 above.
"""
import math
from collections import namedtuple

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


def button(look, at, line, turn, along, wide, tall, out, sides=10, low=0.0, more=()):
    """A thing like half a ball on a round thing: the heart of a flower. wide, tall: half its size; out: how far it stands out; low: how
    far below the skin its edge is; more: rows of the ball's other half, as angles below 0"""
    middle, up = in_world(at, turn, *spot_on(line, along))
    right = (-math.sin(turn), 0, math.cos(turn))
    ahead = cross(up, right)
    place = lambda u, v, w: tuple(middle[i] + right[i] * u + ahead[i] * v + up[i] * w for i in range(3))
    rows = []
    for bend in (*more, 0.0, 0.62, 1.15):
        c, s = math.cos(bend), math.sin(bend)
        row = []
        for k in range(sides):
            u, v = wide * c * math.cos(math.tau * k / sides), tall * c * math.sin(math.tau * k / sides)
            row.append((place(u, v, out * s - low), norm([right[i] * u / wide ** 2 + ahead[i] * v / tall ** 2 + up[i] * s / out for i in range(3)])))
        rows.append(row)
    return Piece(look, joined([*rows, [(place(0, 0, out - low), up)] * sides]))


def tile(look, at, line, turn, along, outline, out, low=0.0):
    """A thin thing that lies on a round thing, higher in its middle: a petal, a leaf. outline: [(to the right, up along the line)...]
    around its middle; out, low: how high its middle and its edge are over the skin"""
    middle, up = in_world(at, turn, *spot_on(line, along))
    right = (-math.sin(turn), 0, math.cos(turn))
    ahead = cross(up, right)
    if ahead[1] < 0:
        ahead = tuple(-a for a in ahead)
    place = lambda u, v, w: tuple(middle[i] + right[i] * u + ahead[i] * v + up[i] * w for i in range(3))
    rim = [(place(u, v, low), norm([up[i] + 0.5 * (right[i] * u + ahead[i] * v) / math.hypot(u, v) for i in range(3)])) for u, v in outline]
    return Piece(look, joined([rim, [(place(0, 0, out), up)] * len(rim)]))


def flower(size, petals, deep=0.3, steps=4, turn=0.0):
    """The outline of a flower; deep: how far in it goes between two petals"""
    count = petals * steps
    ring = [(size * (1 - deep * (1 - abs(math.sin(math.pi * k / steps)) ** 0.7)), math.tau * k / count + turn) for k in range(count)]
    return [(r * math.cos(a), r * math.sin(a)) for r, a in ring]


def painted(look, at, line, turn, along, outline, rings=3, lift=LIFT):
    """A flat shape painted on a round thing: it follows its skin. outline: [(to the right, up along the line)...] around its middle"""
    x, y = (sum(p[i] for p in outline) / len(outline) for i in (0, 1))
    rows = []
    for ring in range(rings, -1, -1):
        row = []
        for a, b in outline:
            u, v = x + (a - x) * ring / rings, y + (b - y) * ring / rings
            point, way = spot_on(line, along + v / length(line))
            row.append(in_world(at, turn + u / max(point[1], 1), point, way, lift))
        rows.append(row)
    return Piece(look, joined(rows))


def oval(wide, tall, count=12):
    """Its outline, half as wide and as tall as that"""
    return [(wide * math.cos(math.tau * k / count), tall * math.sin(math.tau * k / count)) for k in range(count)]


def length(line):
    return sum(math.dist(a[0], b[0]) for a, b in zip(line, line[1:]))


# ---------------------------------------------------------------- broad leaves
def broad_leaf(look, middle, line, half, turn, thick, columns=6, sag=0.0, lift=0.0, ends=(0, 1)):
    """A leaf that hangs down from the top of a palm. line: [(how far out, how high)...] of its middle from the top to its point;
    half(share): half its width there; sag: how far its sides hang below its middle, of its width; ends: from where to where along it"""
    lengths = places([(p, None) for p in line])

    def at(share, side):
        k = max(i for i in range(len(line) - 1) if lengths[i] <= share or not i)
        s = (share - lengths[k]) / (lengths[k + 1] - lengths[k])
        (a, b), (c, d) = line[k], line[k + 1]
        wide = half(share)
        out, across, high = a + (c - a) * s, side * wide, b + (d - b) * s - sag * wide * side * side
        co, si = math.cos(turn), math.sin(turn)
        return middle[0] + out * co - across * si, middle[1] + high, middle[2] + out * si + across * co

    def skin(share, side):
        """(corner, normal) on its upper face"""
        e = 0.03
        down = sub(at(min(share + e, 1), side), at(max(share - e, 0), side))
        if half(share) > 1:
            over = sub(at(share, min(side + e, 1)), at(share, max(side - e, -1)))
        else:
            over = (-math.sin(turn), 0, math.cos(turn))
        way = norm(cross(down, over))
        return at(share, side), way if way[1] > 0 or dot(way, (math.cos(turn), 0, math.sin(turn))) > 0 else tuple(-w for w in way)

    moved = lambda c, by: tuple(p + w * by for p, w in zip(*c))
    shares = [ends[0] + (ends[1] - ends[0]) * s for s in (0, 0.14, 0.3, 0.44, 0.58, 0.72, 0.86, 0.95, 1)]
    grid = [[skin(share, 2 * k / columns - 1) for k in range(columns + 1)] for share in shares]
    over = [[(moved(c, lift), c[1]) for c in row] for row in grid]
    if not thick:
        return Piece(look, joined(over, False))
    under = [[(moved(c, -thick), tuple(-w for w in c[1])) for c in row] for row in grid]
    rim = []
    for k, way in ((0, -1), (columns, 1)):
        side = (-math.sin(turn) * way, 0, math.cos(turn) * way)
        rim += joined([[(row[k][0], side) for row in over], [(row[k][0], side) for row in under]], False)
    return Piece(look, joined(over, False) + joined(under, False) + rim)


# ---------------------------------------------------------------- things that bend
def bough(look, stations, sides=12, end=0.6, bend=3):
    """A round limb through stations [(its middle, how thick)...], soft where it bends. end: how round its last end is, of its thickness"""
    rings = limb(stations, end, bend)
    rows = [[on_ring(ring, math.tau * j / sides) for j in range(sides)] for ring in rings]
    faces = joined(rows)
    faces.append(([p for p, _ in rows[0]], [tuple(-x for x in rings[0].ahead)] * sides))
    if not end:
        faces.append(([p for p, _ in rows[-1]], [rings[-1].ahead] * sides))
    return Piece(look, faces)


Ring = namedtuple("Ring", "middle r ahead u v slope")  # one of a limb's: its middle, how thick, the limb's way, two ways out, how fast it widens


def limb(stations, end, bend):
    """The rings of a bough"""
    line = smooth(stations, bend)
    last, before = line[-1], line[-2]
    way, r = norm(sub(last[0], before[0])), last[1]
    if end:                                      # a cap: three rings and its tip
        line = [s for s in line[:-1] if math.dist(s[0], last[0]) > r * end * 1.2] + [(tuple(last[0][i] + way[i] * r * end * (math.sin(a) - 1) for i in range(3)), r * math.cos(a)) for a in (0, 0.55, 1.05)] + [(last[0], 0.01)]
    rings, first = [], (0, 0, 1)
    for k, (middle, r) in enumerate(line):
        a, b = line[max(k - 1, 0)], line[min(k + 1, len(line) - 1)]
        ahead = norm(sub(b[0], a[0]))
        first = norm(sub(first, tuple(x * dot(first, ahead) for x in ahead)))
        rings.append(Ring(middle, r, ahead, first, cross(ahead, first), (b[1] - a[1]) / max(math.dist(a[0], b[0]), 1e-6)))
    return rings


def on_ring(ring, turn, lift=0):
    """A place of a limb's skin, as (corner, normal)"""
    c, s = math.cos(turn), math.sin(turn)
    out = tuple(ring.u[i] * c + ring.v[i] * s for i in range(3))
    normal = norm([out[i] - ring.ahead[i] * ring.slope for i in range(3)])
    return tuple(ring.middle[i] + out[i] * ring.r + normal[i] * lift for i in range(3)), normal


def hole(look, rings, turn, along, wide, tall, lift=LIFT, sides=12, steps=3):
    """An oval painted on a limb: it follows its skin. along: how far up the skin, 0 to 1; wide, tall: half its size"""
    skin = [math.hypot(math.dist(a.middle, b.middle), b.r - a.r) for a, b in zip(rings, rings[1:])]

    def at(up, across):
        left = max(0, min(up, sum(skin) - 1))
        for a, b, l in zip(rings, rings[1:], skin):
            if left <= l and l:
                mix = lambda p, q: p + (q - p) * left / l
                middle, ahead, u, v = (tuple(map(mix, p, q)) for p, q in ((a.middle, b.middle), (a.ahead, b.ahead), (a.u, b.u), (a.v, b.v)))
                ring = Ring(middle, mix(a.r, b.r), ahead, u, v, mix(a.slope, b.slope))
                return on_ring(ring, turn + across / max(ring.r, 1), lift)
            left -= l
        return on_ring(rings[-1], turn, lift)

    rows = [[at(along * sum(skin) + tall * k / steps * math.sin(math.tau * j / sides), wide * k / steps * math.cos(math.tau * j / sides)) for j in range(sides)] for k in range(steps, -1, -1)]
    return Piece(look, joined(rows))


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


# ---------------------------------------------------------------- stones
class Stone:
    """A block with a few flat sides and soft edges. sections: from below to above, [(height, x, z, half its width, half its depth)...];
    between two of them the sides are flat. slope: how the top falls, towards x and towards z. sharp: how hard the edges are"""

    def __init__(self, sections, sides=6, turn=0.0, slope=(0, 0), sharp=16):
        self.sharp = sharp
        low, high = sections[0], sections[-1]
        self.middle = tuple((low[k] + high[k]) / 2 for k in (1, 0, 2))
        self.floor = low[0]
        planes = [(norm((slope[0], 1, slope[1])), (high[1], high[0], high[2]))]
        for a, b in zip(sections, sections[1:]):
            for k in range(sides):
                c, s = math.cos(turn + math.tau * k / sides), math.sin(turn + math.tau * k / sides)
                out = [q[1] * c + q[2] * s + math.hypot(q[3] * c, q[4] * s) for q in (a, b)]
                way = norm(((b[0] - a[0]) * c, out[0] - out[1], (b[0] - a[0]) * s))
                planes.append((way, (out[0] * c, a[0], out[0] * s)))
        self.planes = [tuple(x / dot(n, sub(p, self.middle)) for x in n) for n, p in planes]

    def at(self, turn, up, lift=0):
        """The skin's (corner, normal) seen from the middle: `turn` around, `up` from straight below (-1) to straight above (1)"""
        c, s = math.cos(up * math.pi / 2), math.sin(up * math.pi / 2)
        way = (math.cos(turn) * c, s, math.sin(turn) * c)
        near = [max(1e-9, dot(way, n)) for n in self.planes]
        far = sum(x ** self.sharp for x in near) ** (-1 / self.sharp)
        most = max(near)
        normal = norm([sum((x / most) ** (self.sharp - 1) * n[i] / most for x, n in zip(near, self.planes)) for i in range(3)])
        return tuple(self.middle[i] + way[i] * far + normal[i] * lift for i in range(3)), normal

    def foot(self, turn):
        """How far up the skin comes out of the floor"""
        low, high = -0.99, 0.5
        for _ in range(24):
            half = (low + high) / 2
            low, high = (half, high) if self.at(turn, half)[0][1] < self.floor else (low, half)
        return high

    def skin(self, look, low=None, lift=0, columns=48, rows=16):
        """All of it, or what is above an edge: a function of the turn that says how far up"""
        turns = [math.tau * k / columns for k in range(columns)]
        lows = [(low or self.foot)(a) for a in turns]
        faces = joined([[self.at(a, l + (1 - l) * k / rows, lift) for a, l in zip(turns, lows)] for k in range(rows + 1)])
        if not low:
            faces.append(([self.at(a, l)[0] for a, l in zip(turns, lows)], [(0, -1, 0)] * columns))
        return Piece(look, faces)
