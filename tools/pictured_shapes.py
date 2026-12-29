#!/usr/bin/env python3
"""Writes game/hd/scene/pictured_shapes.inc from tools/shapes/pictured.py: the port's own shapes that wear one of its pictures."""
import os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from hd_arms import cross, norm, sub
from shapes import pictured

TABLE = os.path.join(HERE, "..", "game", "hd", "scene", "pictured_shapes.inc")
ONE = 4096                                         # the length of a way


def mesh_of(faces):
    """(corners [(place, way out)...], faces [(its corners' numbers, their dots)...]); corners at one place share one way, so it is round"""
    ways, numbers = {}, {}
    for face in faces:
        assert len(face) in (3, 4), "a face has three or four corners"
        places = [place for place, _ in face]
        way = cross(sub(places[1], places[0]), sub(places[-1], places[0]))    # the longer the larger the face
        for place in places:
            ways[place] = [a + b for a, b in zip(ways.get(place, (0, 0, 0)), way)]
            numbers.setdefault(place, len(numbers))
    corners = [(tuple(map(round, place)), tuple(round(n * ONE) for n in norm(ways[place]))) for place in numbers]
    made = []
    for face in faces:
        first, second, *others = face              # the game has them around to the right, and of four two triangles: the first three,
        order = [first, *others[::-1][:1], second, *others[:-1]]                   # and the last three
        assert all(0 <= n < 64 for _, dot in order for n in dot), "a dot beside the picture"
        made.append(([numbers[place] for place, _ in order], [tuple(map(round, dot)) for _, dot in order]))
    return corners, made


def table(shapes):
    three = lambda numbers: "{%s}" % ", ".join(map(str, numbers))
    lines = ["// Made by tools/pictured_shapes.py: the number of a shape, its corners and its faces (Mesh in scene_mesh.h)"]
    for number, make in sorted(shapes.items()):
        corners, faces = mesh_of(make())
        lines.append("{0x%08X, {{" % number)
        lines += ["    {%s, %s}," % (three(place), three(way)) for place, way in corners]
        lines.append("}, {")
        lines += ["    {%d, %s, true, {%s}}," % (len(own), three(own), three(three(dot) for dot in dots)) for own, dots in faces]
        lines.append("}}},")
    return "\n".join(lines) + "\n"


if __name__ == "__main__":
    with open(TABLE, "w", encoding="utf-8", newline="\n") as f:
        f.write(table(pictured.SHAPES))
