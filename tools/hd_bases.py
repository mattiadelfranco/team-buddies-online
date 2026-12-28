#!/usr/bin/env python3
"""Trial of the HD look: adds the bases, a tower for each world, to the file of drawings tools/hd_arms.py packs.

  hd_bases.py TOWERS.json.gz ARMS.bin OUT.bin

TOWERS: the port's own drawings, in the units of the one tower ARMS.bin has; each lies in the game's mesh as that one does. Six worlds
have one mesh, so the name of the loaded model says which of them it is. The one tower stays in the file: TB_HD_ONE_BASE=1 shows it.
"""
import gzip, json, struct, sys
from multiprocessing import Pool
import hd_arms

WORLD = 16  # game/hd/models/hd_arms.cpp: a base of one world
UP = [[0.0, 1.0, 0.0], [-1.0, 0.0, 0.0], [0.0, 0.0, 1.0]]
TURNED = [[0.0, 1.0, 0.0], [-0.02454122852291202, 0.0, -0.9996988186962042], [-0.9996988186962042, 0.0, 0.02454122852291202]]
# the mesh, how far before it the name's own letters are, axes, start, size
SQUARE = [("6C6493AB", 0xB8 + 36, UP, [0, 0, 0], [1.77, 1.566, 1.77])]
STEEP = [("69317428", 0xB8 + 36, TURNED, [0, 0, 0], [1.811, 1.44, 1.811])]
SPACE = [("B183DD56", 0x12C + 36, TURNED, [0, 0, 0], [1.811, 1.858, 1.811]), ("B8032249", 0x5A0 + 36, TURNED, [-1037, 0, 0], [1.811, 1.858, 1.811])]
WORLDS = {
    "boschi": ("WOOD", SQUARE), "pianure": ("PLAI", SQUARE), "deserto": ("DESE", SQUARE), "piramidi": ("PYRA", SQUARE),
    "neve": ("FIEL", SQUARE), "montagna": ("MOUN", STEEP), "giungla": ("RUBB", SQUARE), "spazio": ("SPAC", SPACE),
}
TOP = 2.3  # of the space one, in two meshes: what starts above is the upper one's


TILES = ("#1d2432", "#39465e")  # the mountain's roofs: a line around each row would make them black, and the red eaves have theirs


def look(part):
    """A part as hd_arms.placed() wants it; the team's own colour as how much of it."""
    q = dict(part)
    if part.get("color") in TILES:
        q["ink"] = False
    if "role" in part:
        q["color"] = "#" + "%02x" % round(255 * part["k"]) * 3
    return q


def joined(tris):
    """Flat neighbours as one convex face: fewer to cut and to draw."""
    key = lambda c: tuple(round(x, 2) for x in c[0])
    flat = {}
    for t in tris:
        n, d = hd_arms.plane(t)
        if n != [0, 0, 0]:
            flat.setdefault((tuple(round(x, 2) for x in n), round(d), tuple(round(x, 2) for x in t[0][1])), []).append((t, n))
    out = []
    for fs in flat.values():
        n, polys = fs[0][1], [list(t) for t, _ in fs]
        again = True
        while again:
            again = False
            edge = {}
            for i, p in enumerate(polys):
                for k in range(len(p)):
                    edge[key(p[k]), key(p[(k + 1) % len(p)])] = (i, k)
            done = set()
            for (a, b), (i, k) in list(edge.items()):
                j, m = edge.get((b, a), (i, 0))
                if i == j or i in done or j in done or len(polys[i]) + len(polys[j]) > 26:
                    continue
                p, q = polys[i], polys[j]
                r = [p[(k + 1 + x) % len(p)] for x in range(len(p))] + [q[(m + 2 + x) % len(q)] for x in range(len(q) - 2)]
                turn = lambda x: hd_arms.dot(n, hd_arms.cross(hd_arms.sub(r[x][0], r[x - 1][0]), hd_arms.sub(r[(x + 1) % len(r)][0], r[x][0])))
                if min(turn(x) for x in range(len(r))) >= -1e-3:
                    polys[i], polys[j], again = r, [], True
                    done |= {i, j}
            polys = [p for p in polys if p]
        out += polys
    return out


def packed(job):
    name, place, parts = job
    out = hd_arms.placed([look(q) for q in parts], place)
    roles = {"team": 2, "teamDark": 4}
    out = [((*l[:4], l[4] | roles.get(q.get("role"), 0)), joined(tri)) for (l, tri), q in zip(out, parts)]
    return hd_arms.packed(name, place, WORLD, out, tries=60, dear=20)


def main(towers, arms, out):
    models, jobs = json.load(gzip.open(towers))["models"], []
    for name, (tag, meshes) in WORLDS.items():
        for n, (mesh, before, R, o, S) in enumerate(meshes):
            parts = models[name]["parts"]
            if len(meshes) > 1:
                parts = [q for q in parts if (min(q["pos"][1::3]) >= TOP) == (n == 1)]
            jobs.append((name, {"hash": mesh, "at": before + 2, "tag": tag.encode().hex(), "R": R, "o": o, "S": S}, parts))
    with Pool(4) as pool:
        new = pool.map(packed, jobs, 1)
    print("\n".join(m[0] for m in new))
    old = open(arms, "rb").read()
    assert old[:4] == b"TBHA"
    with open(out, "wb") as f:
        f.write(b"TBHA" + struct.pack("<I", struct.unpack_from("<I", old, 4)[0] + len(new)) + old[8:] + b"".join(m[1] for m in new))


if __name__ == "__main__":
    main(*sys.argv[1:])
