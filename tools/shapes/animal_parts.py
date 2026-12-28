"""What the animals are built of: a barrel for the body, tapering tubes for ears, horns and tails, feet, and what is painted on them.

All four-legged animals of the game are one barrel with a face. The face is drawn flat, as on paper, and wrapped around the front
of the barrel. On that paper the barrel is 100 high and its face goes from -50 to 50, whatever the animal's size; farther out lie its
flanks (about 79 is right at the side).
"""
import math

from hd_arms import cross, dot, norm, sub
from shapes.palette import DARK, WHITE, flat
from shapes.solid import MIDDLE, Piece, convex_parts, part, rod, slab

SHEET = 1.6  # how far one painted sheet lies over the one below it


# ---------------------------------------------------------------- lines on paper
def smooth(points, closed=False, steps=6):
    """A soft line through points of any number of values"""
    n = len(points)
    at = (lambda i: points[i % n]) if closed else (lambda i: points[max(0, min(n - 1, i))])
    out = []
    for i in range(n if closed else n - 1):
        around = [at(i + k) for k in (-1, 0, 1, 2)]
        for s in range(steps):
            t = s / steps
            out.append(tuple(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3) for a, b, c, d in zip(*around)))
    return out if closed else out + [tuple(points[-1])]


def oval(x, y, rx, ry, sides=20):
    return [(x + rx * math.cos(math.tau * k / sides), y + ry * math.sin(math.tau * k / sides)) for k in range(sides)]


def across(outline):
    """The same on the other side of the face"""
    return [(-x, y) for x, y in outline]


def quads(line, width):
    """A line of that width as a row of four-sided outlines, which bend with it"""
    ways = []
    for k in range(len(line)):
        a, b = line[max(k - 1, 0)], line[min(k + 1, len(line) - 1)]
        l = math.dist(a, b)
        ways.append((-(b[1] - a[1]) / l * width / 2, (b[0] - a[0]) / l * width / 2))
    left = [(p[0] + w[0], p[1] + w[1]) for p, w in zip(line, ways)]
    right = [(p[0] - w[0], p[1] - w[1]) for p, w in zip(line, ways)]
    return [[left[k], left[k + 1], right[k + 1], right[k]] for k in range(len(line) - 1)]


def clipped(shape, by):
    """What of a convex shape lies in another"""
    side = lambda a, b, p: (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0])
    if sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(by, by[1:] + by[:1])) < 0:
        by = by[::-1]
    for a, b in zip(by, by[1:] + by[:1]):
        kept = []
        for p, q in zip(shape, shape[1:] + shape[:1]):
            s, t = side(a, b, p), side(a, b, q)
            if s >= 0:
                kept.append(p)
            if s * t < 0:
                kept.append(tuple(x + (y - x) * s / (s - t) for x, y in zip(p, q)))
        shape = kept
        if len(shape) < 3:
            return []
    out = [p for k, p in enumerate(shape) if math.dist(p, shape[k - 1]) > 0.02]
    return out if len(out) > 2 else []


def holds(outline, triangle):
    """Does all of a triangle lie in an outline? No side of the outline may run through it"""
    x, y = (sum(p[k] for p in triangle) / 3 for k in (0, 1))
    within = False
    for a, b in zip(outline, outline[1:] + outline[:1]):
        if (a[1] > y) != (b[1] > y) and x < a[0] + (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]):
            within = not within
        if min(a[0], b[0]) <= max(p[0] for p in triangle) and max(a[0], b[0]) >= min(p[0] for p in triangle) and \
           min(a[1], b[1]) <= max(p[1] for p in triangle) and max(a[1], b[1]) >= min(p[1] for p in triangle):
            return False
    return within


def shares(p, triangle):
    """How much of each of a triangle's corners a point in it has"""
    (ax, ay), (bx, by), (cx, cy) = triangle
    whole = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay)
    b = ((p[0] - ax) * (cy - ay) - (cx - ax) * (p[1] - ay)) / whole
    c = ((bx - ax) * (p[1] - ay) - (p[0] - ax) * (by - ay)) / whole
    return 1 - b - c, b, c


# ---------------------------------------------------------------- smooth shapes
def skin(rings):
    """[(three corners, the way out at each)...] of a shape given as rings of points, its first and last ring a point or nearly"""
    key = lambda p: tuple(round(v, 2) for v in p)
    corners, ways = [], {}
    for a, b in zip(rings, rings[1:]):
        for k in range(len(a)):
            m = (k + 1) % len(a)
            for t in ((a[k], a[m], b[m]), (a[k], b[m], b[k])):
                n = cross(sub(t[1], t[0]), sub(t[2], t[0]))
                if dot(n, n) < 1e-3:
                    continue
                corners.append(t)
                for p in t:
                    ways[key(p)] = [x + y for x, y in zip(ways.get(key(p), (0, 0, 0)), n)]
    middle = [sum(p[k] for r in rings for p in r) / sum(map(len, rings)) for k in range(3)]
    sign = 1 if sum(dot(ways[key(p)], sub(p, middle)) for t in corners for p in t) > 0 else -1
    return [(t, [norm([sign * v for v in ways[key(p)]]) for p in t]) for t in corners]


def piece(look, triangles):
    return Piece(look, [(list(t), n) for t, n in triangles])


def tube(look, line, side=(1, 0, 0), sides=14, steps=4):
    """A tube with round ends. line: [(x, y, z, half its width towards `side`, half its thickness across that)...]"""
    line = smooth(line, steps=steps)
    ahead = [norm(sub(line[min(k + 1, len(line) - 1)][:3], line[max(k - 1, 0)][:3])) for k in range(len(line))]
    rows = [(p[:3], p[3], p[4], w) for p, w in zip(line, ahead)]
    for at, sign in ((0, -1), (-1, 1)):                       # its two ends
        middle, a, b, w = rows[at]
        cap = [(tuple(m + sign * min(a, b) * math.sin(t) * v for m, v in zip(middle, w)), a * math.cos(t), b * math.cos(t), w)
               for t in (math.pi / 6, math.pi / 3, math.pi / 2)]
        rows = cap[::-1] + rows if at == 0 else rows + cap
    rings = []
    for middle, a, b, w in rows:
        across_ = norm(cross(w, side))
        u = cross(across_, w)
        rings.append([tuple(m + a * math.cos(q) * x + b * math.sin(q) * y for m, x, y in zip(middle, u, across_)) for q in (math.tau * k / sides for k in range(sides))])
    return piece(look, skin(rings))


class Barrel:
    """An animal's body along the z axis: widest below its middle, narrower towards its back, both ends round"""
    WAIST, POLE = 0.36, 0.47  # how high it is widest, and how high its two ends are, of its height

    def __init__(self, look, half, low, top, back, front, rows=16, sides=26):
        self.look, self.half, self.low, self.top = look, half, low, top
        self.unit = (top - low) / 100
        self.axis = front - half                              # what its face is wrapped around stands here
        high, pole = top - low, low + self.POLE * (top - low)
        bent = lambda v, square: math.copysign(abs(v) ** (2 / square), v)
        ring = []
        for k in range(sides):
            turn = math.tau * k / sides
            square = 2.25 if math.sin(turn) > 0 else 1.9          # the chin is narrower than the back
            c, s = bent(math.cos(turn), square), bent(math.sin(turn), square)
            ring.append((half * c, low + high * (self.WAIST + s * (1 - self.WAIST if s > 0 else self.WAIST))))
        rings = []
        for k in range(rows + 1):
            t = math.pi * k / rows
            z = (back + front) / 2 - (front - back) / 2 * bent(math.cos(t), 3.2)
            r = bent(math.sin(t), 3.2) if 0 < k < rows else 0
            rings.append([(x * r, pole + (y - pole) * r, z) for x, y in ring])
        self.triangles = skin(rings)

    def body(self):
        return piece(self.look, self.triangles)

    def on_paper(self, p):
        return math.atan2(p[0], p[2] - self.axis) * 50, (p[1] - self.low) / self.unit

    def painted(self, look, *outlines, layer=1):
        """Outlines on the face's paper, laid on the barrel. layer: a higher one lies over a lower one"""
        shapes = [[outline[k] for k in face] for outline in outlines for face in convex_parts(outline)]
        boxes = [(min(p[0] for p in s), max(p[0] for p in s), min(p[1] for p in s), max(p[1] for p in s)) for s in shapes]
        faces = []
        for corners, ways in self.triangles:
            paper = [self.on_paper(c) for c in corners]
            xs, ys = zip(*paper)
            if max(xs) - min(xs) > 60:                        # behind the axis, where the paper's two ends meet
                continue
            if abs(sum(paper[k - 1][0] * paper[k][1] - paper[k][0] * paper[k - 1][1] for k in range(3))) < 0.05:
                continue
            if any(holds(outline, paper) for outline in outlines):
                faces.append(([tuple(a + w * SHEET * layer for a, w in zip(at, way)) for at, way in zip(corners, ways)], ways))
                continue
            for shape, (x0, x1, y0, y1) in zip(shapes, boxes):
                if max(xs) < x0 or min(xs) > x1 or max(ys) < y0 or min(ys) > y1:
                    continue
                points = []
                for p in clipped(paper, shape):
                    s = shares(p, paper)
                    at, way = ([sum(k * v[i] for k, v in zip(s, of)) for i in range(3)] for of in (corners, ways))
                    way = norm(way)
                    points.append((tuple(a + w * SHEET * layer for a, w in zip(at, way)), way))
                if points:
                    faces.append(([p for p, _ in points], [w for _, w in points]))
        return Piece(flat(look), faces)

    def band(self, look, back, front, layer=1):
        """A strap all around the barrel"""
        faces = []
        for corners, ways in self.triangles:
            shape = [(*c, *w) for c, w in zip(corners, ways)]
            for sign, end in ((1, back), (-1, -front)):       # what of it is before the strap's back, then behind its front
                kept = []
                for p, q in zip(shape, shape[1:] + shape[:1]):
                    s, t = sign * p[2] - end, sign * q[2] - end
                    if s >= 0:
                        kept.append(p)
                    if s * t < 0:
                        kept.append(tuple(a + (b - a) * s / (s - t) for a, b in zip(p, q)))
                shape = kept
            if len(shape) > 2:
                faces.append(([tuple(a + w * SHEET * layer for a, w in zip(p[:3], p[3:])) for p in shape], [norm(p[3:]) for p in shape]))
        return Piece(flat(look), faces)

    def lines(self, look, *lines, width=2, layer=2):
        return self.painted(look, *(q for line in lines for q in quads(smooth(line, steps=4), width)), layer=layer)

    # ------------------------------------------------------------ what many faces have
    def eyes(self, x, y, rx=7.5, ry=14, light=WHITE, layer=3):
        """Two tall black eyes, each with a wedge of light on its outer side"""
        eye = [(px, py) for px, py in oval(x, y, rx, ry, 24)]
        wedge = [(x - rx * 0.1, y - ry * 0.1), (x + rx * 0.98, y - ry * 0.1), (x + rx * 0.82, y + ry * 0.5)]
        return [self.painted(DARK, eye, across(eye), layer=layer), self.painted(light, wedge, across(wedge), layer=layer + 1)]

    def nose(self, y, rx=13, ry=10):
        """A round black triangle, its point down, with two dots of light"""
        shape = smooth([(-rx, y + ry * 0.6), (0, y + ry), (rx, y + ry * 0.6), (rx * 0.6, y - ry * 0.3), (0, y - ry), (-rx * 0.6, y - ry * 0.3)], True)
        dot_ = oval(rx * 0.36, y + ry * 0.35, rx * 0.17, ry * 0.2, 10)
        return [self.painted(DARK, shape, layer=3), self.painted(WHITE, dot_, across(dot_), layer=4)]

    # The wide smile: from the chin up along the flank, around, and down again behind the jaw
    SMILE = [(0, 22), (24, 23), (44, 26), (58, 31), (74, 43), (90, 59), (101, 63), (109, 56), (107, 42), (102, 33), (106, 16), (108, 0)]

    def jaw(self, look, shade):
        """The pale jaw under the smile, the shade of the lip on it, and the black line between"""
        edge = smooth(self.SMILE, steps=3)
        lip = [(x, y - 7) for x, y in edge if x < 100]
        half = edge + [(108, -2), (0, -2)]
        band = [q for a, b, c, d in zip(edge, edge[1:], lip[1:], lip) for q in ([a, b, c, d],) if math.dist(a, b) > 0.01]
        both_ = lambda shapes: [s for shape in shapes for s in (shape, across(shape))]
        return [self.painted(look, *both_([half])), self.painted(shade, *both_(band), layer=2),
                self.painted(DARK, *both_(quads(edge, 3.4)), layer=3)]


# ---------------------------------------------------------------- feet
# A foot's mesh lies the same way in every animal: its first axis ahead, its second down, its third to the left
FOOT = ((0, 0, 1), (0, -1, 0), (-1, 0, 0))


def wedge(look, x, y, z, narrow=0.58):
    """x = (from, to) and so on: high and upright at the second end of z, low and narrow at its first (which may be the front)"""
    (x0, x1), (y0, y1), (z0, z1) = x, y, z
    long, high, middle = z1 - z0, y1 - y0, (x0 + x1) / 2
    side = [(z0, y0), (z1, y0), (z1 - long * 0.05, y0 + high * 0.84), (z0 + long * 0.66, y1)]
    share = lambda p: narrow + (1 - narrow) * min(1, max(0, (p[2] - z0) / long / 0.6))
    return slab(look, "x", side, x0, x1, high * 0.2, high * 0.16, steps=3).each(lambda p: (middle + (p[0] - middle) * share(p), p[1], p[2]), lambda n: n)


def paw(mesh, look, x, y, z, toes=None):
    """A foot in its own place, around the joint that it turns about, high towards the toes. toes: the colour of the lines between"""
    (x0, x1), (y0, y1), (_, z1) = x, y, z
    long, high, middle = z1 - z[0], y1 - y0, (x0 + x1) / 2
    lines = []
    if toes:
        for s in (-1, 1):
            u = middle + s * (x1 - x0) * 0.17
            lines.append(rod(flat(toes), (u, y0 + high * 0.1, z1 - long * 0.022), (u, y0 + high * 0.6, z1 - long * 0.045), high * 0.055, 0, 8))
    return part(mesh, MIDDLE, [wedge(look, x, y, z), *lines], turn=FOOT)


def hoof(mesh, look, x, y, z):
    """The same the other way round: high at the heel, sloping down to the front"""
    return part(mesh, MIDDLE, [wedge(look, x, y, z[::-1])], turn=FOOT)
