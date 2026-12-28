"""Tests of tools/same_routines.py: reading the report of a run."""
import os, sys, unittest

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


if __name__ == "__main__":
    unittest.main()
