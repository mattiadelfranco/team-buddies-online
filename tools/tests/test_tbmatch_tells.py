"""server/tbmatch.cpp's TELL: what a player plays on, as the room and the list of open rooms say it."""
import os
import struct
import subprocess
import tempfile
import unittest

import tbmatch_server
from test_tbmatch_history import COOKIE, CXX, JOIN, ROOT, Game, Udp, head

NAMES, LIST_HOSTS, HOSTS, TELL = 22, 23, 24, 42
PUBLIC = 4
TELLS_PC, TELLS_PHONE = 1, 2
KNOWN, PC, PHONE = 1, 4, 8


class Tells(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.dir = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.dir.cleanup)
        cls.exe = os.path.join(cls.dir.name, "tbmatch")
        subprocess.run([CXX, "-std=c++17", "-o", cls.exe, os.path.join(ROOT, "server", "tbmatch.cpp")], check=True)

    def setUp(self):
        self.port = tbmatch_server.start(self, self.exe, os.path.join(self.dir.name, "none.key"))

    def open(self, kind, *a):
        x = kind(self.port, *a)
        self.addCleanup(x.close)
        return x

    def names(self, game):
        p = game.until(NAMES)
        members = [struct.unpack_from("<IB16s", p, 18 + 21 * i) for i in range(6)]
        return {name.strip(b"\0").decode(): flags for number, flags, name in members if number}

    def hosts(self):
        asker, cookie = self.open(Udp), bytes(8)
        for _ in range(2):
            asker.s.send(head(LIST_HOSTS) + b"ticket!!" + cookie + struct.pack("<QQ72x", 1, 2))
            p = asker.until(COOKIE, HOSTS)
            cookie = p[14:22]
        return {p[15 + 22 * i:20 + 22 * i]: p[20 + 22 * i] for i in range(p[14])}

    def test_everyone_hears_what_each_plays_on(self):
        host = self.open(Game, PUBLIC)
        guest = self.open(Game, JOIN, host.code)
        host.ident(1, b"Host")
        self.assertEqual(self.names(host), {"Host": KNOWN})             # an older game never tells
        self.assertEqual(self.hosts(), {host.code: KNOWN})
        host.say(TELL, bytes([TELLS_PC]))
        self.assertEqual(self.names(host), {"Host": KNOWN | PC})
        guest.ident(2, b"Guest")
        self.assertEqual(self.names(host), {"Host": KNOWN | PC, "Guest": KNOWN})
        guest.say(TELL, bytes([TELLS_PHONE]))
        self.assertEqual(self.names(host), {"Host": KNOWN | PC, "Guest": KNOWN | PHONE})
        self.assertEqual(self.hosts(), {host.code: KNOWN | PC})


if __name__ == "__main__":
    unittest.main()
