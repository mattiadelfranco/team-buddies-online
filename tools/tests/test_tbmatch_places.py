"""server/tbmatch.cpp's countries: matches are played from several addresses, then their totals are read as the maps server does."""
import hashlib
import hmac
import os
import struct
import subprocess
import tempfile
import time
import unittest

import tbmatch_server
from test_tbmatch_history import BIND, COOKIE, CXX, JOIN, KEY, LEAVE, PRIVATE, ROOT, START, Game, Panel, Udp, head

PLACES, PLACES_PAGE, LIST_FAR, ROOMS_FAR, TELL = 38, 39, 40, 41, 42
TELLS_PC, TELLS_PHONE, TELLS_COUNTRY = 1, 2, 4
PUBLIC = 4
NOT_SAID, NEAR, MIDDLE, FAR = 0, 1, 2, 3
BOUND = 12
REF_OPEN, REF_IN, LOADING, NOT_KNOWN = 1, 3, 1, 0xFFFF


def number(ip):
    return struct.unpack(">I", bytes(map(int, ip.split("."))))[0]


class PlacePanel(Panel):
    """As Panel, for the countries: {country: (players, pings of each band, their sum)} of this month."""

    def ask(self):
        p = head(PLACES) + b"ticket!!" + self.cookie + struct.pack("<QQ", self.boot, self.after)
        self.s.send(p + hmac.new(self.key, p, hashlib.sha256).digest()[:16])
        p = self.until(COOKIE, PLACES_PAGE)
        if p[5] == COOKIE:
            self.cookie = p[14:22]
            return self.ask()
        assert hmac.new(self.key, p[:-16], hashlib.sha256).digest()[:16] == p[-16:]
        self.boot, self.after, _, more, count = struct.unpack_from("<QQIBB", p, 14)
        assert len(p) == 36 + count * 26 + 16
        for i in range(count):
            month, country, players, *pings, total = struct.unpack_from("<I2sI3II", p, 36 + i * 26)
            assert month == int(time.strftime("%Y%m", time.gmtime()))
            self.rooms[country.strip(b"\0").decode()] = (players, pings, total)
        return self.ask() if more else self.rooms


@unittest.skipUnless(CXX and os.name == "posix" and os.uname().sysname == "Linux", "tbmatch is built on Linux")
class Places(unittest.TestCase):
    LIST = "%d,%d,IT\n%d,%d,BR\n" % tuple(map(number, ("127.0.0.2", "127.0.0.3", "127.0.0.5", "127.0.0.5")))

    @classmethod
    def setUpClass(cls):
        cls.dir = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.dir.cleanup)
        cls.exe = os.path.join(cls.dir.name, "tbmatch")
        subprocess.run([CXX, "-std=c++17", "-DTBM_RELAY_IDLE_MS=1500", "-o", cls.exe, os.path.join(ROOT, "server", "tbmatch.cpp")], check=True)
        with open(os.path.join(cls.dir.name, "pass.key"), "w") as f:
            f.write(KEY.hex())

    def start(self, text):
        path = os.path.join(self.dir.name, "countries.csv")
        with open(path, "w") as f:
            f.write(text)
        self.port = tbmatch_server.start(self, self.exe, os.path.join(self.dir.name, "pass.key"), countries_file=path)

    def setUp(self):
        self.start(self.LIST)

    def open(self, kind, *a):
        x = kind(self.port, *a)
        self.addCleanup(x.close)
        return x

    def match(self, *ips):
        games = [self.open(Game, PRIVATE, b"\0" * 5, ips[0])]
        games += [self.open(Game, JOIN, games[0].code, ip) for ip in ips[1:]]
        for g in games:
            g.say(BIND)
            g.until(BOUND)
        return games

    def pings(self, games, *pings, flags=0):
        for i, (g, ping) in enumerate(zip(games, pings)):
            g.referee(struct.pack("<BBBBIIIHIQ", REF_IN, i, 0, flags, 0, 0, 0, ping, 0, 0))
        time.sleep(0.05)

    def leave(self, games):
        for g in games:
            g.say(LEAVE)
        time.sleep(0.1)

    def test_a_match_counts_its_players_and_their_pings(self):
        panel = self.open(PlacePanel)
        games = self.match("127.0.0.2", "127.0.0.3", "127.0.0.5", "127.0.0.4")
        games[0].referee(bytes([REF_OPEN, 4]))
        games[0].say(START)
        time.sleep(0.05)
        self.pings(games, 900, 900, 900, NOT_KNOWN)               # before the clock starts: not counted
        self.pings(games, 40, 81, 200, NOT_KNOWN)
        self.pings(games, 60, 100, 384, NOT_KNOWN)
        self.pings(games, 900, 900, 900, NOT_KNOWN, flags=LOADING)  # nor while the game loads
        self.assertEqual(panel.ask(), {})                           # they still play
        self.leave(games[2:])
        self.assertEqual(panel.ask(), {"BR": (1, [0, 0, 1], 292), "": (1, [0, 0, 0], 0)})
        self.leave(games[:2])
        self.assertEqual(panel.ask(), {"IT": (2, [1, 1, 0], 140), "BR": (1, [0, 0, 1], 292), "": (1, [0, 0, 0], 0)})
        panel.rooms = {}
        self.assertEqual(panel.ask(), {})                           # nothing new

    def test_a_match_without_a_referee_has_no_pings_and_a_room_that_never_starts_does_not_count(self):
        self.leave(self.match("127.0.0.5", "127.0.0.5"))
        games = self.match("127.0.0.2", "127.0.0.5")
        games[0].say(START)
        time.sleep(2.2)                                             # both go silent
        self.assertEqual(self.open(PlacePanel).ask(), {"IT": (1, [0, 0, 0], 0), "BR": (1, [0, 0, 0], 0)})

    def far_rooms(self, ip):
        asker, cookie = self.open(Udp, ip), bytes(8)
        for _ in range(2):
            asker.s.send(head(LIST_FAR) + b"ticket!!" + cookie + struct.pack("<QQ72x", 1, 2))
            p = asker.until(COOKIE, ROOMS_FAR)
            cookie = p[14:22]
        self.assertEqual(len(p), 15 + 12 * 8)
        return {p[15 + 8 * i:20 + 8 * i]: (p[20 + 8 * i], p[21 + 8 * i:23 + 8 * i].strip(b"\0").decode()) for i in range(p[14])}

    def test_the_list_says_how_far_the_hosts_are(self):
        countries = {"127.0.0.2": "IT", "127.0.0.3": "ES", "127.0.0.5": "BR", "127.0.0.6": "US"}
        self.start("".join("%d,%d,%s\n" % (number(ip), number(ip), c) for ip, c in countries.items()))
        rooms = {self.open(Game, PUBLIC, b"\0" * 5, ip).code: c for ip, c in {**countries, "127.0.0.4": "?"}.items()}
        seen = lambda ip: {rooms[code]: far for code, (far, _) in self.far_rooms(ip).items()}
        self.assertEqual(seen("127.0.0.2"), {"IT": NEAR, "ES": NEAR, "US": MIDDLE, "BR": FAR, "?": NOT_SAID})
        self.assertEqual(seen("127.0.0.5"), {"IT": FAR, "ES": FAR, "US": MIDDLE, "BR": NEAR, "?": NOT_SAID})
        self.assertEqual(set(seen("127.0.0.4").values()), {NOT_SAID})

    def test_a_country_is_in_the_list_only_when_the_host_wants_it(self):
        host, other = self.open(Game, PUBLIC, b"\0" * 5, "127.0.0.2"), self.open(Game, PUBLIC, b"\0" * 5, "127.0.0.5")
        guest = self.open(Game, JOIN, other.code, "127.0.0.5")
        self.assertEqual(self.far_rooms("127.0.0.3"), {host.code: (NEAR, ""), other.code: (FAR, "")})
        host.say(TELL, bytes([TELLS_PC | TELLS_COUNTRY]))
        other.say(TELL, bytes([TELLS_PHONE]))
        guest.say(TELL, bytes([TELLS_COUNTRY]))                                     # not the host: nothing changes
        time.sleep(0.1)
        self.assertEqual(self.far_rooms("127.0.0.3"), {host.code: (NEAR, "IT"), other.code: (FAR, "")})

    def test_only_the_maps_server_is_told(self):
        with self.assertRaises(TimeoutError):
            self.open(PlacePanel, bytes(32)).ask()

    def test_a_list_that_is_not_one_is_not_used(self):
        for text in ("", "1,2,it\n", "5,9,IT\n7,12,FR\n", "9,5,IT\n", "1,2,ITA\n", self.LIST + "<html>\n"):
            self.start(text)
            games = self.match("127.0.0.2", "127.0.0.5")
            games[0].say(START)
            time.sleep(0.05)
            self.leave(games)
            self.assertEqual(self.open(PlacePanel).ask(), {"": (2, [0, 0, 0], 0)}, text)


if __name__ == "__main__":
    unittest.main()
