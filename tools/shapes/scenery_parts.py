"""What many things of the scenery have: blocks that get narrower, bars that show on opposite sides, long pieces that bend."""
import math
from shapes.solid import Piece, around, cross, norm, rect, rounded, slab, sub, turned_on

# How the axes of a mesh of the scenery lie in most of its models (solid.in_mesh): up, to the left, back
STANDING = ((0, 1, 0), (-1, 0, 0), (0, 0, -1))


def narrowed(piece, low, high, share, half):
    """The piece, made for a thing with upright sides, as that thing gets narrower: all of its width at the height `low`, a share
    of it at `high`. half: how far its sides are from the middle, by which they come to lean."""
    lean = half * (1 - share) / (high - low)
    at = lambda y: 1 + (share - 1) * (y - low) / (high - low)
    return piece.each(lambda p: (p[0] * at(p[1]), p[1], p[2] * at(p[1])),
                      lambda n: norm((n[0], n[1] + lean * math.hypot(n[0], n[2]), n[2])))


def pillar(look, half, y, r=14, share=1, corner=None):
    """A square block that stands from y[0] to y[1], a share as wide at its top"""
    block = slab(look, "y", rect(-half, half, -half, half), *y, r, corner, 3)
    return narrowed(block, *y, share, half) if share != 1 else block


def pyramid(look, half, y, tip=0.06, r=10):
    """A roof with four sides that end in a blunt tip"""
    return pillar(look, half, y, r, tip, corner=r)


def through(look, outline, half, r=0, steps=2):
    """A bar straight through a square thing: its outline (x, y) shows on the front and on the back, half away from the middle"""
    return slab(look, "z", outline, -half, half, r, steps=steps)


def all_round(pieces):
    """The pieces and the same a quarter of a turn further: what shows on the front and the back then does on all four sides"""
    return [q for p in pieces for q in (p, p.turned("y", 90))]


def bent(piece, to):
    """The piece with each of its points at to(point), and its ways out as the bend leaves them"""
    def way(p, n):
        along = [sub(to(tuple(v + (k == i) for k, v in enumerate(p))), to(p)) for i in range(3)]
        sides = [cross(along[(i + 1) % 3], along[(i + 2) % 3]) for i in range(3)]
        return norm([sum(n[i] * sides[i][k] for i in range(3)) for k in range(3)])
    return Piece(piece.look, [([to(p) for p in corners], [way(p, n) for p, n in zip(corners, ways)]) for corners, ways in piece.faces])


def creased(piece, heights):
    """The piece with corners at those heights too, so that it can be bent there"""
    faces = piece.faces
    for level in heights:
        cut = []
        for corners, ways in faces:
            shape = list(zip(corners, ways))
            for sign in (1, -1):                 # what of the face is above, then what is below
                kept = []
                for (p, m), (q, n) in zip(shape, shape[1:] + shape[:1]):
                    a, b = sign * (p[1] - level), sign * (q[1] - level)
                    if a >= 0:
                        kept.append((p, m))
                    if a * b < 0:
                        s = a / (a - b)
                        kept.append((tuple(v + (w - v) * s for v, w in zip(p, q)), norm([v + (w - v) * s for v, w in zip(m, n)])))
                if len(kept) > 2 and max(sign * (p[1] - level) for p, _ in kept) > 1e-6:
                    cut.append(([p for p, _ in kept], [n for _, n in kept]))
        faces = cut
    return Piece(piece.look, faces)


def swept(look, outline, profile, corner=0.2):
    """A long thing along z whose width and height change: outline is that of its section, x from -1 to 1 and y from 0 to 1; profile
    has [(z, half its width, its foot, its height)...] along it"""
    def at(z):
        a, b = next((a, b) for a, b in zip(profile, profile[1:]) if z <= b[0] or b is profile[-1])
        return [p + (q - p) * (z - a[0]) / (b[0] - a[0]) for p, q in zip(a[1:], b[1:])]

    def to(p):
        w, low, high = at(p[2])
        return p[0] * w, low + p[1] * high, p[2]
    return bent(around(look, "z", rounded(outline, corner, 3), [((p[0], 0), (0, 1)) for p in profile]), to)


def long_slab(look, axis, outline, stations, r, corner, steps=3):
    """A slab with corners at each of the stations along its axis too, so that it can be bent"""
    a, b = stations[0], stations[-1]
    ends = rounded([(a, -r), (a, 0), (b, 0), (b, -r)], r, steps, ends=True)
    half = len(ends) // 2
    return around(look, axis, rounded(outline, corner, steps), ends[:half] + [((s, 0), (0, 1)) for s in stations[1:-1]] + ends[half:])


def raised(piece, height):
    """The piece, bent: each of its places as much higher as height(x) says"""
    slope = lambda x: (height(x + 1) - height(x - 1)) / 2
    # a way out turns with the slope of the place it is at: here by that of the piece's middle, which is enough for a gentle bend
    xs = [p[0] for corners, _ in piece.faces for p in corners]
    lean = slope((min(xs) + max(xs)) / 2)
    return piece.each(lambda p: (p[0], p[1] + height(p[0]), p[2]), lambda n: norm((n[0] - lean * n[1], n[1], n[2])))


def ball(look, at, r, sides=24):
    return turned_on(look, "y", at, [(-r, r), (r, r)], r, sides, steps=8)


def patch(look, place, across, up, columns=4, rows=4):
    """A piece of a round thing's skin. place(turn, height) gives a point of it and the way out there; across, up: from where to where"""
    grid = [[place(across[0] + (across[1] - across[0]) * c / columns, up[0] + (up[1] - up[0]) * r / rows) for c in range(columns + 1)] for r in range(rows + 1)]
    quads = [(grid[r][c], grid[r][c + 1], grid[r + 1][c + 1], grid[r + 1][c]) for r in range(rows) for c in range(columns)]
    return Piece(look, [([p for p, _ in three], [n for _, n in three]) for a, b, c, d in quads for three in ((a, b, c), (a, c, d))])


def disc(u, v, w, h=None, n=16):
    """The outline of a round or oval thing"""
    h = w if h is None else h
    return [(u + w * math.cos(math.tau * k / n), v + h * math.sin(math.tau * k / n)) for k in range(n)]


def box(outline, half_section, r=6, corner=12, steps=2):
    """The upright sides of a thing that is open at the top. outline: of its foot, (x, z); half_section: [(height, how far out from
    there)...] along the outside from the foot to the rim, then along the inside back down"""
    return lambda look: around(look, "y", rounded(outline, corner, steps), rounded(half_section, r, steps), loop=True)
