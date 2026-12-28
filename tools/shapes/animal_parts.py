"""What the animals are built of: a smooth body led through a few sections, and flat pictures (eyes, a mouth, a mark) laid on it.

Everything a body wears is an outline seen from one side of it, and lies on the body as a thin sheet over it, so it follows the
body's roundness and never floats.
"""
import math

from hd_arms import cross, dot, norm, sub
from shapes.solid import Piece, convex_parts, facing

SHEET = 2.0  # how far one sheet lies over the one below it

# From where an outline is drawn: which two axes it is drawn in, and the way to who looks
FRONT, RIGHT, LEFT, TOP, BACK, BELOW = (0, 1, (0, 0, 1)), (2, 1, (1, 0, 0)), (2, 1, (-1, 0, 0)), (0, 2, (0, 1, 0)), (0, 1, (0, 0, -1)), (0, 2, (0, -1, 0))


def smooth(points, closed=False, steps=6):
    """A soft line through points of any number of values"""
    n = len(points)
    at = (lambda i: points[i % n]) if closed else (lambda i: points[max(0, min(n - 1, i))])
    out = []
    for i in range(n if closed else n - 1):
        a, b, c, d = (at(i + k) for k in (-1, 0, 1, 2))
        for s in range(steps):
            t = s / steps
            out.append(tuple(0.5 * (2 * q + (r - p) * t + (2 * p - 5 * q + 4 * r - s_) * t * t + (3 * q - p - 3 * r + s_) * t ** 3) for p, q, r, s_ in zip(a, b, c, d)))
    return out if closed else out + [tuple(points[-1])]


def oval(x, y, rx, ry, sides=20):
    return [(x + rx * math.cos(math.tau * k / sides), y + ry * math.sin(math.tau * k / sides)) for k in range(sides)]


def stroke(line, width):
    """A line as wide as `width` with round ends, as an outline"""
    half, left, right = width / 2, [], []
    for k, p in enumerate(line):
        a, b = line[max(k - 1, 0)], line[min(k + 1, len(line) - 1)]
        l = math.dist(a, b)
        n = (-(b[1] - a[1]) / l * half, (b[0] - a[0]) / l * half)
        left.append((p[0] + n[0], p[1] + n[1]))
        right.append((p[0] - n[0], p[1] - n[1]))

    def end(tip, first):
        t = math.atan2(first[1] - tip[1], first[0] - tip[0])
        return [(tip[0] + half * math.cos(t - math.pi * k / 5), tip[1] + half * math.sin(t - math.pi * k / 5)) for k in range(1, 5)]
    return left + end(line[-1], left[-1]) + right[::-1] + end(line[0], right[0])


class Body:
    """A closed smooth shape along the z axis. sections: [(z, the middle's height, half its width, half its height)...] from the back
    to the front; it closes round before the first and after the last. square: 2 is an oval, more has flatter sides."""

    def __init__(self, look, sections, square=2.4, steps=5, sides=32, tips=(0.5, 0.5)):
        self.look = look
        (z0, y0, w0, h0), (z1, y1, w1, h1) = sections[0], sections[-1]
        back, front = min(w0, h0) * tips[0], min(w1, h1) * tips[1]
        cap = [math.pi / 2 * k / 5 for k in range(1, 6)]
        rows = [(z0 - back * math.sin(t), y0, w0 * math.cos(t), h0 * math.cos(t)) for t in reversed(cap)]
        rows += smooth(sections, steps=steps)
        rows += [(z1 + front * math.sin(t), y1, w1 * math.cos(t), h1 * math.cos(t)) for t in cap]
        bent = lambda v: math.copysign(abs(v) ** (2 / square), v)
        ring = [(bent(math.cos(math.tau * k / sides)), bent(math.sin(math.tau * k / sides))) for k in range(sides)]
        grid = [[(w * c, y + h * s, z) for c, s in ring] for z, y, w, h in rows]
        self.triangles = self._closed(grid)

    @staticmethod
    def _closed(grid):
        """[(three corners, the way out at each)...] of rings of points; a corner's way out is the mean of its faces'"""
        key = lambda p: tuple(round(v, 2) for v in p)
        faces, ways = [], {}
        for a, b in zip(grid, grid[1:]):
            for k in range(len(a)):
                m = (k + 1) % len(a)
                for t in ((a[k], a[m], b[m]), (a[k], b[m], b[k])):
                    n = cross(sub(t[1], t[0]), sub(t[2], t[0]))
                    if dot(n, n) < 1e-3:
                        continue
                    faces.append(t)
                    for p in t:
                        had = ways.setdefault(key(p), [0, 0, 0])
                        for i in range(3):
                            had[i] += n[i]
        return [(t, [norm(ways[key(p)]) for p in t]) for t in faces]

    def skin(self):
        return Piece(self.look, [(list(t), n) for t, n in self.triangles])

    def sheet(self, look, outline, side, layer=1):
        """An outline drawn from one side, laid on the body. layer: a higher one lies over a lower one"""
        u, v, way = side
        parts = [[outline[k] for k in part] for part in convex_parts(outline)]
        faces = []
        for corners, ways in self.triangles:
            if dot(facing(corners), way) < 0.03:
                continue
            flat = [(c[u], c[v]) for c in corners]
            for part in parts:
                cut = clipped(flat, part)
                if len(cut) < 3:
                    continue
                shares = [share_of(p, flat) for p in cut]
                mixed = lambda of, s: tuple(sum(s[k] * of[k][i] for k in range(3)) for i in range(3))
                out = [norm(mixed(ways, s)) for s in shares]
                faces.append(([tuple(p + n * SHEET * layer for p, n in zip(mixed(corners, s), o)) for s, o in zip(shares, out)], out))
        assert faces, "an outline beside the body"
        return Piece(look._replace(ink=False), faces)


def clipped(shape, by):
    """What of a convex shape lies in another"""
    turn = lambda a, b, p: (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0])
    around = sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(by, by[1:] + by[:1]))
    for a, b in zip(by, by[1:] + by[:1]):
        if around < 0:
            a, b = b, a
        kept = []
        for p, q in zip(shape, shape[1:] + shape[:1]):
            s, t = turn(a, b, p), turn(a, b, q)
            if s >= 0:
                kept.append(p)
            if s * t < 0:
                kept.append(tuple(x + (y - x) * s / (s - t) for x, y in zip(p, q)))
        shape = kept
        if len(shape) < 3:
            return []
    out = [p for k, p in enumerate(shape) if math.dist(p, shape[k - 1]) > 0.05]
    return out if len(out) > 2 else []


def share_of(p, t):
    """How much of each of a triangle's corners a point in it has"""
    (ax, ay), (bx, by), (cx, cy) = t
    whole = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay)
    b = ((p[0] - ax) * (cy - ay) - (cx - ax) * (p[1] - ay)) / whole
    c = ((bx - ax) * (p[1] - ay) - (p[0] - ax) * (by - ay)) / whole
    return 1 - b - c, b, c
