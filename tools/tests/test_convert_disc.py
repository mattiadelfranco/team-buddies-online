"""converter/: a made-up disc image goes in, the game's data files come out (convert_disc)."""
import glob
import os
import shutil
import struct
import subprocess
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
CONVERTER = os.path.join(HERE, "..", "..", "converter")
CXX = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")
SECTOR = 2048
ENTRIES = [b"", b"first", bytes(range(256)) * 20, b"x" * SECTOR]
DISC_FAILED = 3


def sectors(data):
    return (len(data) + SECTOR - 1) // SECTOR


def archive(entries):
    """BUDDIES.DAT: its index, then each entry from a sector of its own."""
    index, body, at = b"BD" + struct.pack("<H", len(entries)), b"", 1
    for entry in entries:
        index += struct.pack("<II", at, len(entry))
        body += entry.ljust(sectors(entry) * SECTOR, b"\xee")
        at += sectors(entry)
    return index.ljust(SECTOR, b"\0") + body


def record(name, sector, size):
    raw = bytearray(33 + len(name) + (len(name) + 1) % 2)
    raw[0] = len(raw)
    struct.pack_into("<I", raw, 2, sector)
    struct.pack_into("<I", raw, 10, size)
    raw[32] = len(name)
    raw[33:33 + len(name)] = name
    return bytes(raw)


def image(files):
    """A disc's raw sectors, with these files in its root folder."""
    folder, body, at = record(b"\0", 18, SECTOR), b"", 20
    for name, data in files.items():
        folder += record(name.encode() + b";1", at, len(data))
        body += data.ljust(sectors(data) * SECTOR, b"\0")
        at += sectors(data)
    volume = bytearray(SECTOR)
    volume[1:6] = b"CD001"
    root = record(b"\0", 18, SECTOR)
    volume[156:156 + len(root)] = root
    data = bytes(16 * SECTOR) + bytes(volume) + bytes(SECTOR) + folder.ljust(2 * SECTOR, b"\0") + body
    return b"".join(b"H" * 24 + data[i:i + SECTOR] + b"E" * 280 for i in range(0, len(data), SECTOR))


def fnv(data):
    value = 14695981039346656037
    for byte in data:
        value = (value ^ byte) * 1099511628211 & 0xFFFFFFFFFFFFFFFF
    return "%016x" % value


@unittest.skipUnless(CXX and os.name == "posix", "needs a C++ compiler")
class ConvertDisc(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.built = tempfile.TemporaryDirectory()
        cls.program = os.path.join(cls.built.name, "convert_disc")
        subprocess.run([CXX, "-std=c++17", "-O1", *sorted(glob.glob(os.path.join(CONVERTER, "*.cpp"))), "-o", cls.program], check=True)

    @classmethod
    def tearDownClass(cls):
        cls.built.cleanup()

    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.folder = work.name
        self.data = os.path.join(self.folder, "game_data")

    def convert(self, raw):
        with open(os.path.join(self.folder, "Gioco è.bin"), "wb") as f:
            f.write(raw)
        cue = os.path.join(self.folder, "game.cue")
        with open(cue, "w", encoding="utf-8") as f:
            f.write('FILE "Gioco è.bin" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n')
        done = subprocess.run([self.program, cue, self.folder], stdout=subprocess.PIPE, text=True)
        self.said = done.stdout
        return done.returncode

    def disc(self, boot="SCES_029.86", dat=None):
        return image({"SYSTEM.CNF": b"BOOT = cdrom:\\" + boot.encode() + b";1\r\n", "BUDDIES.DAT": archive(ENTRIES) if dat is None else dat})

    def read(self, name):
        with open(os.path.join(self.data, name), "rb") as f:
            return f.read()

    def test_every_entry_as_it_is_and_the_list(self):
        self.assertEqual(self.convert(self.disc()), 0, self.said)
        lines = ["TBDATA 1"]
        for number, entry in enumerate(ENTRIES):
            name = "entries/%04d.bin" % number
            self.assertEqual(self.read(name), entry)
            lines.append("%s %d %s" % (fnv(entry), len(entry), name))
        self.assertEqual(self.read("files.txt").decode(), "\n".join(lines) + "\n")

    def test_again_over_old_data_and_what_a_stopped_run_left(self):
        for old in (self.data, self.data + ".new"):
            os.makedirs(old)
            with open(os.path.join(old, "old.bin"), "w"):
                pass
        self.assertEqual(self.convert(self.disc()), 0, self.said)
        self.assertEqual(sorted(os.listdir(self.data)), ["entries", "files.txt"])
        self.assertFalse(os.path.exists(self.data + ".new"))

    def test_a_disc_that_cannot_be_read_leaves_the_old_data(self):
        self.assertEqual(self.convert(self.disc()), 0, self.said)
        before = self.read("files.txt")
        past_the_end = bytearray(archive(ENTRIES))
        struct.pack_into("<I", past_the_end, 4 + 8 * 3 + 4, 1 << 20)
        for raw in (self.disc(boot="SLUS_008.69"), self.disc()[:2352 * 21], self.disc(dat=bytes(past_the_end)), b""):
            self.assertEqual(self.convert(raw), DISC_FAILED, self.said)
            self.assertEqual(self.read("files.txt"), before)


if __name__ == "__main__":
    unittest.main()
