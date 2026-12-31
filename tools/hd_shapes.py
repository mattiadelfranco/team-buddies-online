#!/usr/bin/env python3
"""Writes hd/shapes_<group>.dat, the port's own models of the game's things, drawn in place of the disc's shapes.

  hd_shapes.py [GROUP...]        without a name: all of them

Each group is a file of Python in tools/shapes/models, whose MODELS say for each part which mesh of the disc's it stands for. The
format is that of hd_arms.dat (game/hd/models/hd_arms.cpp). What has no model is drawn as before from the disc.

The originals' shape is kept: the same outline, sizes and main parts, simple, with round edges and flat colours of our palette.
Built from the pieces of tools/shapes/solid.py, never from the disc's points. What the rules measure stays the game's: where a
Buddy sits, where a shot leaves, how big a thing is.
"""
import importlib, os, pkgutil, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from shapes import models, solid


def records(data):
    """[(the mesh it stands for, the record)...] of a file of drawings"""
    magic, count = struct.unpack_from("<4sI", data)
    assert magic == b"TBHA", "not a file of drawings"
    out, at = [], 8
    for _ in range(count):
        first = at
        mesh, _, _, flags, looks, corners, nodes = struct.unpack_from("<IH4s4H", data, at)
        at += 18 + 5 * looks + 12 * corners
        for _ in range(nodes):
            faces, = struct.unpack_from("<H", data, at + 20)
            at += 24
            for _ in range(faces):
                at += 2 + 2 * data[at + 1]
        if flags & solid.ROW:
            _, times, steps, _ = struct.unpack_from("<3Hf", data, at)
            at += 10 + 24 * times * steps
        out.append((mesh, data[first:at]))
    assert at == len(data), "more in the file than its drawings"
    return out


def stands_for(record):
    """The start of a record: its mesh, and the letters of the model's name where two models share that mesh"""
    return record[:10]


def groups():
    return sorted(m.name for m in pkgutil.iter_modules(models.__path__))


def file_of(group):
    return os.path.join(HERE, "..", "hd", "shapes_%s.dat" % group)


def made(group):
    """What the group's file holds, and a line of text for each of its parts"""
    drawings, lines = {}, []
    for model, make in importlib.import_module("shapes.models." + group).MODELS.items():
        for name, (place, pieces) in make().items():
            mesh, key = place["mesh"], (place["mesh"], place.get("only"))
            assert key not in drawings, "two models for the mesh %08X" % mesh
            drawings[key], triangles = solid.packed(pieces, place)
            lines.append("%-36s %08X %5d triangles %7d bytes" % (model + ", " + name, mesh, triangles, len(drawings[key])))
    return b"TBHA" + struct.pack("<I", len(drawings)) + b"".join(drawings.values()), lines


def main(*names):
    for group in names or groups():
        data, lines = made(group)
        with open(file_of(group), "wb") as f:
            f.write(data)
        print("\n".join(lines))
        print("%s: %d drawings, %d bytes" % (os.path.basename(file_of(group)), len(lines), len(data)))


if __name__ == "__main__":
    main(*sys.argv[1:])
