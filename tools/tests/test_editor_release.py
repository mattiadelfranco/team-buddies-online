"""launcher/services/update_common.cpp: the release of the level editor that a launcher takes (editor_release_check.cpp)."""
import json
import os
import shutil
import subprocess
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")
CXX = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")


def release(tag, **more):
    return {"tag_name": tag, "draft": False, "prerelease": False, "body": 'what "changed" {here}', "assets": [{"name": "v9.9.9"}], **more}


@unittest.skipUnless(CXX and os.name == "posix", "needs a C++ compiler")
class EditorRelease(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder = tempfile.TemporaryDirectory()
        cls.check = os.path.join(cls.folder.name, "check")
        sources = [os.path.join(ROOT, *p.split("/")) for p in ("launcher/services/update_common.cpp", "shared/tbmap.cpp",
                                                                     "shared/tbmap_level.cpp")]
        subprocess.run([CXX, "-std=c++17", "-O1", os.path.join(HERE, "editor_release_check.cpp"), *sources, "-I" + ROOT, "-o", cls.check],
                       check=True)

    @classmethod
    def tearDownClass(cls):
        cls.folder.cleanup()

    def taken(self, text, oldest="v0.5.0"):
        return subprocess.run([self.check, oldest], input=text, capture_output=True, text=True, check=True).stdout.strip()

    def test_the_newest_from_the_oldest_it_runs(self):
        self.assertEqual(self.taken(json.dumps([release("v0.4.3"), release("v0.5.0"), release("v0.10.0"), release("v0.9.1")])), "v0.10.0")

    def test_an_older_one_published_later_is_not_taken(self):
        self.assertEqual(self.taken(json.dumps([release("v0.4.4"), release("v0.5.0")])), "v0.5.0")

    def test_none_for_this_launcher(self):
        self.assertEqual(self.taken(json.dumps([release("v0.4.3")])), "")
        self.assertEqual(self.taken("[]"), "")

    def test_drafts_pre_releases_and_other_tags_are_left_out(self):
        releases = [release("v0.8.0", draft=True), release("v0.7.0", prerelease=True), release("v0.6/../x"), release("v0.5.1")]
        self.assertEqual(self.taken(json.dumps(releases)), "v0.5.1")

    def test_another_answer_is_not_a_list(self):
        for text in ("", "<html>", json.dumps(release("v0.5.0"))):
            self.assertEqual(self.taken(text), "not a list")


if __name__ == "__main__":
    unittest.main()
