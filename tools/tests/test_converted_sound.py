"""converter/: the disc's sounds and music as ordinary audio, on made-up data (converted_sound_check.cpp)."""
import os
import shutil
import subprocess
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
CONVERTER = os.path.join(HERE, "..", "..", "converter")
CXX = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")


@unittest.skipUnless(CXX and os.name == "posix", "needs a C++ compiler")
class ConvertedSound(unittest.TestCase):
    def test_it_is_what_the_console_played(self):
        sources = [os.path.join(CONVERTER, name) for name in ("sound_samples.cpp", "music_tracks.cpp", "wav.cpp")]
        with tempfile.TemporaryDirectory() as folder:
            check = os.path.join(folder, "converted_sound_check")
            subprocess.run([CXX, "-std=c++17", "-O1", "-Wall", "-Wextra", "-Werror", os.path.join(HERE, "converted_sound_check.cpp"),
                            *sources, "-o", check], check=True)
            done = subprocess.run([check], stdout=subprocess.PIPE, text=True)
            self.assertEqual(done.returncode, 0, done.stdout)


if __name__ == "__main__":
    unittest.main()
