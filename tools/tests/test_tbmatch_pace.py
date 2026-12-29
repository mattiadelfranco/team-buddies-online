"""server/tbmatch.cpp's clock: a game says how long its frames last (REF_OWN_TICK), one that doesn't gets the old pace."""
import struct
import time
import unittest

from test_tbmatch_seats import KEEP, OK, OPEN, OWN_TICK, TICK, Battles

EUROPEAN_FRAME = 20100       # GAME_FRAME_US, game/console/psx.h
SECONDS = 4


class Pace(Battles):
    def scene_a_session_keeps_the_pace_its_game_asked_for(self):
        ours, old = self.battle(tick=EUROPEAN_FRAME), self.battle()     # side by side on one server
        self.run_for(ours + old, 1)              # the first ones catch up what they missed while the others began
        first = [g[0].need for g in (ours, old)]
        since = time.monotonic()
        self.run_for(ours + old, SECONDS)
        seconds = time.monotonic() - since
        for g, begun, frame in zip((ours, old), first, (EUROPEAN_FRAME, TICK)):
            self.assertAlmostEqual((g[0].need - begun) / seconds, 1e6 / frame, delta=1.5)
            self.same(*g)

    def scene_asked_again_the_answer_is_the_pace_the_session_has(self):
        a, b = self.battle(tick=EUROPEAN_FRAME)
        a.ok = None
        a.referee(bytes([OPEN, 2, KEEP]))
        self.run_for([a, b], 0.3)
        self.assertEqual(a.ok, struct.pack("<BBIB", OK, 2, EUROPEAN_FRAME, KEEP))

    def scene_a_pace_that_is_none_is_not_answered(self):
        a, b = self.battle()
        a.ok = None
        for tick in (0, 9999, 40001, 0xFFFFFFFF):
            a.referee(bytes([OPEN, 2, KEEP | OWN_TICK]) + struct.pack("<I", tick))
        a.referee(bytes([OPEN, 2, KEEP | OWN_TICK]))                                # says it has a pace, and has none
        a.referee(bytes([OPEN, 2, KEEP]) + struct.pack("<I", EUROPEAN_FRAME))       # and the other way round
        self.run_for([a, b], 0.3)
        self.assertIsNone(a.ok)


if __name__ == "__main__":
    unittest.main()
