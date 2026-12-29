"""tools/hd_shapes.py and tools/shapes: the pieces are closed and look outwards, and the files hold what the models say."""
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import hd_shapes
from shapes import palette, signs, solid


HD = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "hd")
AS_IT_IS = {"at": (0, 0, 0), "turn": ((1, 0, 0), (0, 1, 0), (0, 0, 1))}


def volume(piece):
    """What its faces close in as they go to the file: positive when they look outwards"""
    faces = [[corner for corner, _, _ in face] for face in solid.in_mesh(piece, AS_IT_IS)]
    return sum(solid.dot(c[0], solid.cross(c[i], c[i + 1])) for c in faces for i in range(1, len(c) - 1)) / 6


class Pieces(unittest.TestCase):
    def test_block_has_its_size(self):
        piece = solid.block(palette.HULL, (0, 100), (10, 60), (-50, 50), 8)
        for axis, ends in enumerate(((0, 100), (10, 60), (-50, 50))):
            along = [p[axis] for corners, _ in piece.faces for p in corners]
            self.assertAlmostEqual(min(along), ends[0])
            self.assertAlmostEqual(max(along), ends[1])
        self.assertTrue(0.9 * 500000 < volume(piece) < 500000)   # its edges are taken off

    def test_round_things_look_outwards(self):
        rod, tube = 3.1 * 10 * 10 * 30, 3.1 * (50 * 50 - 40 * 40) * 10
        ring = [(-5, 40), (5, 40), (5, 50), (-5, 50)]
        for profile, loop, whole in (([(0, 10), (30, 10)], False, rod), ([(30, 10), (0, 10)], False, rod), (ring, True, tube), (ring[::-1], True, tube)):
            for r in (0, 2):
                self.assertAlmostEqual(volume(solid.turned_on(palette.STEEL, "x", (0, 0, 0), profile, r, loop=loop)) / whole, 1, delta=0.05)

    def test_pads_go_on_to_where_the_next_ones_stood(self):
        line = solid.rounded([(-300, 0), (300, 0), (300, 240), (-300, 240)], 80, 4)
        places = lambda back: sorted(tuple(round(v, 6) for v in at) for at, _, _ in solid.along(line, 18, back))
        self.assertEqual(places(0), places(1))
        self.assertNotEqual(places(0), places(0.5))

    def test_outline_that_is_not_convex(self):
        corner = [(0, 0), (30, 0), (30, 10), (10, 10), (10, 30), (0, 30)]
        self.assertAlmostEqual(volume(solid.slab(palette.HULL, "x", corner, 0, 10)), 5000, places=2)
        self.assertAlmostEqual(volume(solid.slab(palette.HULL, "x", corner[::-1], 0, 10)), 5000, places=2)

    def test_signs_face_their_side(self):
        for side, axis, way in (("front", 2, 1), ("back", 2, -1), ("right", 0, 1), ("left", 0, -1)):
            for piece in signs.on_side(side, 100, [*signs.window((0, 90), (0, 60), 2), *signs.lettering("buddie104", (0, 900), (0, 80), 12)]):
                self.assertGreater(volume(piece), 0)
                out = [way * p[axis] for corners, _ in piece.faces for p in corners]
                self.assertTrue(80 < min(out) < 105 < max(out) < 115)


class Files(unittest.TestCase):
    def test_files_in_the_repository_are_what_the_models_say(self):
        for group in hd_shapes.groups():
            with open(hd_shapes.file_of(group), "rb") as f:
                self.assertTrue(f.read() == hd_shapes.made(group)[0], "run tools/hd_shapes.py " + group)

    def test_no_mesh_has_two_drawings(self):
        had = {}
        for name in ["hd_arms.dat"] + sorted(n for n in os.listdir(HD) if n.startswith("shapes_")):
            with open(os.path.join(HD, name), "rb") as f:
                for thing in {hd_shapes.stands_for(record) for _, record in hd_shapes.records(f.read())}:
                    self.assertNotIn(thing, had, "%08X is in %s and in %s" % (int.from_bytes(thing[:4], "little"), had.get(thing), name))
                    had[thing] = name


if __name__ == "__main__":
    unittest.main()
