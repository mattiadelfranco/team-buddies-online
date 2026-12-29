"""Which meshes of ALL the disc's models have no shape of ours, and with which picture (names and counts only, no data of the disc).
  senza_forma_nostra.py DAT_FOLDER GAME_REPO EDITOR_REPO     DAT_FOLDER: the one with bind/, as for modelli-nostri/strumenti/estrai.py
Unlike estrai.py it leaves no group of models out: Buddies, story discs, weapons, anything."""
import glob, os, struct, sys
dat, game, editor = sys.argv[1:]
sys.path[:0] = [os.path.join(editor, "tools"), os.path.join(game, "tools")]
import hd_shapes, tb_lod

def hash_of(d, o):
    h = 2166136261
    while True:
        w = struct.unpack_from("<I", d, o)[0]
        n = 1 if w == 0 else 10 if not w >> 31 else 3 if w >> 30 & 1 else 1
        for i in range(n): h = ((h ^ struct.unpack_from("<I", d, o + 4 * i)[0]) * 16777619) & 0xffffffff
        o += 4 * n
        if w == 0: return h

def meshes(d):
    o = 0x24
    for _ in range(struct.unpack_from("<I", d, 0x20)[0] & 0xffff):
        while struct.unpack_from("<I", d, o)[0] == 0: o += 4
        level, n = struct.unpack_from("<HH", d, o + 4); o += 40
        for p in range(n):
            size = struct.unpack_from("<I", d, o + 4 + 68)[0]
            yield o + 4 + 72
            o += 4 + 72 + size

own = set()
for f in [os.path.join(game, "hd", "hd_arms.dat")] + glob.glob(os.path.join(game, "hd", "shapes_*.dat")):
    own |= {m for m, _ in hd_shapes.records(open(f, "rb").read())}
B, seen = os.path.join(dat, "bind"), {}
for e in sorted(os.listdir(B)):
    models = {}
    for f in sorted(os.listdir(os.path.join(B, e))):
        d = open(os.path.join(B, e, f), "rb").read()
        if f.endswith(".LOD"): models[f] = d
        if f.endswith(".BND"):
            r = tb_lod.parse_bind(d)
            models.update({n: x for n, x in (r.items() if isinstance(r, dict) else r) if n.endswith(".LOD")})
    for name, d in models.items():
        try: parts = [(l, i, q) for l, L in enumerate(tb_lod.parse_lod(d)["lods"]) for i, q in enumerate(L["parts"])]
        except Exception as x: print("NOT READ", e, name, x); continue
        for o, (l, i, q) in zip(meshes(d), parts):
            h = hash_of(d, o)
            if not q["prims"] or h in own: continue
            pictured = sum(1 for p in q["prims"] if p["uv"])
            seen.setdefault(h, ["%s lod %d part %d faces %d with picture %d %s" % (name, l, i, len(q["prims"]), pictured, q["tex"]), []])[1].append(e)
for h, (what, where) in sorted(seen.items(), key=lambda x: x[1][0]): print("%08X %s | %s" % (h, what, " ".join(sorted(set(where)))[:80]))
