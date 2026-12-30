"""server/tbmatch.cpp's KICK: only the host puts a player out of its room, and who is out stays out."""
import os
import socket
import struct
import subprocess
import tempfile
import unittest

import tbmatch_server
from test_tbmatch_history import (ABOUT, COOKIE, CXX, ERROR, FIND, HEARTBEAT, JOIN, KEY, PRIVATE, QUICK, ROOM, ROOT, START, Game, Udp,
                                  head, pass_for)

HOST_CAN, KICK, KICKED, NAMES = 32, 33, 34, 22
NOT_HOST, OUT = 10, 13
PUBLIC = 4


class Player(Game):  # `ip`: where it plays, all of 127.0.0.0/8 is this machine
    def kick(self, number):
        self.say(KICK, struct.pack("<I", number))

    def beat(self):
        self.say(HEARTBEAT, bytes(6))  # no address at home

    def error(self):
        return self.until(ERROR)[14]

    def players(self):
        """How many the room has, by the server's newest word."""
        self.drain()
        self.beat()
        room = self.until(ROOM)
        return sum(room[35 + 13 * i] for i in range(6))

    def drain(self):
        self.s.settimeout(0.1)
        try:
            while True:
                self.s.recv(2000)
        except socket.timeout:
            self.s.settimeout(1)


@unittest.skipUnless(CXX and os.name == "posix" and os.uname().sysname == "Linux", "tbmatch is built on Linux")
class Kick(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder = tempfile.TemporaryDirectory()
        cls.addClassCleanup(folder.cleanup)
        cls.exe, cls.key = os.path.join(folder.name, "tbmatch"), os.path.join(folder.name, "pass.key")
        subprocess.run([CXX, "-std=c++17", os.path.join(ROOT, "server", "tbmatch.cpp"), "-o", cls.exe], check=True)
        with open(cls.key, "w") as f:
            f.write(KEY.hex())

    def setUp(self):
        self.port = tbmatch_server.start(self, self.exe, self.key)

    def open(self, mode, code=bytes(5), ip="127.0.0.1", number=0, name=b"", proof=bytes(41)):
        game = Player(self.port, mode, code, ip)
        self.addCleanup(game.close)
        if number:
            game.ident(number, name, proof)
            game.until(NAMES)
        return game

    def refusal(self, code, ip):
        """The error a new game gets that asks for the room."""
        s = Udp(self.port, ip)
        self.addCleanup(s.close)
        ticket, cookie = os.urandom(8), bytes(8)
        for _ in range(2):
            s.s.send(head(FIND) + ticket + cookie + struct.pack("<B5sQQ6x", JOIN, code, 1, 2))
            p = s.until(COOKIE, ERROR)
            cookie = p[14:22]
        self.assertEqual(p[5], ERROR)
        return p[14]

    def room(self, mode=PRIVATE):
        host = self.open(mode, number=11, name=b"Host")
        guest = self.open(JOIN, host.code, "127.0.0.2", 12, b"Guest")
        self.assertEqual(host.players(), 2)
        return host, guest

    def test_the_host_hears_that_the_server_can_do_it(self):
        host, guest = self.room()
        about = struct.pack("<3BH10s", 0, 20, 0, 175, b"SCES-02986")
        host.say(ABOUT, about)
        self.assertEqual(host.until(HOST_CAN)[14:], host.room + b"\1")
        guest.drain()
        guest.say(ABOUT, about)
        with self.assertRaises(socket.timeout):
            guest.until(HOST_CAN)

    def test_a_kicked_player_is_out_and_stays_out(self):
        host, guest = self.room()
        host.kick(12)
        self.assertEqual(host.until(KICKED)[14:], host.room + struct.pack("<I", 12))
        self.assertEqual(guest.error(), OUT)
        self.assertEqual(host.players(), 1)
        guest.beat()  # the first word may be lost: it hears it again when it asks
        self.assertEqual(guest.error(), OUT)
        self.assertEqual(self.refusal(host.code, "127.0.0.2"), OUT)
        host.kick(12)  # so may the answer
        self.assertEqual(host.until(KICKED)[14:], host.room + struct.pack("<I", 12))
        self.open(JOIN, host.code, "127.0.0.3")
        self.assertEqual(host.players(), 2)

    def test_only_the_host_can(self):
        host, guest = self.room()
        third = self.open(JOIN, host.code, "127.0.0.3", 13, b"Third")
        guest.drain()
        guest.kick(13)
        self.assertEqual(guest.error(), NOT_HOST)
        third.drain()
        third.key = bytes(16)  # another's word in the host's name: not its key
        third.slot = b"\0"
        third.kick(12)
        self.assertEqual(host.players(), 3)

    def test_the_host_and_who_is_not_there_cannot_be_kicked(self):
        host, _ = self.room()
        for number in (0, 11, 99):
            host.kick(number)
        self.assertEqual(host.players(), 2)
        with self.assertRaises(socket.timeout):
            host.until(KICKED)

    def test_a_registered_player_is_known_from_another_address(self):
        host = self.open(PRIVATE, number=11, name=b"Host", proof=pass_for(7, b"Host"))
        self.open(JOIN, host.code, "127.0.0.2", 12, b"Luigi", pass_for(8, b"Luigi"))
        host.kick(12)
        host.until(KICKED)
        again = self.open(JOIN, host.code, "127.0.0.4")
        again.ident(21, b"Luigi", pass_for(8, b"Luigi"))
        self.assertEqual(again.error(), OUT)
        self.assertEqual(host.players(), 1)
        self.open(JOIN, host.code, "127.0.0.5", 22, b"Peach", pass_for(9, b"Peach"))
        self.assertEqual(host.players(), 2)

    def test_the_host_can_kick_a_second_game_of_its_own(self):
        proof = pass_for(7, b"Host")
        host = self.open(PRIVATE, number=11, name=b"Host", proof=proof)
        self.open(JOIN, host.code, number=12, name=b"Host", proof=proof)
        host.kick(12)
        host.until(KICKED)
        host.ident(11, b"Host", proof)
        self.assertEqual(host.players(), 1)

    def test_quick_match_takes_the_player_elsewhere(self):
        host, _ = self.room(PUBLIC)
        host.kick(12)
        host.until(KICKED)
        self.assertNotEqual(self.open(QUICK, ip="127.0.0.2").room, host.room)
        self.assertEqual(self.open(QUICK, ip="127.0.0.3").room, host.room)

    def test_a_new_room_takes_everyone(self):
        host, _ = self.room()
        host.kick(12)
        host.until(KICKED)
        room = self.open(PRIVATE, number=14, name=b"Host")
        self.open(JOIN, room.code, "127.0.0.2")
        self.assertEqual(room.players(), 2)

    def test_a_started_room_too(self):
        host, guest = self.room()
        self.open(JOIN, host.code, "127.0.0.3")
        host.say(START)
        host.kick(12)
        host.until(KICKED)
        self.assertEqual(guest.error(), OUT)
        self.assertEqual(host.players(), 2)


if __name__ == "__main__":
    unittest.main()
