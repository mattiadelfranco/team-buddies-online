"""game/data/level_text.*: the maps' texts (levels/) become the files that a battle reads, and wrong ones are refused."""
import glob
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
import level_texts  # noqa: E402

CXX = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")
LEVELS = sorted(glob.glob(os.path.join(ROOT, "levels", "map_*.txt")))
PICTURES_AND_MODELS = 2                             # the files of a level between the text's first and its other four


@unittest.skipUnless(CXX and os.name == "posix", "needs a C++ compiler")
class LevelText(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.work = tempfile.TemporaryDirectory()
        cls.program = os.path.join(cls.work.name, "level_text_check")
        subprocess.run([CXX, "-std=c++17", "-O1", "-Wall", "-Wextra", "-Werror", os.path.join(HERE, "level_text_check.cpp"),
                        *(os.path.join(ROOT, "game", "data", name) for name in ("level_text.cpp", "level_times.cpp", "text_file.cpp", "ground_pictures.cpp")),
                        *glob.glob(os.path.join(ROOT, "shared", "ground", "*.cpp")), "-I", ROOT, "-o", cls.program], check=True)

    @classmethod
    def tearDownClass(cls):
        cls.work.cleanup()

    def files_of(self, text):
        """-> whether it was taken, and its files by name (the last: the settings of one map, its own) or what is wrong"""
        path = os.path.join(self.work.name, "level.txt")
        with open(path, "w", encoding="ascii", newline="\n") as f:
            f.write(text)
        done = subprocess.run([self.program, path, self.work.name], stdout=subprocess.PIPE, text=True)
        if done.returncode:
            return False, done.stdout.strip()
        files = []
        for name in done.stdout.split():
            with open(os.path.join(self.work.name, name), "rb") as f:
                files.append((name, f.read()))
        return True, files

    def changed(self, old, new):
        with open(LEVELS[0], encoding="ascii") as f:
            text = f.read()
        self.assertIn(old, text)
        return self.files_of(text.replace(old, new, 1))

    def test_every_map_is_there(self):
        self.assertEqual([os.path.basename(path) for path in LEVELS],
                         ["map_%02d.txt" % number for number in level_texts.MAPS])

    def test_the_files_say_what_the_text_says(self):
        """The files are read again by the tool that wrote the texts from the disc: the same texts have to come out."""
        for path in LEVELS:
            with open(path, encoding="ascii") as f:
                text = f.read()
            taken, files = self.files_of(text)
            self.assertTrue(taken, (path, files))
            settings = files.pop()[1]
            rows, body = b"", b""
            for name, data in files[:1] + [("", b"")] * PICTURES_AND_MODELS + files[1:]:
                rows += struct.pack("<32sII", name.encode(), 8 + 40 * 7 + len(body), len(data))
                body += data
            self.assertEqual(level_texts.level_text(b"BIND" + struct.pack("<I", 7) + rows + body, settings, 0), text, path)

    def test_wrong_texts_are_refused_with_their_line(self):
        for old, new, said in (("TBLEVEL 1", "TBLEVEL 2", 'line 1: "2" is not a whole number from 1 to 1'),
                               ("TBLEVEL 1", "LEVEL", "line 1: does not begin with TBLEVEL"),
                               ("[bases]", "[pads]", "there is no section [pads]"),
                               ("[pictures]\n", "[pictures]\nmoon_01.1\n", 'no picture of the ground is called "moon_01.1"'),
                               ("[bases]", "[heights]", "the section [heights] is there twice"),
                               ("[bases]\n", "[bases]\n1 2 3\n", "has 3 words, not 2"),
                               ("[bases]\n", "[bases]\n1 40000\n", '"40000" is not a whole number from -32768 to 32767'),
                               ("[squares]\n", "[squares]\n0a\n", "[squares] has 4097 entries, not 4096"),
                               ("[squares]\n0", "[squares]\n9990", "is not a whole number from 0 to"),
                               ("[ground]\n.", "[ground]\nz", "'z' is not a digit"),
                               ("[ground]\n", "[ground]\n..\n", "[ground] has 129 rows, not 128"),
                               ("[models]\n", "[models]\none_not_there\none_not_there\n", "the model is there twice"),
                               ("[things]\n", "[things]\nnone 0 0 0 0 0 0\n", '"none" is not among the models'),
                               ("[crate zones]\n", "[crate zones]\n5:9-3\n", '"3" is not a whole number from 9 to 127'),
                               ("[outlines]\n", "[outlines]\n1 2 3 4\n", 'the points come after a line "closed" or "open"'),
                               ("[crate times]\n", "[crate times]\nnormal 1 0 5 0 1 mega 0 0 0 0 0\n", "crates that fall have to come every 1 or more"),
                               ("[crate times]\n", "[crate times]\nbig 1 0 5 1 1 mega 0 0 0 0 0\n", 'has to say "normal"'),
                               ("[crate times]\n", "[powerup times]\nalways 1 0 5 1\n\n[crate times]\n", "is not once or again"),
                               ("\nsector ", "\nsector 1 200\nsector ", '"200" is not a whole number from 0 to')):
            taken, answer = self.changed(old, new)
            self.assertFalse(taken, new)
            self.assertRegex(answer, r"^line \d+: ")
            self.assertIn(said, answer)


if __name__ == "__main__":
    unittest.main()
