"""tools/splinter_colours.py: what a drawing shows most of, and the table that the battles have."""
import os
import re
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import splinter_colours
from shapes import palette, solid

AS_IT_IS = {"mesh": 7, "at": (0, 0, 0), "turn": ((1, 0, 0), (0, 1, 0), (0, 0, 1))}


class SplinterColours(unittest.TestCase):
    def test_what_is_seen_most_comes_first(self):
        small = solid.block(palette.STEEL, (0, 20), (0, 20), (0, 20), 2)
        large = solid.block(palette.SHOT_PAINT, (0, 200), (0, 200), (0, 200), 2)     # in a team's colour
        record, _ = solid.packed([small, large], AS_IT_IS)
        steel = palette.STEEL.rgb[0] << 16 | palette.STEEL.rgb[1] << 8 | palette.STEEL.rgb[2]
        self.assertEqual(splinter_colours.most_of(splinter_colours.shown_by(record)), [splinter_colours.TEAMS, steel] * 2)

    def test_the_table_can_be_searched(self):
        with open(splinter_colours.TABLE, encoding="utf-8") as f:
            shapes = [int(number, 16) for number in re.findall(r"^\{(0x\w{8}),", f.read(), re.M)]
        self.assertGreater(len(shapes), 100)
        self.assertEqual(shapes, sorted(set(shapes)))


if __name__ == "__main__":
    unittest.main()
