"""game/data/rules_text.*: the texts of the rules (levels/) become the mission scripts that a battle reads, and wrong ones are refused."""
import glob
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")
sys.path.insert(0, os.path.join(ROOT, "tools"))
import rule_texts  # noqa: E402

CXX = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")
RULES = sorted(glob.glob(os.path.join(ROOT, "levels", "rules_*.txt")))


@unittest.skipUnless(CXX and os.name == "posix", "needs a C++ compiler")
class RulesText(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.work = tempfile.TemporaryDirectory()
        cls.program = os.path.join(cls.work.name, "rules_text_check")
        subprocess.run([CXX, "-std=c++17", "-O1", "-Wall", "-Wextra", "-Werror", os.path.join(HERE, "rules_text_check.cpp"),
                        *(os.path.join(ROOT, "game", "data", name) for name in ("rules_text.cpp", "text_file.cpp")), "-o", cls.program], check=True)

    @classmethod
    def tearDownClass(cls):
        cls.work.cleanup()

    def script_of(self, text):
        """-> whether it was taken, and its script or what is wrong"""
        path, script = (os.path.join(self.work.name, name) for name in ("rules.txt", "script.bin"))
        with open(path, "w", encoding="ascii", newline="\n") as f:
            f.write(text)
        done = subprocess.run([self.program, path, script], stdout=subprocess.PIPE, text=True)
        if done.returncode:
            return False, done.stdout.strip()
        with open(script, "rb") as f:
            return True, f.read()

    def test_every_script_is_there(self):
        self.assertEqual([os.path.basename(path) for path in RULES], ["rules_%02d.txt" % number for number in range(rule_texts.SCRIPTS)])

    def test_the_scripts_say_what_the_texts_say(self):
        """The scripts are read again by the tool that wrote the texts from the disc: the same texts have to come out."""
        for path in RULES:
            with open(path, encoding="ascii") as f:
                text = f.read()
            taken, script = self.script_of(text)
            self.assertTrue(taken, (path, script))
            self.assertEqual(rule_texts.rules_text(script), text, path)

    def test_everything_that_can_be_said(self):
        text = "\n".join((
            "TBRULES 1", "time 5", "shown 1 of 3", "powerups off", "[start]", "start 0", "[sensors]", "0 clock", "1 counter switch 2",
            "2 health of players by -4 teams 0 1a zone 1 2 3 4 zone 5 6 7 8", "3 riding vehicles 9", "4 items items 7 8", "5 goal owner 2 teams 1 zone 1 1 1 1",
            "[rules]", "rule 0 send vehicles", "when 0 is 5", "when 1 below switch 1", "when 2 just left", "when 2 belongs to 1", "do take 1 from 1",
            "object 1 2", "vehicle 3 4", "crate zone 5 6", "units 1 of 2", "units 3 of 4 at 5 6", "black crate 7 at 8 9", "animation 0", "ready 0",
            "strength of 2 is 6", "vehicles 1 of 9 at 3 3", "points 4 others -5", "[endings]", "fewest points", "won", "when 1 is sensor 3", "teams 0 1",
            "opens 4", "missions 5 6", "text when lost 1", "text when won 2", "text of the prize 3", "[teams]",
            "0 looks 1024 builds 3 pile 4 enemies 1 2 allies 4", "[units back]", "3 100", "[animations]", "1 2 3 4 5 6 7 8", "[scenery]", "-1 5 6 7",
            "[steam]", "1 2 3 4 5 6", "[vehicles]", "1024 3 4", "[burnt]", "1 2 3 4", ""))
        taken, script = self.script_of(text)
        self.assertTrue(taken, script)

        def lines(written):
            return sorted(line.strip() for line in written.split("\n") if line.strip() and not line.startswith("#"))
        self.assertEqual(lines(rule_texts.rules_text(script)), lines(text))

    def test_wrong_texts_are_refused_with_their_line(self):
        text = "TBRULES 1\n[sensors]\n0 clock\n[rules]\nrule 0\nwhen 0 is 5\n[endings]\nwon\nteams 0\n"
        self.assertTrue(self.script_of(text)[0])
        for old, new, said in (("TBRULES 1", "TBLEVEL 1", "line 1: does not begin with TBRULES"),
                               ("TBRULES 1", "TBRULES 2", '"2" is not a whole number from 1 to 1'),
                               ("TBRULES 1", "TBRULES 1\ntimes 4", '"times" is not known here'),
                               ("[rules]", "[rule]", "there is no section [rule]"),
                               ("0 clock", "1 clock", "the sensors are not numbered in their order: this one is 0"),
                               ("0 clock", "0 watch", '"watch" is not known here'),
                               ("0 clock", "0 alive", "a counter has nothing listed"),
                               ("0 clock", "0 clock types 1 2 3 4 5", "has more than 4 types"),
                               ("0 clock", "0 inside zone 1 2 3", "ends too early"),
                               ("rule 0", "rule 1", "the rules are not numbered in their order: this one is 0"),
                               ("rule 0\n", "", 'the lines of a rule come after "rule" and its number'),
                               ("rule 0", "rule 0 dance", "is not something that a rule does"),
                               ("when 0 is 5", "when 1 is 5", '"1" is not a whole number from 0 to 0'),
                               ("when 0 is 5", "when 0 equals 5", "is not something that can be asked or done here"),
                               ("when 0 is 5", "do start 0\n" * 7, "the game has room for 6"),
                               ("when 0 is 5", "ready 1", "there is no such rule"),
                               ("when 0 is 5", "animation 0", "there is no such animation"),
                               ("when 0 is 5", "object 1 1\n" * 3, "the game has room for 2 of these in a rule"),
                               ("won", "win", "an ending begins with won, lost"),
                               ("teams 0", "team 0", "is not a line of an ending"),
                               ("teams 0", "teams 0 1 2 3 4\nopens 1", "has room for 4 teams")):
            self.assertIn(old, text)
            taken, answer = self.script_of(text.replace(old, new, 1))
            self.assertFalse(taken, new)
            self.assertRegex(answer, r"^line \d+: ")
            self.assertIn(said, answer)


if __name__ == "__main__":
    unittest.main()
