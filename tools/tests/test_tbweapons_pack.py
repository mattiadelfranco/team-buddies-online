import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))
import tbweapons_pack as t


class CheckTest(unittest.TestCase):
    def test_good_set(self):
        t.check({"format": 1, "name": "x"}, {"weapons": {"15": {"start_ammo": 200}}, "shots": {"9": {"damage": 30}}})

    def test_refused(self):
        bad = [
            ({"format": 2}, {}),
            ({"format": 1}, {"weapons": {"89": {"start_ammo": 1}}}),
            ({"format": 1}, {"weapons": {"1": {"nothing": 1}}}),
            ({"format": 1}, {"shots": {"1": {"damage": 256}}}),
            ({"format": 1}, {"shots": {"1": {"damage": 1.5}}}),
            ({"format": 1}, {"shots": {"1": {"child_shot": 2}, "2": {"child_shot": 1}}}),
            ({"format": 1}, {"shots": {"3": {"child_shot": 3}}}),
        ]
        for manifest, numbers in bad:
            with self.assertRaises(ValueError):
                t.check(manifest, numbers)


if __name__ == "__main__":
    unittest.main()
