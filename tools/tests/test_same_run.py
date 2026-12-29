"""Tests of tools/same_run.py: reading a file of fingerprints and telling a passing difference from one that stays."""
import contextlib, io, os, struct, sys, tempfile, unittest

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

    def test_monkey_tape(self):
        tape = same_run.monkey_tape(7, 500)
        self.assertEqual(tape, same_run.monkey_tape(7, 500))
        self.assertNotEqual(tape, same_run.monkey_tape(8, 500))
        lines = tape.splitlines()
        self.assertEqual(lines[0], "TBPADS1")
        last = 0
        for line in lines[1:]:
            step, frames, pad, on, buttons = line.split()[:5]
            self.assertEqual((frames, pad, on), ("1", "0", "1"))  # a frame after the step: never on the step's own
            self.assertEqual(int(buttons, 16) & 0x000F, 0)  # no START, no SELECT
            self.assertGreater(int(step), 0)  # the game plays a file from the first step of the rules on
            self.assertGreaterEqual(int(step), last)
            last = int(step)
        self.assertLess(last, 500)

    def test_tape_battle(self):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "tape.txt")
            with open(path, "w") as f:
                f.write("TBPADS1\nbattle players=2 map=17\n0 0 0 1 0000 80 80 80 80\n")
            self.assertEqual(same_run.tape_battle(path), "players=2 map=17")
            with open(path, "w") as f:
                f.write("TBPADS1\nbattle\n0 0 0 1 0000 80 80 80 80\n")
            self.assertIsNone(same_run.tape_battle(path))

    def test_replayed(self):
        a = steps([[k] for k in range(20)])
        b = steps([[k] for k in range(12)] + [[k] for k in range(8, 16)])   # snapshot at 8, back 4 steps later
        once, twice, from_a, from_b = same_run.replayed(a, b, 8, 4)
        self.assertEqual((from_a, from_b), (8, 12))
        self.assertEqual(same_run.compare(once, twice, 5)[:2], (8, None))
        with self.assertRaises(RuntimeError):
            same_run.replayed(a, b[:12], 8, 4)

    def test_carried_on(self):
        a = steps([[k] for k in range(20)])
        b = steps([[k] for k in range(3)] + [[k] for k in range(8, 16)])   # a's snapshot of step 8, back at b's step 3
        from_step, from_at, from_a, from_b = same_run.carried_on(a, b, 8, 3)
        self.assertEqual((from_a, from_b), (8, 3))
        self.assertEqual(same_run.compare(from_step, from_at, 5)[:2], (8, None))
        with self.assertRaises(RuntimeError):
            same_run.carried_on(a, b[:3], 8, 3)

    def test_not_started(self):
        with tempfile.TemporaryDirectory() as folder:
            log = os.path.join(folder, "log.txt")
            with open(log, "w") as f:
                f.write("rewrite: families 004 run as the port's own code (TB_OURS)\n")
            self.assertIsNone(same_run.not_started(log))
            with open(log, "a") as f:
                f.write("weapons: a battle with a weapon set needs the HD graphics, which are off: not started\n")
            self.assertIn("HD graphics", same_run.not_started(log))
            with open(log, "w") as f:
                f.write("quick battle: no custom level me.big: the first map instead\n")
            self.assertIn("me.big", same_run.not_started(log))
            self.assertIsNone(same_run.not_started(os.path.join(folder, "none.txt")))

    def test_parse_skip(self):
        self.assertEqual(same_run.parse_skip(["80012000-80013000"]), [(0x80012000, 0x80013000)])

    def test_one_game_against_itself_is_refused(self):
        with tempfile.TemporaryDirectory() as folder:
            games = [os.path.join(folder, name) for name in "ab"]
            for game in games:
                with open(game, "wb") as f:
                    f.write(b"the same program")
            told = io.StringIO()
            with contextlib.redirect_stderr(told), self.assertRaises(SystemExit) as refused:
                same_run.main(games + ["disc.cue"])
            self.assertEqual(refused.exception.code, 2)
            self.assertIn("one and the same", told.getvalue())


if __name__ == "__main__":
    unittest.main()
