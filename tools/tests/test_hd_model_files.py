import json
import os
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))
import hd_model_files as m
import hd_scene_model as s

PLACES = [(0, 0, 0), (2, 0, 0), (0, 1, 0)]
PICTURE = m.png_of(1, 1, [b"\xff\0\0"])


def glb(materials, node=None, textures=True, picture=PICTURE, **more):
    """A GLB of one triangle for each material, all in one node."""
    data, views, accessors = b"", [], []

    def keep(body):
        nonlocal data
        views.append({"buffer": 0, "byteOffset": len(data), "byteLength": len(body)})
        data += body + b"\0" * (-len(body) % 4)
        return len(views) - 1

    def values(rows, kind, letter, component):
        accessors.append({"bufferView": keep(b"".join(struct.pack("<%d%s" % (len(r), letter), *r) for r in rows)),
                          "componentType": component, "count": len(rows), "type": kind})
        return len(accessors) - 1

    has = {"POSITION": values(PLACES, "VEC3", "f", 5126), "NORMAL": values([(0, 0, 1)] * 3, "VEC3", "f", 5126)}
    if textures:
        has["TEXCOORD_0"] = values([(0, 1), (1, 1), (0, 0)], "VEC2", "f", 5126)
    order = values([(0,), (1,), (2,)], "SCALAR", "H", 5123)
    scene = {"scenes": [{"nodes": [0]}], "nodes": [dict(node or {}, mesh=0)], "materials": materials,
             "meshes": [{"primitives": [{"attributes": has, "indices": order, "material": k} for k in range(len(materials))]}],
             "textures": [{"source": 0}], "images": [{"bufferView": keep(picture)}], "bufferViews": views, "accessors": accessors, **more}
    text = json.dumps(scene).encode()
    text += b" " * (-len(text) % 4)
    body = struct.pack("<I4s", len(text), b"JSON") + text + struct.pack("<I4s", len(data), b"BIN\0") + data
    return struct.pack("<4sII", b"glTF", 2, 12 + len(body)) + body


def plain(*colour):
    return {"pbrMetallicRoughness": {"baseColorFactor": [*colour, 1]}}


PAINTED = {"pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}}


class ModelFilesTest(unittest.TestCase):
    def read(self, data):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "m.glb")
            with open(path, "wb") as f:
                f.write(data)
            return m.read_model(path)

    def test_a_picture(self):
        triangles, png = self.read(glb([PAINTED]))
        self.assertEqual(png, PICTURE)
        self.assertEqual(triangles, [(((0, 0, 0), (0, 0), (0, 0, 1)), ((2, 0, 0), (1, 0), (0, 0, 1)), ((0, 1, 0), (0, 1), (0, 0, 1)))])

    def test_plain_colours(self):
        triangles, png = self.read(glb([plain(1, 0, 0), plain(0, 0, 1)], textures=False))
        self.assertEqual(m.png_head(png)[:2], (2 * m.COLOUR_SIDE, m.COLOUR_SIDE))
        self.assertEqual([t[0][1] for t in triangles], [(0.75, 0.5), (0.25, 0.5)])  # the colours in order: blue, red

    def test_nodes(self):
        half = 0.5 ** 0.5
        turned, _ = self.read(glb([PAINTED], {"rotation": [0, half, 0, half], "scale": [2, 2, 2], "translation": [0, 0, 5]}))
        for got, wanted in zip(turned[0][1][0] + turned[0][1][2], (0, 0, 1, 4, 0, 0)):  # x went to -z; so long is the normal, by areas
            self.assertAlmostEqual(got, wanted)
        mirrored, _ = self.read(glb([PAINTED], {"scale": [-1, 1, 1]}))
        self.assertEqual([c[0] for c in mirrored[0]], [(0, 1, 0), (-2, 0, 0), (0, 0, 0)])    # still seen from the same side
        self.assertGreater(mirrored[0][0][2][2], 0)

    def test_what_is_refused(self):
        for data in (glb([PAINTED, plain(1, 0, 0)]), glb([PAINTED], textures=False), glb([PAINTED], picture=b"\xff\xd8\xff\xe0"),
                     glb([PAINTED], extensionsRequired=["KHR_draco_mesh_compression"]), b"glTF", b"not one at all, but long enough"):
            with self.assertRaises(ValueError):
                self.read(data)

    def test_on_the_ground(self):
        triangles, _ = self.read(glb([PAINTED]))
        laid = s.on_the_ground(triangles, height=3)
        self.assertEqual([c[0] for c in laid[0]], [(-1536, 0, 0), (1536, 0, 0), (-1536, -1536, 0)])
        self.assertEqual(laid[0][0][2], (0, 0, -1))
        self.assertEqual(s.on_the_ground(triangles, scale=2)[0][2][0], (-1024, -1024, 0))

    def test_the_tool(self):
        with tempfile.TemporaryDirectory() as folder:
            model, made = os.path.join(folder, "m.glb"), os.path.join(folder, "m.tbht")
            with open(model, "wb") as f:
                f.write(glb([PAINTED]))
            self.assertEqual(s.main(["", model, made, "--height", "1"]), 0)
            with open(made, "rb") as f:
                self.assertTrue(f.read().startswith(b"TBHT"))
            self.assertEqual(s.main(["", model, made]), 2)      # no size


if __name__ == "__main__":
    unittest.main()
