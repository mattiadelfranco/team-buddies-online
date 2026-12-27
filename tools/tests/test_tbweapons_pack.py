import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))
import tbweapons_pack as t


class CheckTest(unittest.TestCase):
    def test_good_set(self):
        t.check({"format": 1, "name": "x"}, {"weapons": {"15": {"start_ammo": 200, "hd_colors": {"DE2A1E": "1e6bde"}, "hd_models": {"0563BC16": "AAEC"}}}, "shots": {"9": {"damage": 30}},
                                              "toys": {"45": {"weapon": 29, "icon": 39, "name_en": "CROSSBOW", "name_it": "BALESTRA"}}})

    def test_refused(self):
        bad = [
            ({"format": 2}, {}),
            ({"format": 1}, {"weapons": {"89": {"start_ammo": 1}}}),
            ({"format": 1}, {"weapons": {"1": {"nothing": 1}}}),
            ({"format": 1}, {"weapons": {"1": {"hd_colors": {"red": "1E6BDE"}}}}),
            ({"format": 1}, {"weapons": {"1": {"hd_colors": {"DE2A1E": 255}}}}),
            ({"format": 1}, {"weapons": {"1": {"hd_colors": {"%06X" % n: "000000" for n in range(33)}}}}),
            ({"format": 1}, {"shots": {"1": {"hd_colors": {"DE2A1E": "1E6BDE"}}}}),
            ({"format": 1}, {"weapons": {"1": {"hd_models": {"0563BC16": "not base64!"}}}}),
            ({"format": 1}, {"weapons": {"1": {"hd_models": {"bazooka": "AAEC"}}}}),
            ({"format": 1}, {"weapons": {"1": {"hd_models": {"0563BC16": "A" * 4 * 22000}}}}),
            ({"format": 1}, {"shots": {"1": {"damage": 256}}}),
            ({"format": 1}, {"shots": {"1": {"damage": 1.5}}}),
            ({"format": 1}, {"shots": {"1": {"child_shot": 2}, "2": {"child_shot": 1}}}),
            ({"format": 1}, {"shots": {"3": {"child_shot": 3}}}),
            ({"format": 1}, {"toys": {"180": {"weapon": 1}}}),
            ({"format": 1}, {"toys": {"45": {"weapon": 89}}}),
            ({"format": 1}, {"toys": {"45": {"name_en": "A NAME TOO LONG FOR THE GAME!"}}}),
            ({"format": 1}, {"toys": {"45": {"name_fr": "ARBALETE"}}}),
        ]
        for manifest, numbers in bad:
            with self.assertRaises(ValueError):
                t.check(manifest, numbers)


if __name__ == "__main__":
    unittest.main()
