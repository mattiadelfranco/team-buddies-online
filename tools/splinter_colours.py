#!/usr/bin/env python3
"""Writes game/battle/map/splinter_colours.inc: which colours fly about when a thing of the scenery breaks.

They are the ones that the port's own drawing of it (hd/shapes_*.dat, and hd_arms.dat for the teams' bases) shows most of. A splinter
is a part of the battle, which must be the same on every PC of a match: so a new table needs another PROTO (game/online/netplay.cpp),
and a changed drawing leaves the table as it is until somebody runs this.
"""
import collections, math, os, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import hd_shapes

SCENERY = ["buildings", "furniture", "lobby", "machines", "rocks", "statues", "towers", "trees"]
SCIENTIST = 0x78238A37                             # the frozen one, who stands among the characters
BASES = os.path.join(HERE, "..", "hd", "hd_arms.dat")
TABLE = os.path.join(HERE, "..", "game", "battle", "map", "splinter_colours.inc")
OF_A_WORLD = 16                                    # among the flags of a drawing: it is a base
COLOURS = 4
TEAMS = "TEAMS"


def size(corners):
    """How large a flat face is"""
    around = [0, 0, 0]
    for a, b in zip(corners, corners[1:] + corners[:1]):
        around = [n + a[i - 2] * b[i - 1] - a[i - 1] * b[i - 2] for i, n in enumerate(around)]
    return math.hypot(*around) / 2


def shown_by(record):
    """{a colour, or TEAMS: how much of it a drawing shows}"""
    _, _, _, flags, looks, corners, nodes = struct.unpack_from("<IH4s4H", record)
    at = 18
    colours = []
    for red, green, blue, _, how in struct.iter_unpack("<5B", record[at:at + 5 * looks]):
        colours.append(TEAMS if how >> 1 & 3 else red << 16 | green << 8 | blue)
    at += 5 * looks
    places = [struct.unpack_from("<3h", record, at + 12 * i) for i in range(corners)]
    at += 12 * corners
    shown = collections.Counter()
    for _ in range(nodes):
        faces, = struct.unpack_from("<H", record, at + 20)
        at += 24
        for _ in range(faces):
            look, count = struct.unpack_from("<BB", record, at)
            shown[colours[look & 127]] += size([places[i] for i in struct.unpack_from("<%dH" % count, record, at + 2)])
            at += 2 + 2 * count
    return shown


def most_of(shown):
    """The COLOURS that are seen most, the first ones again where there are fewer"""
    most = [colour for colour, _ in shown.most_common(COLOURS)]
    return [most[i % len(most)] for i in range(COLOURS)]


def drawings():
    """[(the number of a shape, the drawing of it)...]"""
    for group in SCENERY:
        with open(hd_shapes.file_of(group), "rb") as f:
            yield from hd_shapes.records(f.read())
    with open(hd_shapes.file_of("characters"), "rb") as f:
        yield from (one for one in hd_shapes.records(f.read()) if one[0] == SCIENTIST)
    with open(BASES, "rb") as f:
        for shape, record in hd_shapes.records(f.read()):
            if struct.unpack_from("<H", record, 10)[0] & OF_A_WORLD:
                yield shape, record


def table():
    of_shape = {}
    for shape, record in drawings():               # trees with other fruit share a shape: the first one's do for all
        of_shape.setdefault(shape, most_of(shown_by(record)))
    text = lambda colour: colour if colour == TEAMS else "0x%06X" % colour
    lines = ["{0x%08X, {%s}}," % (shape, ", ".join(map(text, colours))) for shape, colours in sorted(of_shape.items())]
    return "// Made by tools/splinter_colours.py: the number of a shape, and the colours of its splinters, 0xRRGGBB\n" + "\n".join(lines) + "\n"


if __name__ == "__main__":
    with open(TABLE, "w", encoding="utf-8", newline="\n") as f:
        f.write(table())
