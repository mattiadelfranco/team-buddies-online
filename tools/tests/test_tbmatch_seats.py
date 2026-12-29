"""server/tbmatch.cpp's kept seats (REF_KEEP): players fall silent, come back, are closed and take their seat again, fall out
of step and get the match from another player."""
import concurrent.futures
import os
import random
import socket
import struct
import subprocess
import tempfile
import time
import unittest

import tbmatch_server
from test_tbmatch_history import (BIND, COOKIE, CXX, ERROR, IDENT, JOIN, JOINED, KEY, LEAVE, PRIVATE, RELAY, ROOT, START, Game,
                                  Panel, head, siphash)

REJOIN, SYNC_DATA = 27, 28
OPEN, OK, IN, FRAME, BYE, SEATS, SYNC, STATE = 1, 2, 3, 4, 5, 6, 7, 8
THE_START, THE_MATCH = 1, 2
WANT, WAIT, DONE, FAILED = 1, 2, 3, 4
NO_FRAME = 0xFFFFFFFF
KEEP, LOADING = 1, 1
OWN_TICK, TICK = 4, 16683       # RefOpenFlags; the tick of a game that asks for none
HERE, AWAY, CATCHING, LOST, OUT = 1, 2, 3, 4, 5
F_OUT = 4
HELD = 420          # TBM_REF_KEEP_FRAMES below


class Player(Game):
    """A game in a battle: runs the decided frames one by one, as fast as `speed` a step, and sends an input for each."""

    def __init__(self, *a):
        super().__init__(*a)
        self.s.setblocking(False)
        self.need, self.count, self.speed, self.frames, self.seats, self.out = 0, 0, 5, {}, None, None
        self.quiet = self.loading = self.closed = False
        self.ok, self.ran, self.pad, self.errors = None, [], 0, []
        # the match it is in, as its fingerprint says; what it lacks (REF_SYNC_STATE); how it sends the match, in pieces
        self.world, self.want, self.sync, self.syncs = 1, 0, None, []
        self.pieces, self.piece, self.loss, self.mute, self.cannot = 20, 100, 0, False, False

    def restart(self):                          # the program was closed: all it knows is what it had saved
        self.need, self.count, self.seq, self.frames, self.ran, self.seats = 0, 0, 0, {}, [], None
        self.sync = None

    def closed_long_ago(self):                  # as restart, in a battle whose first frames are no longer held
        self.restart()
        self.need, self.world, self.want = NO_FRAME, 0, THE_START

    def tell(self, state, kind, number=0, need=0):
        self.referee(struct.pack("<BBBBII", STATE, self.slot[0], state, kind, number, need))

    def give(self, member, body):               # SYNC_DATA
        self.seq += 1
        p = head(SYNC_DATA) + self.room + self.slot + bytes([member]) + struct.pack("<I", self.seq)
        if random.random() >= self.loss:
            self.s.send(p + struct.pack("<Q", siphash(self.key, p + bytes(8) + body)) + body)

    def take_sync(self, b):                     # REF_SYNC
        kind, on, sender, to, sender_member, to_member, number, after, rate = struct.unpack("<BBBBBBIIH", b[1:])
        assert rate == 512
        if not on:
            self.sync = None
        elif not self.sync or self.sync["id"] != number:
            self.syncs.append((kind, sender, to))
            mine = sender == self.slot[0]
            self.sync = {"id": number, "kind": kind, "after": after, "mine": mine, "peer": to_member if mine else sender_member,
                         "have": {}, "queue": [], "asked": 0, "frame": None}

    def step_sync(self):
        y, now = self.sync, time.monotonic()
        if not y:
            if self.want:
                self.tell(WANT, self.want)
        elif y["mine"]:
            if self.cannot:
                self.tell(FAILED, y["kind"], y["id"])
            elif not self.mute and (y["kind"] == THE_START or self.need > y["after"]):
                y["frame"] = y["frame"] or self.need
                for i in y["queue"][:6]:
                    self.give(y["peer"], struct.pack("<IIII", i, self.pieces, y["frame"], self.world) + bytes(self.piece))
                del y["queue"][:6]
        elif len(y["have"]) == self.pieces:
            if y["kind"] == THE_START:
                self.tell(DONE, y["kind"], y["id"])
                self.want = THE_MATCH
            else:
                self.need, self.world = y["have"][0]
                self.tell(DONE, y["kind"], y["id"], self.need)
                self.want, self.frames, self.ran = 0, {}, []
            self.sync = None
        elif now - y["asked"] > 0.15:
            y["asked"] = now
            self.give(y["peer"], bytes(i for i in range(self.pieces) if i not in y["have"]))

    def take_data(self, b):                     # SYNC_DATA: a piece, or the pieces that are missing
        y = self.sync
        if y and y["mine"]:
            y["queue"] = list(b)
        elif y:
            i, _, frame, world = struct.unpack_from("<IIII", b)
            y["have"][i] = (frame, world)

    def take(self, p):
        if p[5] == ERROR:
            self.errors.append(p[14])
        if p[5] not in (RELAY, SYNC_DATA) or random.random() < self.loss:
            return
        mac, clear = p[16:24], p[:16] + bytes(8) + p[24:]
        assert struct.pack("<Q", siphash(self.key, clear)) == mac
        b = p[24:]
        if p[5] == SYNC_DATA:
            self.take_data(b)
        elif b[0] == SYNC:
            self.take_sync(b)
        elif b[0] == OK:
            self.ok = b
        elif b[0] == SEATS:
            assert len(b) == 16
            self.seats = list(b[2:2 + b[1]])
        elif b[0] == FRAME:
            count, first = b[1], struct.unpack_from("<I", b, 8)[0]
            if b[3] & F_OUT:
                self.out = b[5]
            for i in range(count):
                self.frames[first + i] = b[104 + 38 * i:142 + 38 * i]

    def step(self):
        while True:
            try:
                p = self.s.recv(2000)
            except (BlockingIOError, ConnectionRefusedError):
                break
            if not self.quiet:
                self.take(p)
        if self.quiet:
            return
        for _ in range(self.speed):
            if self.loading or self.need not in self.frames:
                break
            self.ran.append((self.need, self.frames.pop(self.need)))
            self.need += 1
        self.step_sync()
        self.count += 1
        mark = 0 if self.need == NO_FRAME else self.need // 30 * 30
        flags, newest, pads = self.inputs()
        self.referee(struct.pack("<BBBBIIIHIQ", IN, self.slot[0], len(pads), flags | (LOADING if self.loading else 0), newest,
                                 self.need, int(time.monotonic() * 1000) & 0xFFFFFFFF, 20, mark, self.world if mark else 0) +
                     b"".join(struct.pack("<HBBBB", pad, 128, 128, 128, 128) for pad in pads))

    def inputs(self):                           # RefIn.flags, RefIn.seq and the buttons of the inputs the packet carries
        return 0, self.count, [self.pad] * min(self.count, 8)

    def idle(self, player):                     # the frames it ran in which that player's input was idle
        return [f for f, d in self.ran if d[1] >> player & 1]

    def pads(self, player):
        return {f: struct.unpack_from("<H", d, 2 + 6 * player)[0] for f, d in self.ran}

    def rejoin(self, nonce, key=None, port=None):
        """REJOIN from a new socket; the answer's type (JOINED: with the new key taken), None: no answer."""
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.connect(self.s.getpeername())
        s.settimeout(0.3)
        self.s.close()
        self.s, cookie = s, bytes(8)
        try:
            for _ in range(2):
                p = head(REJOIN) + self.ticket + cookie + self.room + self.slot + struct.pack("<Q", nonce)
                s.send(p + struct.pack("<Q", siphash(key or self.key, p + bytes(8))))
                a = self.until(COOKIE, JOINED, ERROR)
                cookie = a[14:22]
                if a[5] != COOKIE:
                    break
        except socket.timeout:
            return None
        finally:
            s.setblocking(False)
        if a[5] == JOINED:
            assert a[22:26] == self.room and a[26:27] == self.slot
            self.cookie, self.key = cookie, a[32:48]
        return a[5]


@unittest.skipUnless(CXX and os.name == "posix" and os.uname().sysname == "Linux", "tbmatch is built on Linux")
class Battles(unittest.TestCase):
    """Every scene_ is a test of its own, with its own server: they mostly wait, so they run side by side.
    The scenes are in the classes made from this one."""

    def test_scenes(self):
        def play(name):
            result = unittest.TestResult()
            type(self)(name).run(result)
            return result.failures + result.errors

        names = [n for n in dir(self) if n.startswith("scene_")]
        with concurrent.futures.ThreadPoolExecutor(len(names) or 1) as pool:
            bad = [f"{case}\n{trace}" for found in pool.map(play, names) for case, trace in found]
        self.assertFalse(bad, "\n".join(bad))

    @classmethod
    def setUpClass(cls):
        cls.dir = tempfile.TemporaryDirectory()
        cls.exe = os.path.join(cls.dir.name, "tbmatch")
        subprocess.run([CXX, "-std=c++17", "-DTBM_REF_SILENT_MS=700", "-DTBM_REF_KEEP_FRAMES=%d" % HELD, "-DTBM_REF_ALONE_MS=1500",
                        "-o", cls.exe, os.path.join(ROOT, "server", "tbmatch.cpp")], check=True)
        with open(os.path.join(cls.dir.name, "pass.key"), "w") as f:
            f.write(KEY.hex())

    @classmethod
    def tearDownClass(cls):
        cls.dir.cleanup()

    def setUp(self):
        if self._testMethodName == "test_scenes":
            return
        self.port = tbmatch_server.start(self, self.exe, os.path.join(self.dir.name, "pass.key"))

    def battle(self, n=2, keep=True, player=Player, flags=KEEP, tick=None):
        g = [player(self.port, PRIVATE)]
        for _ in range(n - 1):
            g.append(player(self.port, JOIN, g[0].code))
        for i, p in enumerate(g):
            self.addCleanup(lambda p=p: p.s.close())
            p.say(IDENT, struct.pack("<I16s", 11 + i, b"P%d" % i) + bytes(41))
            p.say(BIND)
            p.pad = i + 1
        time.sleep(0.1)
        flags |= OWN_TICK if tick else 0
        g[0].referee(bytes([OPEN, n, flags] if keep else [OPEN, n]) + (struct.pack("<I", tick) if tick else b""))
        g[0].say(START)
        self.run_for(g, 0.5)
        self.assertEqual(g[0].ok, struct.pack("<BBI", OK, n, tick or TICK) + (bytes([flags]) if keep else b""))
        return g

    def run_for(self, players, seconds, until=lambda: False):
        end = time.monotonic() + seconds
        while time.monotonic() < end and not until():
            t = time.monotonic()
            for p in players:
                p.step()
            time.sleep(max(0, t + 0.016 - time.monotonic()))

    def same(self, a, b):                       # both ran the same frames with the same inputs
        both = dict(a.ran).keys() & dict(b.ran).keys()
        self.assertTrue(both)
        self.assertEqual([dict(a.ran)[f] for f in sorted(both)], [dict(b.ran)[f] for f in sorted(both)])


class Seats(Battles):
    def scene_without_the_flag_a_silent_player_is_out_as_before(self):
        a, b = self.battle(keep=False)
        b.quiet = True
        self.run_for([a, b], 1.5)
        b.quiet = False
        self.run_for([a, b], 1.5)
        self.assertEqual((b.out, a.seats), (3, None))
        self.assertTrue(a.ran[-1][1][0] & 2)

    def scene_a_short_silence_is_caught_up(self):
        a, b = self.battle()
        self.assertEqual(a.seats, [HERE, HERE])
        b.quiet = True
        self.run_for([a, b], 2.5)
        self.assertEqual(a.seats, [HERE, AWAY])
        gap = a.need - b.need
        self.assertGreater(gap, 100)
        b.quiet, b.seats = False, None
        self.run_for([a, b], 4, lambda: b.seats == [HERE, HERE])
        self.assertEqual(b.seats, [HERE, HERE])
        self.run_for([a, b], 0.5)
        self.assertEqual([f for f, _ in b.ran], list(range(b.need)))    # every frame, in order
        self.same(a, b)
        self.assertGreater(len(a.idle(1)), gap - 40)
        self.assertEqual(a.pads(1)[a.need - 1], 2)                       # its inputs count again
        self.assertEqual((a.out, b.out, a.ran[-1][1][0]), (None, None, 0))

    def scene_a_silence_longer_than_the_frames_held_keeps_the_seat(self):
        a, b = self.battle()
        b.quiet = True
        self.run_for([a, b], HELD / 60 + 1.5)
        b.quiet = False
        self.run_for([a, b], 1)
        self.assertEqual((b.seats, b.out), ([HERE, LOST], None))

    def scene_a_closed_game_takes_its_seat_back(self):
        a, b, c = self.battle(3)
        b.quiet = True
        self.run_for([a, b, c], 1)
        old = b.key
        b.restart()
        self.assertEqual(b.rejoin(77), JOINED)
        new = b.key
        self.assertNotEqual(old, new)
        self.assertEqual(b.rejoin(77, old), JOINED)                      # JOINED was lost: the same answer
        self.assertEqual(b.key, new)
        self.assertEqual(b.rejoin(78, old), JOINED)                      # closed again before it used the new key
        self.assertNotEqual(b.key, new)
        b.quiet = False
        b.say(BIND)
        self.run_for([a, b, c], 5, lambda: b.seats == [HERE] * 3)         # a young battle: from its first frame
        self.assertEqual(b.seats, [HERE] * 3)
        self.run_for([a, b, c], 0.5)
        self.same(a, b)
        self.assertEqual([f for f, _ in b.ran], list(range(b.need)))
        self.assertEqual(c.pads(1)[c.need - 1], 2)
        self.assertIsNone(b.rejoin(79, old))                             # that key is no good any more
        panel = Panel(self.port)
        self.addCleanup(panel.close)
        self.assertEqual([w[3:] for w in panel.ask()[1]["who"]], [(0, False)] * 3)   # nobody left, for the history

    def scene_who_may_not_come_back(self):
        a, b, c = self.battle(3)
        self.assertIsNone(b.rejoin(5, bytes(16)))                        # another key: no answer
        ticket, b.ticket = b.ticket, bytes(range(8))
        self.assertEqual(b.rejoin(5), ERROR)
        b.ticket = ticket
        b.referee(bytes([BYE, 1]))                                       # (from another address: not taken)
        c.say(LEAVE)
        self.run_for([a], 0.3)
        self.assertEqual(a.seats[2], OUT)
        self.assertTrue(a.ran[-1][1][0] & 4)
        self.assertEqual(c.rejoin(6), ERROR)
        self.assertEqual(b.rejoin(7), JOINED)
        b.say(BIND)
        time.sleep(0.05)
        b.restart()
        self.run_for([a, b], 0.5)
        b.referee(bytes([BYE, 1]))
        self.run_for([a], 0.3)
        self.assertEqual(a.seats, [HERE, OUT, OUT])
        self.assertEqual(b.rejoin(8), ERROR)

    def scene_a_room_without_the_flag_takes_nobody_back(self):
        _, b = self.battle(keep=False)
        self.assertEqual(b.rejoin(5), ERROR)

    def scene_the_clock_waits_while_nobody_is_heard(self):
        a, b = self.battle()
        a.quiet = b.quiet = True
        self.run_for([a, b], 3)
        a.quiet = b.quiet = False
        a.seats = b.seats = None
        self.run_for([a, b], 3, lambda: a.seats == b.seats == [HERE, HERE])
        self.assertEqual((a.seats, b.seats), ([HERE, HERE], [HERE, HERE]))
        self.assertLess(a.need, 60 * 4.5)                                # it stood for a second of the three at least
        self.same(a, b)

    def scene_nobody_comes_back(self):
        a, b = self.battle()
        a.quiet = b.quiet = True
        self.run_for([a, b], 4.5)                                        # 2 s until the clock stands, 1.5 s more
        a.quiet, a.seats, at = False, None, a.need
        self.run_for([a], 1)
        self.assertEqual((a.seats, a.need), (None, at))                  # the battle is over: no answer
        self.assertEqual(a.rejoin(9), ERROR)

    def level(self, g, seconds=6):             # until all of them play again
        for p in g:
            p.seats = None
        self.run_for(g, seconds, lambda: all(p.seats == [HERE] * len(g) for p in g))
        self.assertEqual([p.seats for p in g], [[HERE] * len(g)] * len(g))
        self.run_for(g, 0.7)
        self.assertEqual({p.world for p in g}, {1})
        for p in g[1:]:
            self.same(g[0], p)
            self.assertEqual(g[0].pads(p.slot[0])[g[0].need - 1], p.pad)

    def apart(self, g, p, world=9):            # p's game differs, until the server says so
        p.world, p.want, p.seats = world, THE_MATCH, None
        self.run_for(g, 3, lambda: p.syncs or p.out)

    def scene_a_desync_of_two(self):
        a, b = g = self.battle()
        self.apart(g, b)
        self.level(g)
        self.assertEqual((a.syncs, b.syncs), ([(THE_MATCH, 0, 1)], [(THE_MATCH, 0, 1)]))
        self.assertEqual((a.out, b.out), (None, None))

    def scene_a_desync_where_the_majority_is_right(self):
        a, b, c = g = self.battle(3)
        self.apart(g, a)                                                 # the host is the one outside
        self.level(g)
        self.assertEqual([y[2] for y in a.syncs], [0])

    def scene_a_player_who_always_differs_is_out(self):
        a, b = g = self.battle()
        for _ in range(3):
            b.syncs = []
            self.apart(g, b)
            self.level(g)
        b.syncs = []
        self.apart(g, b)
        self.assertEqual((b.syncs, b.out), ([], 7))

    def scene_a_game_closed_long_ago_gets_the_match(self):
        a, b, c = g = self.battle(3)
        b.quiet = True
        self.run_for(g, HELD / 60 + 0.5)
        b.closed_long_ago()
        b.quiet = False
        self.assertEqual(b.rejoin(5), JOINED)
        b.say(BIND)
        time.sleep(0.05)
        self.level(g)
        self.assertEqual([y[0] for y in b.syncs], [THE_START, THE_MATCH])

    def scene_the_only_one_with_the_match_is_slower_than_the_clock(self):
        a, b = g = self.battle()
        a.quiet = True
        self.run_for(g, 2)
        a.quiet, a.speed = False, 1                                      # at most as fast as the clock: it stays behind
        self.run_for(g, 1)
        self.assertEqual(b.seats, [CATCHING, HERE])
        b.closed_long_ago()
        self.assertEqual(b.rejoin(5), JOINED)
        b.say(BIND)
        time.sleep(0.05)
        self.run_for(g, 8, lambda: b.world == 1)
        self.assertEqual([y[0] for y in b.syncs], [THE_START, THE_MATCH])
        self.assertEqual((b.world, a.out, b.out), (1, None, None))
        a.speed = 5
        self.level(g)

    def scene_the_sender_can_t_or_drops_out(self):
        a, b, c, d = g = self.battle(4)
        a.cannot = b.mute = True
        self.apart(g, d)
        self.run_for(g, 8, lambda: d.world == 1)
        self.assertEqual(d.world, 1)
        self.assertEqual(d.syncs[-1], (THE_MATCH, 2, 3))
        self.level(g)

    def scene_lost_packets_and_inputs_meanwhile(self):
        a, b = g = self.battle()
        a.pieces, a.piece, a.speed = 180, 1000, 5
        b.pieces = a.pieces
        a.loss = b.loss = 0.05
        self.apart(g, b)
        at = a.need
        self.run_for(g, 10, lambda: b.world == 1)
        self.assertEqual(b.world, 1)
        self.assertLess(len([f for f in a.idle(0) if f >= at]), 5)      # the sender goes on playing
        self.level(g)

    def scene_nobody_sends_data_without_a_sync(self):
        a, b = g = self.battle()
        b.take_data = lambda _: self.fail("it came through")
        a.give(1, b"x" * 50)
        self.run_for(g, 0.3)

    def scene_a_load_that_lasts_does_not_stop_the_others_for_ever(self):
        a, b = self.battle()
        b.loading = True
        self.run_for([a, b], 0.5)
        at = a.need
        self.run_for([a, b], 0.5)
        self.assertEqual(a.need, at)                                     # held, as before
        b.loading = False
        self.run_for([a, b], 0.5)
        self.assertGreater(a.need, at)
        self.assertEqual(a.seats, [HERE, HERE])


if __name__ == "__main__":
    unittest.main()
