"""server/tbmatch.cpp's history: rooms are made, joined, started and left as games do, then read as the maps server does."""
import hashlib
import hmac
import os
import shutil
import socket
import struct
import subprocess
import tempfile
import time
import unittest

import tbmatch_server

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CXX = os.environ.get("CXX") or shutil.which("g++") or shutil.which("clang++")
KEY = bytes(range(32))
COOKIE, FIND, JOINED, ERROR, HEARTBEAT, ROOM, START, LEAVE, BIND, RELAY = 3, 4, 5, 6, 7, 8, 9, 10, 11, 13
ABOUT, IDENT, HISTORY, PAGE, BATTLE, BATTLES, BATTLES_PAGE = 17, 21, 25, 26, 29, 30, 31
RUNS, PLAYED, CUT, NO_BATTLE = 0, 1, 2, 3
QUICK, PRIVATE, JOIN = 1, 2, 3
M64 = (1 << 64) - 1


def siphash(key, data):
    k0, k1 = struct.unpack("<QQ", key)
    v = [0x736F6D6570736575 ^ k0, 0x646F72616E646F6D ^ k1, 0x6C7967656E657261 ^ k0, 0x7465646279746573 ^ k1]

    def rotl(x, b):
        return ((x << b) | (x >> (64 - b))) & M64

    def rounds(n):
        for _ in range(n):
            v[0] = (v[0] + v[1]) & M64; v[1] = rotl(v[1], 13) ^ v[0]; v[0] = rotl(v[0], 32)
            v[2] = (v[2] + v[3]) & M64; v[3] = rotl(v[3], 16) ^ v[2]
            v[0] = (v[0] + v[3]) & M64; v[3] = rotl(v[3], 21) ^ v[0]
            v[2] = (v[2] + v[1]) & M64; v[1] = rotl(v[1], 17) ^ v[2]; v[2] = rotl(v[2], 32)

    whole = len(data) - len(data) % 8
    tail = data[whole:].ljust(7, b"\0") + bytes([len(data) & 255])
    for i in range(0, whole + 8, 8):
        m = struct.unpack("<Q", (data[:whole] + tail)[i:i + 8])[0]
        v[3] ^= m
        rounds(2)
        v[0] ^= m
    v[2] ^= 0xFF
    rounds(4)
    return v[0] ^ v[1] ^ v[2] ^ v[3]


def head(kind):
    return struct.pack("<IBB", 0x534D4254, 3, kind)


def pass_for(account, name):
    body = struct.pack("<BII16s", 1, int(time.time()) + 900, account, name)
    return body + hmac.new(KEY, body, hashlib.sha256).digest()[:16]


class Udp:
    def __init__(self, port, ip="127.0.0.1"):
        self.s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.s.bind((ip, 0))
        self.s.connect(("127.0.0.1", port))
        self.s.settimeout(1)

    def close(self):
        self.s.close()

    def until(self, *kinds):
        while True:
            p = self.s.recv(2000)
            if p[5] in kinds:
                return p


class Game(Udp):
    def __init__(self, port, mode, code=b"\0" * 5, ip="127.0.0.1"):
        super().__init__(port, ip)
        self.ticket, self.seq = os.urandom(8), 0
        cookie = bytes(8)
        for _ in range(2):
            self.s.send(head(FIND) + self.ticket + cookie + struct.pack("<B5sQQ6x", mode, code, 1, 2))
            p = self.until(COOKIE, JOINED)
            cookie = p[14:22]
        self.cookie, self.room, self.slot, self.code, self.key = cookie, p[22:26], p[26:27], p[27:32], p[32:48]

    def say(self, kind, body=b""):
        p = head(kind) + self.ticket + self.cookie + self.room + self.slot + body + bytes(8)
        self.s.send(p[:-8] + struct.pack("<Q", siphash(self.key, p)))

    def ident(self, number, name, proof=bytes(41)):
        self.say(IDENT, struct.pack("<I16s", number, name) + proof)

    def battle(self, begin, state, kind=1, number=8, level=b"", players=2, computers=1):
        self.say(BATTLE, struct.pack("<IBBBBB64s", begin, state, kind, number, players, computers, level))

    def referee(self, body):
        self.seq += 1
        p = head(RELAY) + self.room + self.slot + b"\xfe" + struct.pack("<I", self.seq)
        self.s.send(p + struct.pack("<Q", siphash(self.key, p + bytes(8) + body)) + body)


class Panel(Udp):
    """As app/Match/History.php of the maps server."""

    def __init__(self, port, key=KEY):
        super().__init__(port)
        self.key, self.cookie, self.boot, self.after, self.rooms, self.pages = key, bytes(8), 0, 0, {}, 0

    def ask(self):
        p = head(HISTORY) + b"ticket!!" + self.cookie + struct.pack("<QQ", self.boot, self.after)
        self.s.send(p + hmac.new(self.key, p, hashlib.sha256).digest()[:16])
        p = self.until(COOKIE, PAGE)
        if p[5] == COOKIE:
            self.cookie = p[14:22]
            return self.ask()
        assert hmac.new(self.key, p[:-16], hashlib.sha256).digest()[:16] == p[-16:]
        self.boot, self.after, _, more, count = struct.unpack_from("<QQIBB", p, 14)
        at, self.pages = 36, self.pages + 1
        for _ in range(count):
            n, opened, started, ended, mode, end, referee, a, b, c, proto, disc, people = struct.unpack_from("<IIIIBBB3BH10sB", p, at)
            at += 35
            who = []
            for _ in range(people):
                account, flags, gone, came, left, name = struct.unpack_from("<IBBII16s", p, at)
                at += 30
                assert opened <= came <= (left or came)
                who.append((name.rstrip(b"\0").decode(), account, flags, gone, bool(left)))
            assert opened <= (started or opened) <= (ended or started or opened)
            self.rooms[n] = {"started": bool(started), "ended": bool(ended), "mode": mode, "end": end, "referee": referee,
                             "about": (a, b, c, proto, disc.rstrip(b"\0")), "who": who}
        assert at == len(p) - 16
        return self.ask() if more else self.rooms


class BattlePanel(Panel):
    """The same, for the battles."""

    def ask(self):
        p = head(BATTLES) + b"ticket!!" + self.cookie + struct.pack("<QQ", self.boot, self.after)
        self.s.send(p + hmac.new(self.key, p, hashlib.sha256).digest()[:16])
        p = self.until(COOKIE, BATTLES_PAGE)
        if p[5] == COOKIE:
            self.cookie = p[14:22]
            return self.ask()
        assert hmac.new(self.key, p[:-16], hashlib.sha256).digest()[:16] == p[-16:]
        self.boot, self.after, _, more, count = struct.unpack_from("<QQIBB", p, 14)
        self.pages += 1
        for i in range(count):
            n, room, started, seen, state, kind, number, players, computers, level = struct.unpack_from("<IIIIBBBBB64s", p, 36 + i * 85)
            assert 0 < started <= seen
            self.rooms[n] = (room, state, kind, number, players, computers, level.rstrip(b"\0"))
        assert len(p) == 36 + count * 85 + 16
        return self.ask() if more else self.rooms


@unittest.skipUnless(CXX and os.name == "posix" and os.uname().sysname == "Linux", "tbmatch is built on Linux")
class History(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.dir = tempfile.TemporaryDirectory()
        cls.exe = os.path.join(cls.dir.name, "tbmatch")
        subprocess.run([CXX, "-std=c++17", "-DTBM_MEMBER_TIMEOUT_MS=1500", "-DTBM_RELAY_IDLE_MS=1500", "-o", cls.exe,
                        os.path.join(ROOT, "server", "tbmatch.cpp")], check=True)
        with open(os.path.join(cls.dir.name, "pass.key"), "w") as f:
            f.write(KEY.hex())

    @classmethod
    def tearDownClass(cls):
        cls.dir.cleanup()

    def setUp(self):
        self.port = tbmatch_server.start(self, self.exe, os.path.join(self.dir.name, "pass.key"))

    def open(self, kind, *a):
        x = kind(self.port, *a)
        self.addCleanup(x.close)
        return x

    def test_a_private_room_from_its_opening_to_its_end(self):
        panel = self.open(Panel)
        self.assertEqual(panel.ask(), {})
        host = self.open(Game, PRIVATE)
        host.say(ABOUT, struct.pack("<3BH10s", 0, 19, 0, 37, b"SCES-02986"))
        host.ident(11, b"Mario", pass_for(7, b"Mario"))
        guest = self.open(Game, JOIN, host.code)
        guest.ident(12, b"Luigi")
        guest.say(LEAVE)
        time.sleep(0.1)
        guest = self.open(Game, JOIN, host.code)   # the same person, back: said once
        guest.ident(12, b"Luigi")
        time.sleep(0.1)
        room = {"started": False, "ended": False, "mode": PRIVATE, "end": 0, "referee": 0, "about": (0, 19, 0, 37, b"SCES-02986"),
                "who": [("Mario", 7, 3, 0, False), ("Luigi", 0, 1, 0, False)]}
        self.assertEqual(panel.ask(), {1: room})
        host.say(BIND)
        guest.say(BIND)
        host.until(12)
        guest.until(12)
        host.referee(b"\1\2")
        host.say(START)
        time.sleep(0.1)
        room.update(started=True, referee=2)
        self.assertEqual(panel.ask(), {1: room})
        guest.say(LEAVE)
        host.say(LEAVE)
        time.sleep(0.1)
        room.update(ended=True, end=1, who=[("Mario", 7, 3, 1, True), ("Luigi", 0, 1, 1, True)])
        self.assertEqual(panel.ask(), {1: room})
        panel.rooms = {}
        self.assertEqual(panel.ask(), {})   # nothing new
        panel.boot ^= 1                        # as after a restart: from the start
        self.assertEqual(panel.ask(), {1: room})

    def test_rooms_that_go_silent(self):
        self.open(Game, QUICK)
        host = self.open(Game, PRIVATE)
        self.open(Game, JOIN, host.code)
        host.say(START)
        time.sleep(2.2)
        rooms = self.open(Panel).ask()
        self.assertEqual([(r["mode"], r["started"], r["end"], [w[3] for w in r["who"]]) for _, r in sorted(rooms.items())],
                         [(QUICK, False, 2, [2]), (PRIVATE, True, 4, [2, 2])])

    def test_a_match_with_players_who_joined_by_address(self):
        host = self.open(Game, PRIVATE)
        host.ident(11, b"Mario")
        host.say(START)
        self.assertEqual(host.until(ERROR)[-1], 11)   # as before: ERR_NEED_PLAYERS, and the game plays on without the server
        host.say(START)
        panel = self.open(Panel)
        time.sleep(0.1)
        self.assertEqual([(r["started"], r["ended"], r["end"]) for r in panel.ask().values()], [(True, False, 0)])
        time.sleep(2.2)
        self.assertEqual([(r["started"], r["end"], [w[0] for w in r["who"]]) for r in panel.ask().values()], [(True, 5, ["Mario"])])

    def match(self):
        host = self.open(Game, PRIVATE)
        guest = self.open(Game, JOIN, host.code)
        host.say(START)
        guest.until(ROOM)
        time.sleep(0.1)
        return host, guest

    def test_the_battles_of_a_match(self):
        host, guest = self.match()
        panel = self.open(BattlePanel)
        host.battle(0, NO_BATTLE)
        time.sleep(0.1)
        self.assertEqual(panel.ask(), {})
        host.battle(100, RUNS)
        host.battle(100, RUNS)
        time.sleep(0.1)
        first = (1, RUNS, 1, 8, 2, 1, b"")
        self.assertEqual(panel.ask(), {1: first})
        guest.battle(130, RUNS)   # the host went, and came back with another beginning: the same battle
        host.battle(90, PLAYED)
        host.battle(90, PLAYED)
        guest.battle(100, RUNS)   # late
        time.sleep(0.1)
        first = (1, PLAYED) + first[2:]
        self.assertEqual(panel.ask(), {1: first})
        host.battle(900, RUNS, 4, 255, b"mario.big-map\0junk")
        host.battle(1900, RUNS, 4, 255, b"mario.other")   # its end was lost
        host.battle(1900, CUT, 4, 255, b"mario.other")
        host.battle(2900, RUNS, 1, 8, b"junk")
        time.sleep(0.1)
        self.assertEqual(panel.ask(), {1: first, 2: (1, CUT, 4, 255, 2, 1, b"mario.big-map"), 3: (1, CUT, 4, 255, 2, 1, b"mario.other"),
                                       4: (1, RUNS, 1, 8, 2, 1, b"")})
        panel.rooms = {}
        self.assertEqual(panel.ask(), {})   # nothing new

    def test_battles_need_a_started_room_and_the_key(self):
        host = self.open(Game, PRIVATE)
        host.battle(100, RUNS)
        time.sleep(0.1)
        self.assertEqual(self.open(BattlePanel).ask(), {})
        with self.assertRaises(socket.timeout):
            self.open(BattlePanel, bytes(32)).ask()

    def test_many_battles_take_many_pages(self):
        host, _ = self.match()
        for i in range(30):
            host.battle(100 + i, PLAYED)
        time.sleep(0.2)
        panel = self.open(BattlePanel)
        self.assertEqual(sorted(panel.ask()), list(range(1, 31)))
        self.assertGreater(panel.pages, 1)

    def test_what_is_played_keeps_the_room(self):
        host = self.open(Game, PRIVATE)
        host.say(START)   # its players joined by address
        time.sleep(0.1)
        late = self.open(Udp)
        late.s.send(head(FIND) + b"ticket!!" + bytes(8) + struct.pack("<B5sQQ6x", JOIN, host.code, 1, 2))
        cookie = late.until(COOKIE)[14:22]
        late.s.send(head(FIND) + b"ticket!!" + cookie + struct.pack("<B5sQQ6x", JOIN, host.code, 1, 2))
        self.assertEqual(late.until(ERROR)[14], 4)   # ERR_ROOM_STARTED
        for _ in range(5):
            host.battle(100, RUNS)
            time.sleep(0.6)
        panel = self.open(Panel)
        self.assertEqual([r["ended"] for r in panel.ask().values()], [False])
        host.battle(100, PLAYED)
        time.sleep(2.2)
        self.assertEqual([(r["ended"], r["end"]) for r in panel.ask().values()], [(True, 5)])
        self.assertEqual(self.open(BattlePanel).ask(), {1: (1, PLAYED, 1, 8, 2, 1, b"")})

    def test_many_rooms_take_many_pages(self):
        for i in range(30):
            self.open(Game, PRIVATE)
            if i % 15 == 14:
                time.sleep(2.2)
        panel = self.open(Panel)
        rooms = panel.ask()
        self.assertEqual(sorted(rooms), list(range(1, 31)))
        self.assertGreater(panel.pages, 1)

    def test_without_the_key_there_is_no_answer(self):
        self.open(Game, PRIVATE)
        with self.assertRaises(socket.timeout):
            self.open(Panel, bytes(32)).ask()


if __name__ == "__main__":
    unittest.main()
