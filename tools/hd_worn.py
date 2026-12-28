#!/usr/bin/env python3
"""Trial of the HD look: adds what a buddy wears or carries besides weapons (the commando's binoculars, the medic's pump, the
ninja's sword, the ball that is a bomb, the jet pack, the goggles) to the file of drawings tools/hd_arms.py packs.

  hd_worn.py ARMS.bin OUT.bin

Each is drawn here, in the axes and the units of the game's mesh it stands for. Those with the same mesh in ARMS.bin are replaced.
"""
import math, struct, sys
import hd_arms
from hd_arms import cross, dot, norm, sub

add = lambda a, b, k=1: [x + y * k for x, y in zip(a, b)]
BLACK, STEEL, SHINE = "#2a2a2f", "#a9adb8", "#e4e7ee"


class Drawing:
    def __init__(self):
        self.parts = []

    def faces(self, polys, color, low=0.62, ink=True, inside=None):
        """Flat faces, each turned away from the point inside."""
        pos, normal = [], []
        for p in polys:
            n = norm(cross(sub(p[1], p[0]), sub(p[2], p[0])))
            if inside and dot(n, sub(p[0], inside)) < 0:
                p, n = p[::-1], [-x for x in n]
            for i in range(2, len(p)):
                for q in (p[0], p[i - 1], p[i]):
                    pos += q
                    normal += n
        self.parts.append({"pos": pos, "normal": normal, "color": color, "a": low, "ink": ink})

    def tube(self, at, way, rings, color, sides=12, wide=(1, 1), up=None, **how):
        """Rings [(how far along, radius)...] around a line, closed at both ends; wide: along `up` and across."""
        way = norm(way)
        up = norm(cross(cross(way, up or ([1, 0, 0] if abs(way[0]) < .9 else [0, 1, 0])), way))
        side = cross(way, up)
        turn = [(math.cos(t), math.sin(t)) for t in ((i + .5) * 2 * math.pi / sides for i in range(sides))]
        R = [[add(add(add(at, way, d), up, r * wide[0] * c), side, r * wide[1] * s) for c, s in turn] for d, r in rings]
        polys = [[a[i], a[(i + 1) % sides], b[(i + 1) % sides], b[i]] for a, b in zip(R, R[1:]) for i in range(sides)]
        self.faces([p for p in polys + [R[0], R[-1]] if hd_arms.plane([(q,) for q in p])[0] != [0, 0, 0]], color, inside=add(at, way, (rings[0][0] + rings[-1][0]) / 2), **how)

    def disc(self, at, way, r, color, sides=12, wide=(1, 1), up=None):
        self.tube(at, way, [(-.6, r), (.6, r)], color, sides, wide, up, low=.9, ink=False)


def binoculars():
    d, mid, apart, long, flat = Drawing(), [98, -130, 0], [-.67, .74, 0], [0, 0, 1], [.74, .67, 0]
    d.tube(add(mid, long, -34), long, [(0, 40), (68, 40)], BLACK, 4, (1.05, 1.5), flat)
    for s in (-1, 1):
        at = add(mid, apart, 58 * s)
        d.tube(at, long, [(-66, 41), (-20, 53), (20, 53), (66, 41)], "#3f7fd0", up=flat)
        for e in (-1, 1):
            d.tube(add(at, long, 78 * e), long, [(-13, 48), (13, 48)], BLACK, up=flat)
            d.disc(add(at, long, 92 * e), long, 37, "#8fc6ee", up=flat)
            d.disc(add(add(add(at, long, 93.6 * e), flat, 13), apart, -11), long, 9, "#f6f9fc", 8, up=flat)
    return d.parts


def pump():
    d, back, way = Drawing(), [41, -60, 20], norm([54, 10, -232])
    up = [.4, -.9, 0]
    d.tube(back, way, [(0, 40), (118, 40)], "#565b68", 8, up=up)
    d.tube(back, way, [(-14, 27), (0, 27)], BLACK, 8, up=up)
    for x in (24, 84):
        d.tube(back, way, [(x, 44), (x + 14, 44)], "#f2c21c", 8, up=up)
    d.tube(back, way, [(118, 25), (222, 25)], SHINE, 10, up=up)
    d.tube(back, way, [(222, 34), (258, 40)], STEEL, 10, up=up)
    d.disc(add(back, way, 259.4), way, 27, BLACK, 10, up=up)
    return d.parts


def sword():
    d = Drawing()
    V = [[56, -72, -212], [16, -53, -270], [41, -79, -349], [24, -45, -272], [12, -68, -452], [-8, -52, -467], [30, -36, -74], [38, -27, -75], [66, -61, -75]]
    # the blade: the edge runs along 8, 0, 2, 4, the back along 7, 3, 5 and 6, 1, 5; its point is one corner
    half = lambda a, b: [(x + y) / 2 for x, y in zip(a, b)]
    edge, back, left = [V[8], V[0], V[2]], [V[7], V[3], half(V[3], V[5])], [V[6], V[1], half(V[1], V[5])]
    tip = add(half(V[4], V[5]), sub(half(V[4], V[5]), half(edge[2], half(back[2], left[2]))), .12)
    ends = [[edge[k], back[k], left[k]] for k in range(3)] + [[tip] * 3]
    mid = half(half(edge[1], back[1]), left[1])
    steel, shine = [], []
    for a, b in zip(ends, ends[1:]):
        for i, j in ((0, 1), (0, 2), (1, 2)):
            steel += [f for f in ([a[i], a[j], b[j]], [a[i], b[j], b[i]]) if hd_arms.plane([(q,) for q in f])[0] != [0, 0, 0]]
            if i == 0 and b[0] != b[1]:
                n = norm(cross(sub(a[j], a[0]), sub(b[0], a[0])))
                n = [-x for x in n] if dot(n, sub(a[0], mid)) < 0 else n
                shine.append([add(q, n, .8) for q in (a[0], half(a[0], half(a[0], a[j])), half(b[0], half(b[0], b[j])), b[0])])
    d.faces(steel, "#b9bfcc", .74, inside=mid)
    d.faces([[p[0], p[1], p[2]] for p in shine] + [[p[0], p[2], p[3]] for p in shine], "#f0f2f6", .85, False, inside=mid)
    way, hilt = [10, 18, 124], [50, -46, -62]
    d.tube(hilt, way, [(-9, 58), (9, 58)], "#4a4e5c", 8, (1, .82), [.7, -.7, 0])
    d.tube(hilt, way, [(9, 21), (136, 23)], "#26272e", 8, (1.1, .9), [.7, -.7, 0])
    for x in (30, 58, 86, 114):
        d.tube(hilt, way, [(x, 24.5), (x + 10, 24.5)], "#e8e6de", 8, (1.1, .9), [.7, -.7, 0])
    d.tube(hilt, way, [(136, 27), (146, 27)], "#4a4e5c", 8, (1.1, .9), [.7, -.7, 0])
    return d.parts


def ball():
    d, up, mid = Drawing(), [1, 0, 0], [50, 0, 0]
    rings = [(142 * math.sin(a), 142 * math.cos(a)) for a in (math.radians(-90 + 180 * k / 10) for k in range(10))]
    d.tube(mid, up, [(x, max(r, .5)) for x, r in rings] + [(131, 56)], "#303036", 18, low=.55)
    d.tube(mid, up, [(127, 62), (150, 62)], "#f6cf12", 14)
    d.tube(mid, up, [(150, 40), (168, 40)], "#4a4a54", 14)
    n = norm([.72, -.5, .48])
    d.disc(add(mid, n, 141.4), n, 22, "#8d8f9c", 10, (1, .7))
    return d.parts


def jet_pack():
    """Two tanks side by side on the back, up is x: a nozzle at both ends, a green lamp around the foot, a plate between them."""
    d, up, foot, tall = Drawing(), [1, 0, 0], 114, 219
    deep, wide, middle = 65, 59, -198
    for z in (-61, 61):
        at = [foot, middle, z]
        tank = lambda rings, color, **how: d.tube(at, up, rings, color, 12, (deep, wide), [0, 1, 0], **how)
        tank([(8, .86), (22, 1), (tall - 22, 1), (tall - 8, .86)], "#f2c21c")
        tank([(34, 1.03), (58, 1.03)], BLACK)
        tank([(40, 1.06), (52, 1.06)], "#58d060", low=.85, ink=False)
        for end, rim in ((0, 8), (tall - 8, tall)):
            tank([(end, .66), (rim, .66)], STEEL)
        for end in (-.8, tall + .8):
            d.disc(add(at, up, end), up, .5, BLACK, 12, (deep, wide), [0, 1, 0])
    d.tube([foot + 40, middle + 20, 0], up, [(0, 30), (tall - 80, 30)], BLACK, 4)
    return d.parts


def goggles():
    """In front of the eyes, up is x and ahead is y: a dark case with two short barrels, a pane in each."""
    d, ahead, across, middle = Drawing(), [0, 1, 0], [0, 0, 1], [268, 110, 0]
    d.tube(add(middle, across, -108), across, [(0, 60), (216, 60)], "#6e717c", 4, (1.1, .96), [1, 0, 0])
    for z in (-55, 55):
        at = [middle[0], 140, z]
        d.tube(at, ahead, [(0, 44), (22, 44)], STEEL, 14)
        d.disc(add(at, ahead, 23), ahead, 34, BLACK, 14)
        d.disc(add(add(at, ahead, 24.6), [12, 0, -12]), ahead, 9, "#8fc6ee", 8)
    return d.parts


THINGS = [("binoculars", "62F7DD62", binoculars), ("pump", "7F8DBB61", pump), ("sword", "9EC056F7", sword), ("ball", "995C0AB5", ball),
          ("jet pack", "B670AEDE", jet_pack), ("goggles", "582B0D76", goggles)]


def main(arms, out, things=THINGS):
    new = []
    for name, mesh, draw in things:
        place = {"hash": mesh, "at": 0, "tag": "00000000", "R": [[1, 0, 0], [0, 1, 0], [0, 0, 1]], "o": [0, 0, 0], "S": [1 / hd_arms.UNIT] * 3}
        text, data = hd_arms.packed(name, place, 0, hd_arms.placed(draw(), place), tries=60)
        print(text)
        new.append(data)
    old, kept, at = open(arms, "rb").read(), [], 8
    assert old[:4] == b"TBHA"
    ours = {int(t[1], 16) for t in things}
    for _ in range(struct.unpack_from("<I", old, 4)[0]):  # as read() in game/hd/models/hd_arms.cpp
        start = at
        flags, looks, corners, nodes = struct.unpack_from("<4H", old, at + 10)
        at += 18 + (32 if flags & 4 else 0) + looks * 5 + corners * 12
        for _ in range(nodes):
            faces, = struct.unpack_from("<H", old, at + 20)
            at += 24
            for _ in range(faces):
                at += 2 + 2 * old[at + 1]
        if struct.unpack_from("<I", old, start)[0] not in ours:
            kept.append(old[start:at])
    assert at == len(old)
    with open(out, "wb") as f:
        f.write(b"TBHA" + struct.pack("<I", len(kept) + len(new)) + b"".join(kept + new))


if __name__ == "__main__":
    main(*sys.argv[1:])
