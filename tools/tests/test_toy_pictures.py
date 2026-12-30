"""Each toy has a picture of ours (game/hud/hd_items.cpp), and one of its kind (values/toys.txt)."""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
VEHICLE, BUDDY = 1, 3
TURRETS = 30, 45                         # the first and the last in vehicles.txt
HEADS = {"ninja", "robot", "medic", "icedbuddy"}   # and those in the team's colour, which begin with @


class ToyPictures(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        source = (ROOT / "game/hud/hd_items.cpp").read_text(encoding="utf-8")
        table = source.split("const Toy k_toys[] = {")[1].split("};")[0]
        rows = re.findall(r'\{(\d+), "([^"]+)", (?:true|false)\}', table)
        cls.pictures = {int(toy): picture for toy, picture in rows}
        cls.rows = len(rows)
        cls.drawn = set(re.findall(r'^    \{"(\w+)", \{', source, re.M))
        cls.heads = set(re.findall(r'!strcmp\(kind, "(@\w+)"\)', source)) | {"@infantry"} | HEADS
        toys = (ROOT / "values/toys.txt").read_text(encoding="utf-8")
        cls.kinds = {int(toy): (int(kind), int(number)) for toy, kind, number in re.findall(r"^\[(\d+)\].*\nkind (\d+)\nnumber (\d+)", toys, re.M)}

    def test_each_toy_has_one_that_is_drawn(self):
        self.assertEqual(sorted(self.pictures), sorted(self.kinds))
        self.assertEqual(self.rows, len(self.pictures))
        self.assertEqual(set(self.pictures.values()) - self.drawn - self.heads, set())

    def test_heads_are_the_buddies_and_only_theirs(self):
        for toy, picture in self.pictures.items():
            self.assertEqual(picture in self.heads, self.kinds[toy][0] == BUDDY, (toy, picture))

    def test_turrets_are_the_turrets_and_only_theirs(self):
        for toy, picture in self.pictures.items():
            kind, number = self.kinds[toy]
            self.assertEqual(picture.endswith("turret"), kind == VEHICLE and TURRETS[0] <= number <= TURRETS[1], (toy, picture))


if __name__ == "__main__":
    unittest.main()
