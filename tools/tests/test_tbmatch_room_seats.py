"""server/tbmatch.cpp's SEATS: what a room's host says of its map's bases, in the room list and for who looks for a match."""
import os
import struct
import subprocess
import tempfile
import time
import unittest

import tbmatch_server
from test_tbmatch_history import COOKIE, CXX, ERROR, FIND, JOIN, JOINED, QUICK, ROOT, Game, Udp, head

SEATS, ROOMS_SEATS, LIST_SEATS = 35, 36, 37
ROOM_FULL = 3


class RoomSeats(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.dir = tempfile.TemporaryDirectory()
        cls.exe = os.path.join(cls.dir.name, "tbmatch")
        subprocess.run([CXX, "-std=c++17", "-o", cls.exe, os.path.join(ROOT, "server", "tbmatch.cpp")], check=True)

    @classmethod
    def tearDownClass(cls):
        cls.dir.cleanup()

    def setUp(self):
        self.port = tbmatch_server.start(self, self.exe, os.path.join(self.dir.name, "none.key"))

    def open(self, kind, *a):
        x = kind(self.port, *a)
        self.addCleanup(x.close)
        return x

    def say(self, game, players, bases, computers):
        game.say(SEATS, bytes([players, bases, computers]))
        time.sleep(0.1)

    def listed(self):
        asker, cookie = self.open(Udp), bytes(8)
        for _ in range(2):
            asker.s.send(head(LIST_SEATS) + b"ticket!!" + cookie + struct.pack("<QQ72x", 1, 2))
            p = asker.until(COOKIE, ROOMS_SEATS)
            cookie = p[14:22]
        self.assertEqual(len(p), 15 + 12 * 8)
        return {p[15 + 8 * i:20 + 8 * i]: tuple(p[20 + 8 * i:23 + 8 * i]) for i in range(p[14])}

    def answer_to_join(self, code):
        who, ticket, cookie = self.open(Udp), os.urandom(8), bytes(8)
        for _ in range(2):
            who.s.send(head(FIND) + ticket + cookie + struct.pack("<B5sQQ6x", JOIN, code, 1, 2))
            p = who.until(COOKIE, JOINED, ERROR)
            cookie = p[14:22]
        return p

    def test_the_list_says_what_the_host_said(self):
        host = self.open(Game, QUICK)
        self.assertEqual(self.listed(), {host.code: (0, 0, 0)})   # an older game never says it
        self.say(host, 6, 4, 2)
        self.assertEqual(self.listed(), {host.code: (6, 4, 2)})
        guest = self.open(Game, JOIN, host.code)
        self.say(guest, 6, 12, 9)                                 # the host's word alone counts
        self.assertEqual(self.listed(), {host.code: (6, 4, 2)})

    def test_quick_match_looks_for_a_base(self):
        host = self.open(Game, QUICK)
        self.say(host, 6, 2, 0)
        self.assertEqual(self.open(Game, QUICK).code, host.code)
        other = self.open(Game, QUICK)
        self.assertNotEqual(other.code, host.code)                # both bases are taken
        self.say(host, 6, 4, 2)                                   # a larger map: its computer teams make room
        self.assertEqual(self.open(Game, QUICK).code, host.code)

    def test_a_room_is_full_when_its_host_can_take_no_more(self):
        host = self.open(Game, QUICK)
        self.say(host, 2, 2, 0)
        self.assertEqual(self.answer_to_join(host.code)[5], JOINED)
        refused = self.answer_to_join(host.code)
        self.assertEqual((refused[5], refused[14]), (ERROR, ROOM_FULL))


if __name__ == "__main__":
    unittest.main()
