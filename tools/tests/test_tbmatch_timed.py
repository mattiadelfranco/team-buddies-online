"""server/tbmatch.cpp's inputs that say which frame they are for (REF_TIMED), which a game with rollback sends."""
import unittest

from test_tbmatch_seats import HERE, KEEP, Battles, Player

TIMED_INPUTS, TIMED = 2, 2   # RefOpenFlags, RefInFlags
FIRST_BUTTON = 1000          # so that a pad says which frame it was made for


class Ahead(Player):
    """A game that runs `lead` frames ahead of the newest decided one. The buttons of its input for a frame are that
    frame's number (and FIRST_BUTTON), so a decided frame shows which input the server took for it."""

    lead = 10
    timed = True

    def inputs(self):
        if not self.timed:
            return super().inputs()
        newest = self.need + self.lead
        return TIMED, newest, [FIRST_BUTTON + newest - 7 + i for i in range(8)]


class Timed(Battles):
    def ahead(self, n=2):
        return self.battle(n, player=Ahead, flags=KEEP | TIMED_INPUTS)

    def pads_since(self, game, player, frame):
        return {f: pad - FIRST_BUTTON for f, pad in game.pads(player).items() if f >= frame}

    def scene_an_input_counts_in_its_own_frame(self):
        a, b = self.ahead()
        start = a.need
        self.run_for([a, b], 1)
        for player in (0, 1):
            taken = self.pads_since(b, player, start)
            self.assertGreater(len(taken), 40)
            self.assertEqual(taken, {f: f for f in taken})
        self.same(a, b)

    def scene_lost_packets_change_nothing(self):
        a, b = self.ahead()
        start = a.need
        a.quiet = True                           # five packets: fewer frames than the next one carries again
        self.run_for([a, b], 0.08)
        a.quiet = False
        self.run_for([a, b], 0.5)
        taken = self.pads_since(b, 0, start)
        self.assertEqual(taken, {f: f for f in taken})

    def scene_an_input_that_comes_late_counts_from_the_next_frame(self):
        a, b = self.ahead()
        a.lead = -3                              # each one is for a frame that was decided before it came
        self.run_for([a, b], 0.3)
        start = a.need
        self.run_for([a, b], 1)
        taken = self.pads_since(b, 0, start)
        self.assertTrue(all(2 <= frame - made_for <= 12 for frame, made_for in taken.items()), taken)
        self.assertFalse([f for f in b.idle(0) if f >= start])   # it is late, not away

    def scene_a_player_whose_inputs_end_is_idle_and_comes_back(self):
        a, b = self.ahead()
        start = b.need
        a.quiet = True
        self.run_for([a, b], 0.6)
        idle = [f for f in b.idle(0) if f >= start]
        self.assertGreater(len(idle), 5)
        last = self.pads_since(b, 0, idle[0] - 15)[idle[0] - 1]
        self.assertEqual(last, idle[0] - 16)     # the last one that came was repeated 15 times
        a.quiet = False
        self.run_for([a, b], 1.5, lambda: a.seats == [HERE, HERE] and a.need - idle[-1] > 60)
        self.assertEqual(self.pads_since(b, 0, b.need - 5), {f: f for f in range(b.need - 5, b.need)})
        self.same(a, b)

    def scene_the_two_kinds_follow_each_other(self):
        a, b = self.ahead()
        a.timed = False                          # a battle is over: as a game without rollback, one after the other
        self.run_for([a, b], 0.5)
        start = b.need
        self.run_for([a, b], 0.5)
        self.assertEqual({pad for f, pad in b.pads(0).items() if f >= start}, {a.pad})
        a.timed = True
        self.run_for([a, b], 0.5)
        start = b.need
        self.run_for([a, b], 0.5)
        self.assertEqual(self.pads_since(b, 0, start), {f: f for f in range(start, b.need)})

    def scene_a_room_that_did_not_ask_takes_none(self):
        a, b = self.battle(player=Ahead, flags=KEEP)
        self.assertFalse(b.ran)                  # not one packet counted: the clock never started


if __name__ == "__main__":
    unittest.main()
