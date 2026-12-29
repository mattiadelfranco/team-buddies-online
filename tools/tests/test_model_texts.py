"""game/data/model_texts.* and tools/model_texts.py: a file of measures that is written as texts is the same again when the game reads
them, and wrong texts are refused. The things in here are made up."""
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")
sys.path.insert(0, os.path.join(ROOT, "tools"))
from model_texts import Texts, packed, written  # noqa: E402

CXX = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")
UNIT, LEVEL = 1005, 513


def bind(parts):
    """Files put together: [(name, bytes)], each at a whole word and with a 0 after it."""
    rows, body, at = b"BIND" + struct.pack("<I", len(parts)), b"", 8 + 40 * len(parts)
    for name, data in parts:
        rows += struct.pack("<32s2I", name.encode(), at + len(body), len(data))
        body += data.ljust((len(data) + 3) // 4 * 4 + 4, b"\0")
    return rows + body


def picture(number, wide=32):
    return b"PMAS" + struct.pack("<7I", wide, 48, 1280, 256, 16, 2, number)


def part(name, shape, turned=(16, 0, 4080), at=(-4096, 4095, -1), drawn=b"BARREL"):
    return (struct.pack("<3I", 73, *packed((*turned, *at))) + struct.pack("<I8h", 0xFF8000, -1, -200, -3, 0, 1, 200, 3, 0) +
            struct.pack("<8s32sI", drawn, name, shape))


def model(name, *meshes):
    """Each mesh: its parts"""
    return struct.pack("<32sHH", name, len(meshes), 0x8001) + b"".join(struct.pack("<IHH32s", 41, 0, len(parts), name) + b"".join(parts) for parts in meshes)


BARREL = model(b"BARREL", [part(b"side", 0x0123ABCD), part(b"lid", 0, drawn=b"")], [part(b"side", 0xFFFFFFFF, (0, 0, 0), (0, 0, 0))])
SMALL_BARREL = model(b"BARREL", [part(b"side", 7)])
OF_UNIT = [("BARREL.TIM", picture(1)), ("BARREL.TIM", picture(0xFEDCBA98)), ("SKIN.ICO", picture(3, 64)), ("BARREL.LOD", BARREL), ("BARREL.LOD", SMALL_BARREL),
           ("AGENT0.PAD", b"")]


@unittest.skipUnless(CXX and os.name == "posix", "needs a C++ compiler")
class ModelTexts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.built = tempfile.TemporaryDirectory()
        cls.program = os.path.join(cls.built.name, "model_texts_check")
        subprocess.run([CXX, "-std=c++17", "-O1", "-Wall", "-I", ROOT, os.path.join(HERE, "model_texts_check.cpp"),
                        *(os.path.join(ROOT, "game", "data", name) for name in ("model_texts.cpp", "text_file.cpp")), "-o", cls.program], check=True)

    @classmethod
    def tearDownClass(cls):
        cls.built.cleanup()

    def setUp(self):
        self.texts = Texts()
        self.converted = b""

    def read(self, number, change=None):
        """-> whether the texts were taken, what was said, and the file; change: (text, old, new) in one of them"""
        with tempfile.TemporaryDirectory() as folder:
            os.mkdir(os.path.join(folder, "models"))
            for name, text in written(self.texts).items():
                if change and change[0] == name:
                    self.assertIn(change[1], text)
                    text = text.replace(change[1], change[2], 1)
                with open(os.path.join(folder, "models", name + ".txt"), "w", encoding="ascii") as file:
                    file.write(text)
            paths = [os.path.join(folder, name) for name in ("converted", "whole")]
            with open(paths[0], "wb") as file:
                file.write(self.converted)
            done = subprocess.run([self.program, folder, str(number), *paths], stdout=subprocess.PIPE, text=True)
            if done.returncode:
                return False, done.stdout, b""
            with open(paths[1], "rb") as file:
                return True, done.stdout, file.read()

    def test_a_thing_is_the_same_again(self):
        self.texts.file(UNIT, "units", bind(OF_UNIT))
        self.assertFalse(self.texts.odd)
        self.assertEqual(self.read(UNIT)[::2], (True, bind(OF_UNIT)))

    def test_what_is_converted_still(self):
        self.converted = bind([("\\LETTERS.FNT", b"letters")])
        whole = bind([OF_UNIT[0], ("\\LETTERS.FNT", b"letters"), OF_UNIT[3]])
        self.texts.file(0, "screen", whole)
        self.assertEqual(self.read(0)[::2], (True, whole))
        self.converted = b""
        self.assertIn("lack \\LETTERS.FNT", self.read(0)[1])

    def test_a_level_has_its_pictures_and_its_models_apart(self):
        self.texts.file(LEVEL, "scenery", bind(OF_UNIT[:1] + OF_UNIT[3:4]))
        self.assertEqual(self.read(LEVEL)[::2], (True, bind([("PICTURES.BND", bind(OF_UNIT[:1])), ("MODELS.BND", bind(OF_UNIT[3:4]))])))

    def test_a_file_without_things(self):
        self.texts.file(UNIT, "units", bind([]))
        self.assertEqual(self.read(UNIT)[2], bind([]))

    def test_remarks_do_not_count_and_numbers_do(self):
        self.texts.file(UNIT, "units", bind(OF_UNIT))
        as_it_is = self.read(UNIT)[1]
        self.assertEqual(self.read(UNIT, ("units", "mesh BARREL", "mesh   BARREL   # the near one"))[1], as_it_is)
        self.assertNotEqual(self.read(UNIT, ("units", "-1 -200 -3", "-1 -201 -3"))[1], as_it_is)

    def test_a_wrong_text_is_refused(self):
        self.texts.file(UNIT, "units", bind(OF_UNIT))
        for name, old, new, why in (("pictures", "BARREL  32 48", "BARREL  32", "words, not"),
                                    ("pictures", "FEDCBA98", "FEDCBA9G", "not a number in hex"),
                                    ("pictures", "BARREL~2", "BARREL", "there twice"),
                                    ("units", "model BARREL~2", "model BARREL", "there twice"),
                                    ("units", "mesh BARREL\n", "", "a \"mesh\" has"),
                                    ("units", "part side  16 ", "part side  17 ", "multiple of 16"),
                                    ("units", "-4096 4095 -1", "-4097 4095 -1", "-4097"),
                                    ("units", "part side", "part a_name_that_is_much_too_long_for_it", "more than 32 letters"),
                                    ("files", "file 1005\n", "", "which file it is"),
                                    ("files", "model BARREL~2", "model BOTTLE", "no text has the model BOTTLE"),
                                    ("files", "moves ", "poses ", "not \"poses\"")):
            with self.subTest(new or old):
                taken, said, _ = self.read(UNIT, (name, old, new))
                self.assertFalse(taken)
                self.assertIn(why, said)
                self.assertIn(name + ".txt", said)


if __name__ == "__main__":
    unittest.main()
