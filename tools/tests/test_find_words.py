"""What the launcher's searches find by a name (launcher/ui/find_words.h)."""
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CXX = os.environ.get("CXX") or shutil.which("g++") or shutil.which("clang++")


@unittest.skipUnless(CXX, "needs a C++ compiler")
class FindWords(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder = tempfile.TemporaryDirectory()
        cls.addClassCleanup(folder.cleanup)
        cls.exe = os.path.join(folder.name, "find_words_check")
        subprocess.run([CXX, "-std=c++17", "-I" + ROOT, os.path.join(ROOT, "tools", "tests", "find_words_check.cpp"), "-o", cls.exe], check=True)

    def is_found(self, typed, name):
        return subprocess.run([self.exe, typed, name], check=True, capture_output=True, text=True).stdout.strip() == "yes"

    def test_found(self):
        for typed, name in (("", "Uzi"), ("laser", "Torreta L\u00e1ser (auto)"), ("L\u00c1SER", "Torretta Laser"), ("canon", "Ca\u00f1\u00f3n de Hielo"),
                            ("auto tor", "Torretta Laser (auto)"), ("  tank  baby ", "Hover-Tank Baby")):
            self.assertTrue(self.is_found(typed, name), (typed, name))

    def test_not_found(self):
        for typed, name in (("tank jeep", "Tank Baby"), ("laserr", "Laser")):
            self.assertFalse(self.is_found(typed, name), (typed, name))


if __name__ == "__main__":
    unittest.main()
