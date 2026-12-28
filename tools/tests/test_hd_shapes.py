"""tools/hd_shapes.py and tools/shapes: the pieces are closed and look outwards, and the file holds what the models say."""
import os
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import hd_shapes
from shapes import palette, solid, vehicles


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

    def test_outline_that_is_not_convex(self):
        corner = [(0, 0), (30, 0), (30, 10), (10, 10), (10, 30), (0, 30)]
        self.assertAlmostEqual(volume(solid.slab(palette.HULL, "x", corner, 0, 10)), 5000, places=2)
        self.assertAlmostEqual(volume(solid.slab(palette.HULL, "x", corner[::-1], 0, 10)), 5000, places=2)


class File(unittest.TestCase):
    def test_models_take_the_place_of_what_was_there(self):
        place, pieces = vehicles.motorbike()["handlebar"]
        other = solid.packed(pieces, dict(place, mesh=1))[0]
        old = solid.packed(pieces[:1], place)[0]
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "arms.dat")
            with open(path, "wb") as f:
                f.write(b"TBHA" + struct.pack("<I", 2) + old + other)
            hd_shapes.main(path)
            with open(path, "rb") as f:
                first = f.read()
            hd_shapes.main(path)
            with open(path, "rb") as f:
                self.assertEqual(first, f.read())                # the same file each time
        found = hd_shapes.records(first)
        self.assertEqual(found[0], (1, other))
        self.assertEqual(len({mesh for mesh, _ in found}), len(found))
        self.assertEqual(dict(found)[place["mesh"]], solid.packed(pieces, place)[0])


if __name__ == "__main__":
    unittest.main()
