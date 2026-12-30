"""Betas and definitive versions: which is newer, which the launcher offers, and the folder of 0.20 beside that of 0.19 (versions_check.cpp)."""
import json
import os
import shutil
import subprocess
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")
CXX = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")
APP_RUN = os.path.join(ROOT, "tools", "appimage", "AppRun")
IN_ORDER = ["0.19.0", "0.19.12", "0.20.0-beta1", "0.20.0-beta2", "0.20.0-beta10", "0.20.0", "0.20.1-beta1", "0.20.1", "1.0.0"]


def release(tag):
    return {"tag_name": tag, "draft": False, "prerelease": "-beta" in tag, "body": ""}


def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)


def files(folder):
    """every file under it, with what it holds and its date"""
    found = {}
    for at, _, names in os.walk(folder):
        for name in names:
            path = os.path.join(at, name)
            with open(path, encoding="utf-8") as f:
                found[os.path.relpath(path, folder)] = (f.read(), int(os.path.getmtime(path)))
    return found


@unittest.skipUnless(CXX and os.name == "posix", "needs a C++ compiler")
class Versions(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.built = tempfile.TemporaryDirectory()
        cls.check = os.path.join(cls.built.name, "check")
        sources = [os.path.join(ROOT, *p.split("/")) for p in ("launcher/services/update_common.cpp", "launcher/services/earlier_install.cpp",
                                                               "launcher/services/map_needs.cpp",
                                                               "shared/tbmap.cpp", "shared/tbmap_level.cpp")]
        subprocess.run([CXX, "-std=c++17", "-O1", os.path.join(HERE, "versions_check.cpp"), *sources, "-I" + ROOT, "-o", cls.check], check=True)

    @classmethod
    def tearDownClass(cls):
        cls.built.cleanup()

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = folder.name

    def ask(self, *what, text=""):
        return subprocess.run([self.check, *what], input=text, capture_output=True, text=True, check=True).stdout.strip()

    def test_a_beta_comes_before_its_definitive_version(self):
        for i, a in enumerate(IN_ORDER):
            for k, b in enumerate(IN_ORDER):
                self.assertEqual(self.ask("newer", "v" + a, b), "yes" if i > k else "no", (a, b))

    def test_what_is_no_version_is_never_newer(self):
        for name in ("", "0.20", "v0.20.0-rc1", "v0.20.0-beta", "v0.20.0-beta0", "v0.20.0-beta1/..", "v0.20.0 x", "latest"):
            self.assertEqual(self.ask("newer", name, "0.19.0"), "no", name)
            self.assertEqual(self.ask("newer", "0.19.0", name), "yes", name)

    def offered(self, version, *tags):
        return self.ask("offered", version, text=json.dumps([release(t) for t in tags]))

    def test_a_beta_goes_to_the_next_and_then_to_the_definitive(self):
        self.assertEqual(self.offered("0.20.0-beta1", "v0.19.1", "v0.20.0-beta1", "v0.20.0-beta2"), "v0.20.0-beta2")
        self.assertEqual(self.offered("0.20.0-beta2", "v0.20.0", "v0.20.0-beta2", "v0.19.1"), "v0.20.0")

    def test_a_definitive_version_is_offered_no_beta(self):
        self.assertEqual(self.offered("0.20.0", "v0.21.0-beta1", "v0.20.0"), "v0.20.0")

    def test_a_level_needs_the_newest_of_what_it_uses(self):
        self.assertEqual(self.ask("needs"), "0.20.0-beta1")
        self.assertEqual(self.ask("needs", "0.21.0", "no"), "0.20.0-beta1")
        self.assertEqual(self.ask("needs", "0.21.0", "yes", "0.20.0-beta2", "yes", "0.22.0", "no"), "0.21.0")

    def test_versions_as_players_read_them(self):
        for version, words in (("0.20.0-beta2", "0.20 beta 2|0.20"), ("0.21.0", "0.21|0.21"), ("0.21.3", "0.21.3|0.21.3"), ("x", "|")):
            self.assertEqual(self.ask("words", version), words)

    def test_the_start_programs_read_the_changelog(self):
        path = os.path.join(self.folder, "CHANGELOG.md")
        for heading, read in (("0.20.0-beta3 - 2026-12-30", "0.20.0 3"), ("0.20.0", "0.20.0 0")):
            write(path, "# Changelog\n\n## Unreleased\n\n- 1.2.3\n\n## %s\n\n## 0.19.0 - 2026-12-27\n" % heading)
            self.assertEqual(self.ask("changelog", path), read)

    # ------------------------------------------------------------ what the player had
    def two_folders(self):
        name = self.ask("names").splitlines()[0]
        old, new = os.path.join(self.folder, "Team Buddies Online"), os.path.join(self.folder, name)
        write(old + "/savedata/SCES-02986/slot1.mcd", "the save")
        write(old + "/maps/mine.tbmap", "a map")
        write(old + "/leveleditor/keys.txt", "key")
        write(old + "/leveleditor/editor/VERSION", "0.4.3")
        write(old + "/teambuddies.ini", "disc = /discs/Team Buddies.cue\n")
        write(old + "/TeamBuddiesLauncher", "0.19")
        os.utime(old + "/savedata/SCES-02986/slot1.mcd", (1000000000, 1000000000))
        write(new + "/TeamBuddiesLauncher", "0.20")
        return old, new

    def test_what_is_the_players_is_copied_once_and_the_old_folder_is_only_read(self):
        old, new = self.two_folders()
        before = files(old)
        self.assertEqual(self.ask("take_over", new + "/"), "copied")
        self.assertEqual(files(old), before)
        now = files(new)
        self.assertEqual(now.pop("TeamBuddiesLauncher")[0], "0.20")
        now.pop("earlier_version_copied.txt")
        self.assertEqual(now, {k: v for k, v in before.items() if k not in ("TeamBuddiesLauncher", "leveleditor/editor/VERSION")})
        os.remove(new + "/maps/mine.tbmap")
        write(old + "/maps/later.tbmap", "another")
        self.assertEqual(self.ask("take_over", new + "/"), "none")
        self.assertFalse(os.path.exists(new + "/maps/mine.tbmap") or os.path.exists(new + "/maps/later.tbmap"))

    def test_a_copy_cut_short_goes_on(self):
        old, new = self.two_folders()
        write(new + "/savedata.copying/half", "")
        write(new + "/teambuddies.ini", "new settings")
        self.assertEqual(self.ask("take_over", new + "/"), "copied")
        now = files(new)
        self.assertEqual(now["teambuddies.ini"][0], "new settings")
        self.assertEqual(now["savedata/SCES-02986/slot1.mcd"][0], "the save")
        self.assertFalse(any("copying" in name for name in now))

    def test_what_cannot_be_read_is_tried_again(self):
        old, new = self.two_folders()
        os.symlink(self.folder + "/disk/far.tbmap", old + "/maps/far.tbmap") # on a disk that is not there now
        self.assertEqual(self.ask("take_over", new + "/"), "failed")
        self.assertEqual(files(new)["savedata/SCES-02986/slot1.mcd"][0], "the save")
        write(self.folder + "/disk/far.tbmap", "far")
        self.assertEqual(self.ask("take_over", new + "/"), "copied")
        self.assertEqual((files(new)["maps/mine.tbmap"][0], files(new)["maps/far.tbmap"][0]), ("a map", "far"))

    def test_a_folder_unpacked_by_hand_or_updated_in_place_takes_nothing(self):
        old, _ = self.two_folders()
        write(self.folder + "/elsewhere/TeamBuddiesLauncher", "0.20")
        self.assertEqual(self.ask("take_over", self.folder + "/elsewhere/"), "none")
        before = files(old)
        self.assertEqual(self.ask("take_over", old + "/"), "none")
        self.assertEqual(files(old), before)

    # ------------------------------------------------------------ the AppImage's start program
    def test_the_appimage_has_the_same_names(self):
        with open(APP_RUN, encoding="utf-8") as f:
            text = f.read()
        for name in self.ask("names").splitlines():
            self.assertIn(name, text)

    @unittest.skipUnless(shutil.which("flock"), "needs flock")
    def test_the_appimage_never_puts_back_an_older_version(self):
        app, data = self.folder + "/app", self.folder + "/data"
        shutil.copytree(os.path.dirname(APP_RUN), app)
        installed = os.path.join(data, self.ask("names").splitlines()[0])
        have = -1
        for version in ("0.20.0-beta2", "0.20.0-beta10", "0.20.0-beta1", "0.20.0", "0.20.0-beta10"):
            write(app + "/files/CHANGELOG.md", "# Changelog\n\n## %s - 2026-12-30\n" % version)
            write(app + "/files/TeamBuddiesLauncher", "#!/bin/sh\necho %s\n" % version)
            os.chmod(app + "/files/TeamBuddiesLauncher", 0o755)
            have = max(have, IN_ORDER.index(version))
            ran = subprocess.run([app + "/AppRun"], capture_output=True, text=True, check=True,
                                 env={**os.environ, "XDG_DATA_HOME": data, "XDG_RUNTIME_DIR": self.folder})
            self.assertEqual(ran.stdout.strip(), IN_ORDER[have])
        self.assertTrue(os.path.isdir(installed))


if __name__ == "__main__":
    unittest.main()
