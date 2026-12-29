"""recomp/make_game.cpp: the battles' game and the story's, each with a kit of its own, whose code includes a file of another name."""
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

# Stand-ins for the tools of a kit: the recompiler writes a game of one line, the compiler and the linker any file at all.
RECOMP = """#!/bin/sh
echo '#include "%s"' > "$2/rec_funcs.h"
echo 'int table;' > "$2/rec_table.cpp"
"""
WRITES_ITS_OUTPUT = """#!/bin/sh
while [ "$1" != -o ]; do shift; done
echo made > "$2"
"""
CONVERTER = "#!/bin/sh\nexit 0\n"


@unittest.skipUnless(CXX and sys.platform.startswith("linux"), "the stand-ins are named as Linux's tools")
class TwoGames(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.built = tempfile.TemporaryDirectory()
        cls.program = os.path.join(cls.built.name, "make_game")
        subprocess.run([CXX, "-std=c++17", os.path.join(ROOT, "recomp", "make_game.cpp"), "-o", cls.program, "-pthread"], check=True)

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

    def write_release(self, battle_whole=True, story_whole=True):
        """A release: the battles' kit with the tools, and the story's in its archive."""
        self.write_kit("maker", "routines.h", battle_whole)
        for tool in ("clang", "ld.lld"):
            self.write("maker/bin/" + tool, WRITES_ITS_OUTPUT, program=True)
        self.write("maker/bin/convert_disc", CONVERTER, program=True)
        self.write_kit("packed/maker", "rec.h", story_whole)
        with tarfile.open(os.path.join(self.maker, "story.tar.xz"), "w:xz") as archive:
            archive.add(os.path.join(self.folder, "packed"), ".")
        self.write("maker/story.id", "the archive")
        shutil.copy(self.program, self.maker)

    def make(self, game):
        done = subprocess.run([os.path.join(self.maker, "make_game"), os.path.join(self.folder, "disc.cue"), self.folder, game],
                              capture_output=True, text=True)
        return done.stdout.splitlines()[-1]

    def test_both_are_made_each_from_its_own_kit(self):
        self.write_release()
        self.assertEqual(self.make("TeamBuddiesEU"), "PROGRESS 100 Ready")
        self.assertEqual(self.make("story"), "PROGRESS 100 Ready")
        for code in ("TeamBuddiesEU.code", "story/TeamBuddiesEU.code", "story/pack.id"):
            self.assertTrue(os.path.exists(os.path.join(self.folder, code)), code)

    def test_a_file_that_is_missing_is_named(self):
        self.write_release(battle_whole=False, story_whole=False)
        self.assertEqual(self.make("TeamBuddiesEU"), "ERROR TOOLS missing maker/src/routines.h")
        self.assertEqual(self.make("story"), "ERROR TOOLS missing story/maker/src/rec.h")


if __name__ == "__main__":
    unittest.main()
