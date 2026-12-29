"""Tests of tools/same_routines.py: reading the report of a run, and the folder of the kept cases."""
import contextlib, io, os, sys, tempfile, unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import same_routines

SAME = "SAME unit_jump step 600: 2000 cases, 2000 changed memory, 1 answers, 0 different\n"
DIFFERENT = ("DIFFERENT unit_steer step 600: 2000 cases, 2000 changed memory, 0 answers, 7 different\n"
             "  unit_steer case 3: arguments 801124EC 00000000 00000000 00000000\n")


class SameRoutines(unittest.TestCase):
    def test_all_same(self):
        self.assertEqual(same_routines.read_report(SAME * 3 + "END\n"), (3, 0))

    def test_one_differs(self):
        self.assertEqual(same_routines.read_report(SAME + DIFFERENT + "END\n"), (2, 1))

    def test_cut_short(self):
        self.assertIsNone(same_routines.read_report(SAME))
        self.assertIsNone(same_routines.read_report(""))

    def test_kept_cases_are_tried_in_the_battle_they_were_made_in(self):
        runs = []

        def run(game, disc, folder, battle, vblanks, settings, env, skip):
            wanted = dict(line.split("=", 1) for line in env)
            runs.append((battle, vblanks, wanted))
            with open(wanted["TB_ROUTINE_REPORT"], "w") as f:
                f.write(SAME + "END\n")

        with tempfile.TemporaryDirectory() as kept, mock.patch.object(same_routines.same_run, "run", run), \
                contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(same_routines.main(["game", "disc", "units", "--battle", "map=8", "--steps", "70", "--save", kept]), 0)
            self.assertEqual(same_routines.main(["game", "disc", "--against", kept]), 0)
        (battle, vblanks, saving), (battle_again, vblanks_again, against) = runs
        self.assertEqual((battle, vblanks), (battle_again, vblanks_again))
        self.assertEqual((against["TB_ROUTINE_TEST"], against["TB_ROUTINE_STEPS"]), ("units", "70"))
        self.assertEqual(saving["TB_ROUTINE_SAVE"], against["TB_ROUTINE_AGAINST"])


if __name__ == "__main__":
    unittest.main()
