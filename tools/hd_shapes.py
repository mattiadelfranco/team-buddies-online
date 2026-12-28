#!/usr/bin/env python3
"""Puts the port's own models of the game's things in hd/hd_arms.dat, in place of the disc's shapes.

  hd_shapes.py [FILE.dat]

The models are Python (tools/shapes): vehicles.py says for each part which mesh of the disc's it stands for. A record that is
already there for the same mesh is replaced, the others stay as they are. What has no record is drawn as before from the disc.
"""
import os, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from hd_arms import LAST
from shapes import solid, vehicles


def records(data):
    """[(the mesh it stands for, the record)...] of a file of drawings"""
    magic, count = struct.unpack_from("<4sI", data)
    assert magic == b"TBHA", "not a file of drawings"
    out, at = [], 8
    for _ in range(count):
        first = at
        mesh, _, _, flags, looks, corners, nodes = struct.unpack_from("<IH4s4H", data, at)
        at += 18 + (32 if flags & LAST else 0) + 5 * looks + 12 * corners
        for _ in range(nodes):
            faces, = struct.unpack_from("<H", data, at + 20)
            at += 24
            for _ in range(faces):
                at += 2 + 2 * data[at + 1]
        out.append((mesh, data[first:at]))
    assert at == len(data), "more in the file than its drawings"
    return out


def main(path=os.path.join(HERE, "..", "hd", "hd_arms.dat")):
    with open(path, "rb") as f:
        had = records(f.read())
    made = {}
    for model, make in vehicles.MODELS.items():
        for name, (place, pieces) in make().items():
            assert place["mesh"] not in made, "two models for one mesh"
            made[place["mesh"]], triangles = solid.packed(pieces, place)
            print("%-28s %08X %5d triangles %7d bytes" % (model + ", " + name, place["mesh"], triangles, len(made[place["mesh"]])))
    drawings = [r for mesh, r in had if mesh not in made] + list(made.values())
    with open(path, "wb") as f:
        f.write(b"TBHA" + struct.pack("<I", len(drawings)) + b"".join(drawings))
    print(len(drawings), "drawings,", sum(map(len, drawings)) + 8, "bytes")


if __name__ == "__main__":
    main(*sys.argv[1:])
