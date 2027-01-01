"""game/online/referee_advice.h: when the host of a room is told to turn the referee on or off (referee_advice_check.cpp)."""
import os
import shutil
import subprocess
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")
CXX = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")


@unittest.skipUnless(CXX and os.name == "posix", "needs a C++ compiler")
class RefereeAdvice(unittest.TestCase):
    def test_each_kind_of_room(self):
        with tempfile.TemporaryDirectory() as folder:
            check = os.path.join(folder, "referee_advice_check")
            subprocess.run([CXX, "-std=c++17", "-O1", os.path.join(HERE, "referee_advice_check.cpp"),
                            "-I" + ROOT, os.path.join(ROOT, "game", "online", "referee_advice.cpp"), "-o", check], check=True)
            done = subprocess.run([check], stdout=subprocess.PIPE, text=True)
            self.assertEqual(done.returncode, 0, done.stdout)


if __name__ == "__main__":
    unittest.main()
