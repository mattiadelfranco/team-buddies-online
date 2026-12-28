import os
import struct
import sys
import tempfile
import unittest
import zlib

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))
import hd_model_files
import hd_textured_obj as t

SQUARE = "v 0 0 0\nv 4 0 0\nv 4 4 0\nv 0 4 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nf 1/1 2/2 3/3 4/4\n"
ROOF = "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nv 0 0 %s\nv 0 1 %s\nvt 0 0\nf 1/1 2/1 3/1 4/1\nf 1/1 4/1 6/1 5/1\n"  # two squares that share a side


def chunk(kind, body):
    return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))


HEAD = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 1, 1, 8, 2, 0, 0, 0))
TAIL = chunk(b"IDAT", zlib.compress(b"\0\xff\0\0")) + chunk(b"IEND", b"")


class TexturedTest(unittest.TestCase):
    def read(self, text):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "m.obj")
            with open(path, "w") as f:
                f.write(text)
            return t.with_normals(hd_model_files.read_obj(path))

    def test_box(self):
        self.assertEqual(t.box_of_text("-90,-200,-3.5,40,200,310"), ([-90, -200, -3.5], [40, 200, 310]))
        for wrong in ("1,2,3", "1,2,3,0,5,6", "a,b,c,d,e,f"):
            with self.assertRaises(ValueError):
                t.box_of_text(wrong)

    def test_record(self):
        made = t.record(self.read(SQUARE), HEAD + TAIL)
        head = struct.unpack_from(t.HEADER, made)
        self.assertEqual(head[:9], (b"TBHT", 1, 1, t.DIMMEST, 1, 0, 4, 6, len(HEAD + TAIL)))
        self.assertEqual(head[9:], (0, 0, 0, 4, 4, 0))
        points = [struct.unpack_from(t.POINT, made, 48 + 14 * k) for k in range(4)]
        self.assertEqual(points[0], (0, 0, 0, 0, 0, 127, 0, 0, 32767))      # an OBJ's coordinates go up, the picture's down
        self.assertEqual(points[2], (65535, 65535, 0, 0, 0, 127, 0, 32767, 0))
        self.assertEqual(struct.unpack_from("<6H", made, 48 + 14 * 4), (0, 1, 2, 0, 2, 3))
        self.assertTrue(made.endswith(HEAD + TAIL))
        self.assertEqual(struct.unpack_from("<H", t.record(self.read(SQUARE), b"", outline=False), 6)[0], 0)

    def test_a_picture_that_repeats(self):
        made = t.record(self.read(SQUARE.replace("vt 1", "vt 3")), b"")
        self.assertEqual(struct.unpack_from(t.HEADER, made)[4], 3)
        with self.assertRaises(ValueError):
            t.record(self.read(SQUARE.replace("vt 1", "vt 300")), b"")

    def test_normals(self):
        flat = self.read(ROOF % (-1, -1))                                   # at a right angle: an edge
        self.assertEqual(sorted({c[2] for tri in flat for c in tri}), [(-1, 0, 0), (0, 0, 1)])
        bent = self.read((ROOF % (-0.2, -0.2)).replace("v 0 0 -0.2", "v -1 0 -0.2").replace("v 0 1 -0.2", "v -1 1 -0.2"))
        shared = {c[2] for tri in bent for c in tri if c[0] == (0, 0, 0)}
        self.assertEqual(len(shared), 1)                                    # nearly flat: smooth
        given = self.read(SQUARE.replace("f 1/1 2/2 3/3 4/4", "vn 0 3 4\nf 1/1/1 2/2/1 3/3/1 4/4/1"))
        self.assertEqual(given[0][0][2], (0, 0.6, 0.8))

    def test_laid_in_the_mesh_box(self):
        square = self.read(SQUARE)
        box = ([-10, -10, -10], [10, 10, 10])
        straight = t.laid(square, box, [(0, 1), (1, 1), (2, 1)])
        self.assertEqual([c[0] for c in straight[0]], [[-10, -10, 0], [10, -10, 0], [10, 10, 0]])
        turned = t.laid(square, box, [(0, -1), (1, 1), (2, 1)])             # a mirror image still faces as its normals say
        for tri in turned:
            self.assertGreater(sum(a * b for a, b in zip(t.facing(tri), tri[0][2])), 0)

    def test_only_the_picture_is_kept(self):
        self.assertEqual(t.picture_only(HEAD + chunk(b"tEXt", b"Author\0somebody") + TAIL), HEAD + TAIL)

    def test_refused(self):
        for text in ("", "v 0 0 0\nv 1 0 0\nv 1 1 0\nf 1 2 3\n"):
            with self.assertRaises(ValueError):
                self.read(text)


if __name__ == "__main__":
    unittest.main()
