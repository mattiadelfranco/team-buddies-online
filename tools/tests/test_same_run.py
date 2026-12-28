"""Tests of tools/same_run.py: reading a file of fingerprints and telling a passing difference from one that stays."""
import os, struct, sys, tempfile, unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import same_run


def steps(rows):
    return [(k, 600 + 2 * k, tuple(r), 0x80EFFF00) for k, r in enumerate(rows)]


class SameRun(unittest.TestCase):
    def test_same(self):
        a = steps([[1, 2, 3]] * 10)
        self.assertEqual(same_run.compare(a, a, 5), (10, None, [], 0))

    def test_shorter_run(self):
        a, b = steps([[1, 2]] * 10), steps([[1, 2]] * 7)
        self.assertEqual(same_run.compare(a, b, 5), (7, None, [], 0))

    def test_passing_difference(self):
        a = steps([[1, 2, 3]] * 10)
        b = steps([[1, 2, 3], [1, 9, 3], [1, 9, 3]] + [[1, 2, 3]] * 7)
        self.assertEqual(same_run.compare(a, b, 5), (10, None, [], 1))

    def test_lasting_difference(self):
        a = steps([[1, 2, 3]] * 20)
        b = steps([[1, 2, 3]] * 4 + [[1, 2, 8]] * 16)
        n, first, blocks, passing = same_run.compare(a, b, 5)
        self.assertEqual((n, first, blocks, passing), (20, 4, [2], 0))

    def test_difference_at_the_end(self):
        a = steps([[1, 2, 3]] * 10)
        b = steps([[1, 2, 3]] * 8 + [[7, 2, 3]] * 2)
        self.assertEqual(same_run.compare(a, b, 5)[1:3], (8, [0]))

    def test_spreading_difference(self):
        a = steps([[1, 2, 3]] * 20)
        b = steps([[1, 2, 3]] * 3 + [[1, 5, 3]] * 2 + [[4, 5, 3]] * 15)
        n, first, blocks, passing = same_run.compare(a, b, 5)
        self.assertEqual((first, blocks), (3, [0, 1]))

    def test_read_bench(self):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "bench.bin")
            with open(path, "wb") as f:
                f.write(b"TBBENCH1" + struct.pack("<II", 65536, 2))
                f.write(struct.pack("<IIIIQQ", 0, 599, 0x80EFFF00, 0, 11, 12))
                f.write(struct.pack("<IIIIQQ", 1, 601, 0x80EFFE00, 0, 13, 14))
                f.write(b"\x00" * 5)  # a step cut short by the game's end is left out
            self.assertEqual(same_run.read_bench(path), (65536, [(0, 599, (11, 12), 0x80EFFF00), (1, 601, (13, 14), 0x80EFFE00)]))
            with open(path, "wb") as f:
                f.write(b"something else")
            with self.assertRaises(ValueError):
                same_run.read_bench(path)

    def test_ranges(self):
        a = bytearray(64)
        b = bytearray(64)
        b[4] = b[9] = b[40] = 1
        b[20] = 1  # skipped
        self.assertEqual(same_run.ranges(a, b, [(0x80000014, 0x80000018)], gap=8),
                         [(0x80000004, 0x8000000C), (0x80000028, 0x8000002C)])

    def test_parse_skip(self):
        self.assertEqual(same_run.parse_skip(["80012000-80013000"]), [(0x80012000, 0x80013000)])


if __name__ == "__main__":
    unittest.main()
