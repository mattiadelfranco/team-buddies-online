"""game/data/animations.*: what the game reads from animations/ is what the texts say, and wrong ones are refused."""
import glob
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")
sys.path.insert(0, os.path.join(ROOT, "tools"))
from animation_texts import BODIES, KINDS, OF_BUDDY  # noqa: E402

CXX = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")
TEXTS = os.path.join(ROOT, "animations")
NAMES = sorted(os.path.basename(path)[:-4] for path in glob.glob(os.path.join(TEXTS, "*.txt")) if not path.endswith("moves.txt"))


def lines_of(name):
    with open(os.path.join(TEXTS, name + ".txt"), encoding="ascii") as text:
        return [words for words in (line.split("#")[0].split() for line in text) if words]


@unittest.skipUnless(CXX and os.name == "posix", "needs a C++ compiler")
class Animations(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.work = tempfile.TemporaryDirectory()
        cls.program = os.path.join(cls.work.name, "animations_check")
        subprocess.run([CXX, "-std=c++17", "-O1", "-Wall", "-I", ROOT, os.path.join(HERE, "animations_check.cpp"),
                        *(os.path.join(ROOT, "game", "data", name) for name in ("animations.cpp", "text_file.cpp")), "-o", cls.program], check=True)

    @classmethod
    def tearDownClass(cls):
        cls.work.cleanup()

    def read(self, change=None):
        """-> whether the texts were taken, and what was read or what is wrong; change: (name, old, new) in one of them"""
        with tempfile.TemporaryDirectory() as folder:
            shutil.copytree(TEXTS, os.path.join(folder, "animations"))
            if change:
                path = os.path.join(folder, "animations", change[0] + ".txt")
                with open(path, encoding="ascii") as text:
                    all_of_it = text.read()
                self.assertIn(change[1], all_of_it)
                with open(path, "w", encoding="ascii", newline="\n") as text:
                    text.write(all_of_it.replace(change[1], change[2], 1))
            done = subprocess.run([self.program, folder, *NAMES], stdout=subprocess.PIPE, text=True)
            return done.returncode == 0, done.stdout.splitlines()

    def test_every_pose(self):
        taken, read = self.read()
        self.assertTrue(taken, read[:3])
        poses = [" ".join([name, *words]) for name in NAMES for words in lines_of(name) if words[0] not in ("poses", "bone")]
        self.assertEqual(read[:len(poses)], poses)

    def test_every_move(self):
        kinds, bodies = {name: flag for flag, name in KINDS.items()}, {name: body for body, name in BODIES.items()}
        said = []
        for words in lines_of("moves"):
            if words[0] == "unit":
                said.append("unit %s like" % words[1] if words[2] == "like" else "unit %s %s %d" % (words[1], words[2][5:], bodies[words[3]]))
                continue
            of_buddy, flags = words[-2] == "buddy", int(words[-1])
            if words[0] == "walk":
                said.append("walk %s %d %d" % (" ".join(words[1:5]), of_buddy, flags))
            else:
                said.append("clip %s %d" % (" ".join(words[1:3]), flags | kinds[words[0]] | (OF_BUDDY if of_buddy else 0)))
        self.assertEqual(self.read()[1][-1 - len(said):-1], said)

    def test_remarks_do_not_count_and_numbers_do(self):
        as_it_is = self.read()[1][-1]
        self.assertEqual(self.read(("AGENT0", "poses 460", "poses 460   # as many as that"))[1][-1], as_it_is)
        self.assertNotEqual(self.read(("moves", "walk 0 4 ", "walk 1 4 "))[1][-1], as_it_is)

    def test_a_wrong_text_is_refused(self):
        for name, old, new, why in (("AGENT0", "poses 460", "poses 459", "every bone has to have 459 poses"),
                                    ("AGENT0", "poses 460", "poses many", "not a whole number"),
                                    ("AGENT0", "bone bone_palm_l", "0 0 0 0 0 0", "every bone has to have 460 poses"),
                                    ("AGENT0", "bone bone_heel_l\n", "bone bone_heel_l\n0 0 0 0 0 5000 ", "words, not 6"),
                                    ("moves", "unit 1 AGENT0", "unit 0 AGENT0", "there twice"),
                                    ("moves", "\nidle ", "\nsleep ", "\"sleep\" is not known"),
                                    ("moves", " own ", " mine ", "\"own\" or of the \"buddy\"")):
            with self.subTest(new):
                taken, said = self.read((name, old, new))
                self.assertFalse(taken)
                self.assertIn(why, "\n".join(said))


if __name__ == "__main__":
    unittest.main()
