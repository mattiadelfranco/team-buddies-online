"""converter/make_game/make_game.cpp: the battles' game needs its data files, the story's its code too, made with a kit of its own."""
import os
import shutil
import subprocess
import sys
import tarfile
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")
CXX = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")

# Stand-ins for the tools: the story's recompiler writes a game of one line, the compiler and the linker any file at all.
RECOMP = """#!/bin/sh
echo '#include "%s"' > "$2/rec_funcs.h"
echo 'int table;' > "$2/rec_table.cpp"
"""
WRITES_ITS_OUTPUT = """#!/bin/sh
while [ "$1" != -o ]; do shift; done
echo made > "$2"
"""
CONVERTER = "#!/bin/sh\necho PROGRESS 50\nexit %d\n"
DISC_FAILED = 3


@unittest.skipUnless(CXX and sys.platform.startswith("linux"), "the stand-ins are named as Linux's tools")
class TwoGames(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.built = tempfile.TemporaryDirectory()
        cls.program = os.path.join(cls.built.name, "make_game")
        subprocess.run([CXX, "-std=c++17", os.path.join(ROOT, "converter", "make_game", "make_game.cpp"), "-o", cls.program, "-pthread"], check=True)

    @classmethod
    def tearDownClass(cls):
        cls.built.cleanup()

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = folder.name
        self.write("disc.cue", "")
        self.maker = os.path.join(self.folder, "maker")

    def write(self, name, text, program=False):
        path = os.path.join(self.folder, name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="utf-8") as f:
            f.write(text)
        os.chmod(path, 0o755 if program else 0o644)

    def write_kit(self, folder, header, whole=True):
        self.write(folder + "/recomp", RECOMP % header, program=True)
        self.write(folder + "/id.txt", "the kit with " + header)
        self.write(folder + "/src/module.cpp", '#include "rec_funcs.h"')
        self.write(folder + "/src/extra_seeds_pal.txt", "")
        if whole:
            self.write(folder + "/src/" + header, "")

    def write_release(self, converter_ends=0, story_whole=True):
        """A release: the converter and the tools, and the story's kit in its archive."""
        for tool in ("clang", "ld.lld"):
            self.write("maker/bin/" + tool, WRITES_ITS_OUTPUT, program=True)
        self.write("maker/bin/convert_disc", CONVERTER % converter_ends, program=True)
        self.write_kit("packed/maker", "rec.h", story_whole)
        with tarfile.open(os.path.join(self.maker, "story.tar.xz"), "w:xz") as archive:
            archive.add(os.path.join(self.folder, "packed"), ".")
        self.write("maker/story.id", "the archive")
        shutil.copy(self.program, self.maker)

    def make(self, game):
        done = subprocess.run([os.path.join(self.maker, "make_game"), os.path.join(self.folder, "disc.cue"), self.folder, game],
                              capture_output=True, text=True)
        return done.stdout.splitlines()[-1]

    def exists(self, name):
        return os.path.exists(os.path.join(self.folder, name))

    def test_both_are_made(self):
        self.write_release()
        self.assertEqual(self.make("TeamBuddiesEU"), "PROGRESS 100 Ready")
        self.assertEqual(self.make("story"), "PROGRESS 100 Ready")
        self.assertTrue(self.exists("story/TeamBuddiesEU.code") and self.exists("story/pack.id"))

    def test_the_code_of_an_older_version_goes(self):
        self.write_release()
        self.write("TeamBuddiesEU.code", "")
        self.write("TeamBuddiesEU.code.id", "")
        self.make("TeamBuddiesEU")
        self.assertFalse(self.exists("TeamBuddiesEU.code") or self.exists("TeamBuddiesEU.code.id"))

    def test_a_disc_that_can_not_be_read(self):
        self.write_release(converter_ends=DISC_FAILED)
        self.assertEqual(self.make("TeamBuddiesEU"), "ERROR DISC the disc image can't be read, or was changed")

    def test_a_file_that_is_missing_is_named(self):
        self.write_release(story_whole=False)
        os.remove(os.path.join(self.maker, "bin", "convert_disc"))
        self.assertEqual(self.make("TeamBuddiesEU"), "ERROR TOOLS missing maker/bin/convert_disc")
        self.assertEqual(self.make("story"), "ERROR TOOLS missing story/maker/src/rec.h")


if __name__ == "__main__":
    unittest.main()
