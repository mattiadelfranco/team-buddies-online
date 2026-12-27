#!/usr/bin/env python3
"""Makes a weapon set's own HD drawing of a weapon (docs/TBWEAPONS_FORMAT.md, "hd_models") from a Wavefront OBJ file.

  hd_arm_obj.py MODEL.obj HASH [--dat hd/hd_arms.dat] [--axes x,y,z] [--scale 1.0] [--no-ink]

HASH: the game's mesh the drawing stands for, as hd/hd_arms.dat names it (eight hex digits). The model is laid where the
port's own drawing for that mesh lies: the middle of its box on the middle of that one's, as large as fits in it.
--axes says which of the model's axes each of the mesh's three is, with a minus to turn one round (default: the longest
on the longest, and so on). Each material of the OBJ is a part in one flat colour, its Kd in the MTL file beside it.
Prints the line for "hd_models": the hash and the drawing as base64.
"""
import base64, json, os, struct, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hd_arms

MAX_BYTES = 64 * 1024  # runtime/weapon_set.cpp


def boxes(dat):
    """The box each drawing of a file of drawings lies in, by its mesh's hash: (lowest corner, highest corner)."""
    out, at = {}, 8
    magic, count = struct.unpack_from("<II", dat, 0)
    if magic != 0x41484254:
        raise ValueError("not a file of drawings")
    for _ in range(count):
        mesh, _at, _tag, flags, looks, corners, nodes = struct.unpack_from("<IH4s4H", dat, at)
        at += 18 + (32 if flags & 4 else 0) + 5 * looks
        pts = [struct.unpack_from("<3h", dat, at + 12 * i) for i in range(corners)]
        at += 12 * corners
        for _ in range(nodes):
            faces = struct.unpack_from("<H", dat, at + 20)[0]
            at += 24
            for _ in range(faces):
                at += 2 + 2 * dat[at + 1]
        if pts and mesh not in out:
            out[mesh] = ([min(p[k] for p in pts) / 16 for k in range(3)], [max(p[k] for p in pts) / 16 for k in range(3)])
    return out


def read_obj(path):
    """[(colour "#rrggbb", [triangle of three (x, y, z)]...)...], a part for each material."""
    colors, parts, points, now = {}, {}, [], "#b4b4b4"
    folder = os.path.dirname(os.path.abspath(path))
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            w = line.split()
            if not w:
                continue
            if w[0] == "mtllib":
                name = None
                try:
                    with open(os.path.join(folder, os.path.basename(line.split(None, 1)[1].strip())), encoding="utf-8", errors="replace") as m:
                        for l in m:
                            x = l.split()
                            if x[:1] == ["newmtl"]:
                                name = l.split(None, 1)[1].strip()
                            elif x[:1] == ["Kd"] and name is not None:
                                colors[name] = "#%02x%02x%02x" % tuple(max(0, min(255, round(float(v) * 255))) for v in x[1:4])
                except OSError:
                    pass
            elif w[0] == "usemtl":
                now = colors.get(line.split(None, 1)[1].strip(), "#b4b4b4")
            elif w[0] == "v":
                points.append([float(v) for v in w[1:4]])
            elif w[0] == "f":
                ids = [int(v.split("/")[0]) for v in w[1:]]
                p = [points[i - 1 if i > 0 else i] for i in ids]
                for k in range(1, len(p) - 1):
                    parts.setdefault(now, []).append([p[0], p[k], p[k + 1]])
    return list(parts.items())


def drawing(parts, mesh, box, axes=None, scale=1.0, ink=True):
    """The drawing's record for hd_arms.dat, the model laid in `box`."""
    pts = [v for _, tris in parts for t in tris for v in t]
    if not pts:
        raise ValueError("the model has no faces")
    lo, hi = [min(p[k] for p in pts) for k in range(3)], [max(p[k] for p in pts) for k in range(3)]
    if axes is None:  # the longest on the longest
        mine, its = sorted(range(3), key=lambda k: hi[k] - lo[k]), sorted(range(3), key=lambda k: box[1][k] - box[0][k])
        axes = [0, 0, 0]
        for a, b in zip(mine, its):
            axes[b] = (a, 1)
    k = scale * min((box[1][b] - box[0][b]) / max(hi[a] - lo[a], 1e-9) for b, (a, _) in enumerate(axes))
    lay = lambda v: [(v[a] - (lo[a] + hi[a]) / 2) * s * k + (box[0][b] + box[1][b]) / 2 for b, (a, s) in enumerate(axes)]
    odd = [a for a, _ in axes] not in ([0, 1, 2], [1, 2, 0], [2, 0, 1])
    flip = (axes[0][1] * axes[1][1] * axes[2][1] < 0) != odd  # a mirror image: its faces the other way round
    place = {"hash": "%08X" % mesh, "at": 0, "tag": "00000000", "R": [[1, 0, 0], [0, 1, 0], [0, 0, 1]], "o": [0, 0, 0], "S": [1 / hd_arms.UNIT] * 3}
    made = []
    for color, tris in parts:
        pos, normal = [], []
        for t in tris:
            p = [lay(v) for v in t]
            if flip:
                p = p[::-1]
            n = hd_arms.norm(hd_arms.cross(hd_arms.sub(p[1], p[0]), hd_arms.sub(p[2], p[0])))
            for v in p:
                pos += v
                normal += n
        made.append({"pos": pos, "normal": normal, "color": color, "a": 0.62, "ink": ink})
    text, record = hd_arms.packed(os.path.basename(str(mesh)), place, 0, hd_arms.placed(made, place), tries=40)
    if len(record) > MAX_BYTES:
        raise ValueError("the drawing is %d bytes, more than the %d a set takes: a model with fewer faces" % (len(record), MAX_BYTES))
    return record


def main(argv):
    args, opts = [], {"--dat": os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "hd", "hd_arms.dat"), "--axes": None, "--scale": "1"}
    ink, i = True, 1
    while i < len(argv):
        if argv[i] == "--no-ink":
            ink = False
        elif argv[i] in opts and i + 1 < len(argv):
            opts[argv[i]] = argv[i + 1]
            i += 1
        else:
            args.append(argv[i])
        i += 1
    if len(args) != 2:
        print(__doc__)
        return 2
    mesh = int(args[1], 16)
    with open(opts["--dat"], "rb") as f:
        box = boxes(f.read()).get(mesh)
    if not box:
        raise ValueError("no drawing for mesh %08X in %s" % (mesh, opts["--dat"]))
    axes = None
    if opts["--axes"]:
        names = [a.strip() for a in opts["--axes"].split(",")]
        axes = [("xyz".index(a.lstrip("-+")), -1 if a.startswith("-") else 1) for a in names]
        if sorted(a for a, _ in axes) != [0, 1, 2]:
            raise ValueError("--axes names each of x, y and z once")
    record = drawing(read_obj(args[0]), mesh, box, axes, float(opts["--scale"]), ink)
    print(json.dumps({"%08X" % mesh: base64.b64encode(record).decode()}))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv))
    except (ValueError, OSError) as e:
        print("error:", e)
        sys.exit(1)
