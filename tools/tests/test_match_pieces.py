"""game/online/match_pieces.h: a block of bytes passed over a line that loses packets (pieces_check.cpp)."""
import os
import shutil
import subprocess
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")
CXX = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")


@unittest.skipUnless(CXX and os.name == "posix", "needs a C++ compiler")
class MatchPieces(unittest.TestCase):
    def test_the_block_arrives_whole(self):
        with tempfile.TemporaryDirectory() as folder:
            check = os.path.join(folder, "pieces_check")
            subprocess.run([CXX, "-std=c++17", "-O1", os.path.join(HERE, "pieces_check.cpp"),
                            "-I" + ROOT, os.path.join(ROOT, "game", "online", "match_pieces.cpp"), "-o", check], check=True)
            done = subprocess.run([check], stdout=subprocess.PIPE, text=True)
            self.assertEqual(done.returncode, 0, done.stdout)


if __name__ == "__main__":
    unittest.main()
