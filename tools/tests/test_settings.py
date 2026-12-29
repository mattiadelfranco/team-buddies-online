"""shared/settings.cpp: the story's game and the battles' share one ini, and none loses the other's settings (settings_check.cpp)."""
import os
import shutil
import subprocess
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")
CXX = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")


@unittest.skipUnless(CXX and os.name == "posix", "needs a C++ compiler")
class SharedSettings(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder = tempfile.TemporaryDirectory()
        cls.check = os.path.join(cls.folder.name, "settings_check")
        subprocess.run([CXX, "-std=c++17", "-O1", os.path.join(HERE, "settings_check.cpp"),
                        "-I" + ROOT, os.path.join(ROOT, "shared", "settings.cpp"), "-o", cls.check], check=True)

    @classmethod
    def tearDownClass(cls):
        cls.folder.cleanup()

    def saved(self, text):
        """The ini's text once a game has read it and written it back."""
        ini = os.path.join(self.folder.name, "teambuddies.ini")
        with open(ini, "w", encoding="utf-8") as f:
            f.write(text)
        subprocess.run([self.check, ini], check=True)
        with open(ini, encoding="utf-8") as f:
            return f.read()

    def test_a_setting_of_the_other_version_stays(self):
        text = self.saved("ini_version = 7\nvolume = 80\nset_from_the_future = a b, c\n")
        self.assertIn("\nset_from_the_future = a b, c\n", text)
        self.assertIn("\nvolume = 80\n", text)
        self.assertEqual(text.count("volume = 80"), 1)

    def test_saving_again_changes_nothing(self):
        once = self.saved("ini_version = 7\nset_from_the_future = 1\n")
        self.assertEqual(self.saved(once), once)

    def test_a_retired_setting_goes(self):
        text = self.saved("ini_version = 7\nhud_style = original\nfullscreen = true\n")
        self.assertNotIn("hud_style", text)
        self.assertNotIn("\nfullscreen = ", text)
        self.assertIn("\ndisplay = borderless\n", text)

    def test_the_battles_options_wait_until_the_game_has_them(self):
        """The launcher must not write them as they are by default: the game would no longer look in the story's save."""
        self.assertNotIn("battle_", self.saved("ini_version = 7\nvolume = 80\n"))

    def test_the_battles_options_stay(self):
        lines = ("battle_controls = b, a, c, a, a, a\nbattle_vibration = on, off, on, on, on, on\n"
                 "battle_autoswitch = off, on, on, on, on, on\nbattle_music = 30\nbattle_effects = 0\nbattle_speech = 100\n")
        self.assertIn(lines, self.saved("ini_version = 7\n" + lines))

    def test_wrong_battle_options_are_put_right(self):
        text = self.saved("battle_controls = c, z\nbattle_vibration = perhaps\nbattle_music = 900\nbattle_speech = -4\n")
        self.assertIn("\nbattle_controls = c, a, a, a, a, a\n", text)
        self.assertIn("\nbattle_vibration = on, on, on, on, on, on\n", text)
        self.assertIn("\nbattle_music = 100\n", text)
        self.assertIn("\nbattle_speech = 0\n", text)


if __name__ == "__main__":
    unittest.main()
