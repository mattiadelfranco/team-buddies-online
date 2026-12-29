"""tools/battle_tables.py and game/data/table_texts.*: the game makes of the texts the tables they were written from, and refuses wrong ones."""
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")
sys.path.insert(0, os.path.join(ROOT, "tools"))
import battle_tables  # noqa: E402

CXX = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")


def ints(*numbers):
    return struct.pack("<%di" % len(numbers), *numbers)


SENSES = ints(3, 3, 2) + ints(0, 0, 50, -100, 7, 8) + ints(0, 2) + ints(0, 45, 2, 1, 1001, 2, 2, 12, 1)
ORDERS = ints(2, 3) + ints(5, 6, 7) + ints(4, 1, 3, 2000, 9, 30, 5, 2, 0, -1, 0, 0)
MIND, OTHER_MIND, NO_MIND = ints(2, 3) + ints(1, 2, 3, 4, 5, 6, 7, 8, -1) + ints(0, 2, 1, 1), ints(1, 0) + ints(0, 0), ints(0, 0)
MINDS = [("ball", [("A.BIN", MIND)]), ("map 0", [("A.BIN", OTHER_MIND), ("B.BIN", MIND)]), ("map 7", [("A.BIN", NO_MIND), ("B.BIN", MIND)])]
SCENERY = (ints(0, 2, 3) + b"TREE1".ljust(32, b"\0") + ints(1, 100, 4000, 2, 0, 50, 0, -1) + b"ROCK".ljust(32, b"\0") + ints(0, 5, 0, 1, 2, 0, 9, 3)
           + ints(62, 1, 63, 2, 64, 3))
FIRST_UNITS = ints(2, 3) + ints(1, 0, 2, 1) + ints(1, 0, 2, 1, 0, 3) + ints(1, -1, -1, 0, 2, 5, -1, 1, 3, -1, 7, 0)
BATTLES = struct.pack("<2H", 0, 3) + struct.pack("<6H", 2, 4, 0, 6, 1, 6) + struct.pack("<2BH2BH2BH", 4, 1, 9, 2, 3, 10, 6, 2, 53)
TEXTS = {
    "senses.txt": battle_tables.senses(SENSES, "Senses."),
    "orders.txt": battle_tables.orders(ORDERS),
    "minds.txt": battle_tables.minds(MINDS),
    "scenery.txt": battle_tables.scenery(SCENERY),
    "first_units.txt": battle_tables.first_units(FIRST_UNITS),
    "battles.txt": battle_tables.battles(BATTLES),
}


@unittest.skipUnless(CXX and os.name == "posix", "needs a C++ compiler")
class BattleTables(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.work = tempfile.TemporaryDirectory()
        cls.program = os.path.join(cls.work.name, "battle_tables_check")
        subprocess.run([CXX, "-std=c++17", "-O1", "-Wall", "-I", ROOT, os.path.join(HERE, "battle_tables_check.cpp"),
                        *(os.path.join(ROOT, "game", "data", name) for name in ("table_texts.cpp", "text_file.cpp")), "-o", cls.program], check=True)

    @classmethod
    def tearDownClass(cls):
        cls.work.cleanup()

    def make(self, **changes):
        """-> whether the texts were taken, what was said, and the tables"""
        with tempfile.TemporaryDirectory() as texts, tempfile.TemporaryDirectory() as made:
            for name, text in {**TEXTS, **{name + ".txt": text for name, text in changes.items()}}.items():
                with open(os.path.join(texts, name), "w", encoding="ascii") as out:
                    out.write(text)
            done = subprocess.run([self.program, texts, made], stdout=subprocess.PIPE, text=True)
            tables = {}
            for name in os.listdir(made):
                with open(os.path.join(made, name), "rb") as table:
                    tables[name] = table.read()
            return done.returncode == 0, done.stdout, tables

    def test_the_same_tables_again(self):
        taken, said, tables = self.make()
        self.assertTrue(taken, said)
        minds = {"%s.%d.%s" % (called, i, name): data for called, parts in MINDS for i, (name, data) in enumerate(parts)}
        self.assertEqual(tables, {"senses": SENSES, "orders": ORDERS, "scenery": SCENERY, "first_units": FIRST_UNITS, **minds})
        self.assertEqual(said.splitlines(), ["0 1 4 9", "0 3 2 10", "2 2 6 53"])

    def test_wrong_texts(self):
        for name, text, why in (("senses", "TBSENSES 1\n1 asks 3\n", "in order"), ("senses", "TBSENSES 1\n0 asks 3 1/2/3\n", "2 numbers"),
                                ("senses", "TBSENSES 1\n0 knows 3 1/2\n", "asks or joins"), ("orders", "TBORDERS 1\n1 2 3\n", "too soon"),
                                ("orders", "", "TBORDERS"), ("minds", "TBMINDS 1\nstate 1\n", "before the first mind"),
                                ("minds", "TBMINDS 1\nmind 0\nball\ntype A.BIN 1\n", "whole number"), ("minds", "TBMINDS 1\nthing 1\n", "thing"),
                                ("scenery", "TBSCENERY 1\nTREE 1 2 3 4 5 x\n", "whole number"), ("first_units", "TBFIRSTUNITS 1\nteam 1/2/3/4\n", "before the first row"),
                                ("battles", "TBBATTLES 1\n0 1/2\n", "3 numbers")):
            taken, said, _ = self.make(**{name: text})
            self.assertFalse(taken, name)
            self.assertIn(why, said)


if __name__ == "__main__":
    unittest.main()
