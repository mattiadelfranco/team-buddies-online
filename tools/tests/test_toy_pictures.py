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
        rows = re.findall(r'\{(\d+), "([^"]+)", (true|false)\}', table)
        cls.pictures = {int(toy): picture for toy, picture, _ in rows}
        cls.upgrades = {int(toy) for toy, _, upgrade in rows if upgrade == "true"}
        cls.rows = len(rows)
        cls.drawn = set(re.findall(r'^    \{"(\w+)", \{', source, re.M))
        cls.heads = set(re.findall(r'!strcmp\(kind, "(@\w+)"\)', source)) | {"@infantry"} | HEADS
        toys = (ROOT / "values/toys.txt").read_text(encoding="utf-8")   # a power-up of number 255 is none: a weapon set's new toy has that number
        cls.kinds = {int(toy): (int(kind), int(number)) for toy, kind, number in re.findall(r"^\[(\d+)\].*\nkind (\d+)\nnumber (\d+)", toys, re.M) if (kind, number) != ("0", "255")}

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

    def test_a_better_one_has_a_plain_one_of_its_kind_and_is_the_only_one_of_it(self):
        for toy in self.upgrades:
            plain = [t for t, picture in self.pictures.items() if picture == self.pictures[toy] and t not in self.upgrades]
            self.assertTrue(plain, (toy, self.pictures[toy]))
            self.assertEqual(self.kinds[plain[0]][0], self.kinds[toy][0], (toy, self.pictures[toy], plain))
        self.assertEqual(len({self.pictures[toy] for toy in self.upgrades}), len(self.upgrades))


if __name__ == "__main__":
    unittest.main()
