"""game/online/rollback.h: which steps of a battle are played again when the others' inputs come late (rollback_check.cpp)."""
import os
import shutil
import subprocess
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")
CXX = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")


@unittest.skipUnless(CXX and os.name == "posix", "needs a C++ compiler")
class RollbackSteps(unittest.TestCase):
    def test_every_machine_ends_in_the_same_battle(self):
        with tempfile.TemporaryDirectory() as folder:
            check = os.path.join(folder, "rollback_check")
            subprocess.run([CXX, "-std=c++17", "-O1", os.path.join(HERE, "rollback_check.cpp"),
                            "-I" + ROOT, os.path.join(ROOT, "game", "online", "rollback.cpp"), "-o", check], check=True)
            done = subprocess.run([check], stdout=subprocess.PIPE, text=True)
            self.assertEqual(done.returncode, 0, done.stdout)


if __name__ == "__main__":
    unittest.main()
