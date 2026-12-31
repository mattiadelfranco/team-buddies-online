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

    def test_painted_by_a_picture(self):
        import zlib
        rows = b"".join(b"\0" + (bytes((255, 0, 0)) * 4 if y < 2 else bytes((0, 0, 255)) * 4) for y in range(4))
        chunk = lambda k, b: struct.pack(">I", len(b)) + k + b + struct.pack(">I", zlib.crc32(k + b))
        png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 4, 4, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b"")
        with tempfile.TemporaryDirectory() as d:
            with open(os.path.join(d, "p.png"), "wb") as f:
                f.write(png)
            with open(os.path.join(d, "q.obj"), "w") as f:
                f.write("v 0 0 0\nv 4 0 0\nv 4 4 0\nv 0 4 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nf 1/1 2/2 3/3 4/4\n")
            picture, tris = t.read_png(os.path.join(d, "p.png")), []
            t.read_obj(os.path.join(d, "q.obj"), tris)
            with open(os.path.join(d, "bare.obj"), "w") as f:
                f.write("v 0 0 0\nv 4 0 0\nv 4 4 0\nf 1 2 3\n")
            with self.assertRaises(ValueError):
                t.read_obj(os.path.join(d, "bare.obj"), [])
        self.assertEqual(picture[:2], (4, 4))
        parts = dict(t.painted(tris, picture, 1, 8))
        self.assertEqual(sorted(parts), ["#0000ff", "#ff0000"])   # the top half of the picture is red: v from below
        self.assertTrue(all(v[1] >= 2 for tri in parts["#ff0000"] for v in tri))
        self.assertEqual(len(t.few([(0, 0, 0), (10, 0, 0), (200, 0, 0), (210, 0, 0)], 2)), 4)
        self.assertEqual(len(set(t.few([(0, 0, 0), (10, 0, 0), (200, 0, 0), (210, 0, 0)], 2).values())), 2)

    def test_no_faces(self):
        with self.assertRaises(ValueError):
            t.drawing([], 1, ([0, 0, 0], [1, 1, 1]))


if __name__ == "__main__":
    unittest.main()
