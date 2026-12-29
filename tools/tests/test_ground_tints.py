"""The tables of the ground's colours (shared/ground): each is searched by halves, so its rows have to be in order, each picture once."""
import re
import unittest
from pathlib import Path

GROUND = Path(__file__).resolve().parents[2] / "shared" / "ground"
ROW = re.compile(r"^\{0x([0-9A-F]{16})ull, 0x([0-9A-F]{16})ull, ")


class GroundTints(unittest.TestCase):
    def rows(self, name):
        lines = [line for line in (GROUND / name).read_text(encoding="utf-8").splitlines() if not line.startswith("//")]
        keys = [ROW.match(line) for line in lines]
        self.assertTrue(lines and all(keys), name)
        return [(int(key[1], 16), int(key[2], 16)) for key in keys]

    def test_rows_are_in_order_and_each_picture_is_there_once(self):
        for name in ("tile_tints.inc", "neon_tints.inc"):
            rows = self.rows(name)
            self.assertEqual(rows, sorted(set(rows)), name)

    def test_each_tint_has_a_name_and_colours_of_its_own(self):
        tints = re.findall(r"TINT\((\w+), (\d+), (\d+), (\d+)\)", (GROUND / "tints.inc").read_text(encoding="utf-8"))
        self.assertEqual(len({name for name, *_ in tints}), len(tints))
        self.assertEqual(len({tuple(colour) for _, *colour in tints}), len(tints))
        self.assertTrue(all(int(part) <= 255 for _, *colour in tints for part in colour))


if __name__ == "__main__":
    unittest.main()
