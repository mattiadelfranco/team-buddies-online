"""What a game says of its version to a room, and what is said to who can't join it (server/tbmatch_proto.h)."""
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CXX = os.environ.get("CXX") or shutil.which("g++") or shutil.which("clang++")


@unittest.skipUnless(CXX, "needs a C++ compiler")
class About(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder = tempfile.TemporaryDirectory()
        cls.addClassCleanup(folder.cleanup)
        cls.exe = os.path.join(folder.name, "about_check")
        subprocess.run([CXX, "-std=c++17", "-I" + ROOT, os.path.join(ROOT, "tools", "tests", "about_check.cpp"), "-o", cls.exe], check=True)

    def ask(self, *words):
        return subprocess.run([self.exe, *map(str, words)], check=True, capture_output=True, text=True).stdout.strip()

    def test_the_host_is_newer(self):
        for mine, host in ((("0.20.0-beta3", 175), ("0.20.0-beta4", 175)), (("0.20.0-beta4", 175), ("0.20.0", 175)),
                           (("0.19.2", 38), ("0.20.0-beta3", 175)), (("0.20.0", 175), ("0.20.1", 175))):
            self.assertEqual(self.ask("words", *mine, *host),
                             "The host has version %s, you have %s: update to play together." % (host[0], mine[0]))
            self.assertEqual(self.ask("words", *host, *mine),
                             "The host has version %s, older than yours (%s): they need to update." % (mine[0], host[0]))

    def test_an_older_beta_that_does_not_say_its_number_is_older(self):
        self.assertIn("they need to update", self.ask("words", "0.20.0-beta3", 175, "0.20.0", 174))

    def test_older_games_read_a_beta_as_a_larger_protocol(self):
        self.assertEqual(self.ask("wire", "0.19.2", 38), "0.19.2 38")
        version, number = self.ask("wire", "0.20.0-beta3", 175).split()
        self.assertEqual(version, "0.20.0")
        self.assertGreater(int(number), 175)


if __name__ == "__main__":
    unittest.main()
