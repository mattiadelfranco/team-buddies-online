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

    def test_the_launchers_song_is_as_loud_as_before(self):
        """Up to 0.19 it followed the game's volume, at half of it, and never louder than at 100%."""
        for volume, song in ((100, 50), (200, 50), (40, 20), (0, 0)):
            self.assertIn(f"\nlauncher_music_volume = {song}\n", self.saved(f"ini_version = 7\nvolume = {volume}\n"))

    def test_the_launchers_song_has_a_volume_of_its_own(self):
        self.assertIn("\nlauncher_music_volume = 80\n", self.saved("ini_version = 7\nvolume = 40\nlauncher_music_volume = 80\n"))
        self.assertIn("\nlauncher_music_volume = 100\n", self.saved("launcher_music_volume = 900\n"))

    def test_a_retired_setting_goes(self):
        text = self.saved("ini_version = 7\nhud_style = original\nfullscreen = true\n")
        self.assertNotIn("hud_style", text)
        self.assertNotIn("\nfullscreen = ", text)
        self.assertIn("\ndisplay = borderless\n", text)

    def test_the_battles_options_wait_until_the_game_has_them(self):
        """The launcher must not write them as they are by default: the game would no longer look in the story's save."""
        self.assertNotIn("battle_", self.saved("ini_version = 7\nvolume = 80\n"))

    def test_the_battles_options_stay(self):
        lines = ("battle_vibration = on, off, on, on, on, on\n"
                 "battle_autoswitch = off, on, on, on, on, on\nbattle_music = 30\nbattle_effects = 0\nbattle_speech = 100\n")
        self.assertIn(lines, self.saved("ini_version = 7\n" + lines))

    def test_the_types_of_controls_go(self):
        """They changed what the buttons do behind the launcher's Buttons page."""
        text = self.saved("ini_version = 7\nbattle_controls = c, a, a, a, a, a\nbattle_vibration = off, on, on, on, on, on\n")
        self.assertNotIn("battle_controls", text)
        self.assertIn("\nbattle_vibration = off, on, on, on, on, on\n", text)

    def test_wrong_battle_options_are_put_right(self):
        text = self.saved("battle_vibration = perhaps\nbattle_music = 900\nbattle_speech = -4\n")
        self.assertIn("\nbattle_vibration = on, on, on, on, on, on\n", text)
        self.assertIn("\nbattle_music = 100\n", text)
        self.assertIn("\nbattle_speech = 0\n", text)


if __name__ == "__main__":
    unittest.main()
