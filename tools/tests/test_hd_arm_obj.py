import os
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))
import hd_arm_obj as t

CUBE = """v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nv 0 0 4\nv 1 0 4\nv 1 1 4\nv 0 1 4
f 4 3 2 1\nf 5 6 7 8\nf 1 2 6 5\nf 2 3 7 6\nf 3 4 8 7\nf 4 1 5 8\n"""


class DrawingTest(unittest.TestCase):
    def test_box_laid_in_the_mesh_box(self):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "box.obj")
            with open(path, "w") as f:
                f.write(CUBE)
            record = t.drawing(t.read_obj(path), 0x12345678, ([-100, -10, -10], [100, 10, 10]))
        dat = b"TBHA" + struct.pack("<I", 1) + record
        lo, hi = t.boxes(dat)[0x12345678]
        self.assertEqual([round(v) for v in lo], [-40, -10, -10])   # its long side along the box's, as large as fits
        self.assertEqual([round(v) for v in hi], [40, 10, 10])
        self.assertEqual(struct.unpack_from("<H", record, 10)[0], 0)   # no marks but the game's own

    def test_no_faces(self):
        with self.assertRaises(ValueError):
            t.drawing([], 1, ([0, 0, 0], [1, 1, 1]))


if __name__ == "__main__":
    unittest.main()
