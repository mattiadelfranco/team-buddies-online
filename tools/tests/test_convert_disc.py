"""converter/: a made-up disc image goes in, the game's data files come out (convert_disc)."""
import glob
import os
import shutil
import struct
import subprocess
import tempfile
import unittest
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
CONVERTER = os.path.join(HERE, "..", "..", "converter")
CXX = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")
SECTOR = 2048
ENTRIES = [b"", b"first", bytes(range(256)) * 20, b"", b"x" * SECTOR] + [b""] * 1264
BLOCK_THAT_ENDS, BLOCK_THAT_REPEATS = b"\x0c\x01" + b"\x21" * 14, b"\x0c\x07" + b"\x21" * 14
VALUES = struct.pack("<28h", *[1, 2] * 14)          # of either block
SOUND, SONG_SECTORS = 0x64, 3
DISC_FAILED = 3


def sectors(data):
    return (len(data) + SECTOR - 1) // SECTOR


def archive(entries):
    """BUDDIES.DAT: its index, then each entry from a sector of its own."""
    of_index = sectors(b"BD??" + bytes(8 * len(entries)))
    index, body, at = b"BD" + struct.pack("<H", len(entries)), b"", of_index
    for entry in entries:
        index += struct.pack("<II", at, len(entry))
        body += entry.ljust(sectors(entry) * SECTOR, b"\xee")
        at += sectors(entry)
    return index.ljust(of_index * SECTOR, b"\0") + body


def bank(samples):
    """An entry with sounds: (how many values a second, blocks) of each."""
    rows, body, at = struct.pack("<I", len(samples)), b"", 4 + 20 * len(samples)
    for rate, blocks in samples:
        rows += struct.pack("<IIHH8s", at + len(body), len(blocks), rate, 127, b"NAME")
        body += blocks
    return rows + body


def files_together(files, first=0):
    """A "BIND": files put together, each with its name: a number, from `first` on."""
    rows, body = b"", b""
    for number, data in enumerate(files):
        rows += struct.pack("<32sII", b"FILE%d" % (first + number), 8 + 40 * len(files) + len(body), len(data))
        body += data.ljust((len(data) + 3) // 4 * 4 + 4, b"\0")
    return b"BIND" + struct.pack("<I", len(files)) + rows + body


FIRST_LEVEL = 513
LOBBY = FIRST_LEVEL + 33                            # the one that stays as it is
LEVELS = [level for level in range(FIRST_LEVEL, FIRST_LEVEL + 46) if level != LOBBY]
LEVEL_FILES = [b"ground", b"pictures", b"models!!", b"places", b"terrain", b"edges", b"kinds"]
THINGS_OF_LEVEL = files_together(LEVEL_FILES[1:3], first=1)
for level in LEVELS:
    ENTRIES[level] = files_together(LEVEL_FILES)
ENTRIES[LOBBY] = files_together(LEVEL_FILES)
RULES = range(559, 559 + 54)
for number in RULES:
    ENTRIES[number] = b"rules"


def settings(zeros_for=()):
    """Of 48 maps, each with a time for power-ups, with two toys, and two for crates; those of some maps with zeros"""
    records, powerups, toys, crates = struct.pack("<I", 48), b"", b"", b""
    for number in range(48):
        kept = number not in zeros_for
        records += bytes([number + 1]) * 100 + struct.pack("<7I", 1, number, 9, 9, 2, 2 * number, 9)
        powerups += struct.pack("<7I", 1, 2, 3, 4, 1, 2 * number, 2) if kept else bytes(28)
        toys += struct.pack("<2I", 66, 67) if kept else bytes(8)
        crates += struct.pack("<20I", *range(1, 21)) if kept else bytes(80)
    return records + struct.pack("<2I", 48, 96) + powerups + toys + struct.pack("<I", 96) + crates


SETTINGS = (955, 956)
for number in SETTINGS:
    ENTRIES[number] = files_together([settings(), b"units"])
VOICES, EFFECTS = 23, 424
for number in (VOICES, EFFECTS):
    ENTRIES[number] = bank([(11025, BLOCK_THAT_ENDS), (8000, BLOCK_THAT_REPEATS)])


def songs(channels, coding):
    """A file of songs, a sector of each channel in turn; every value of channel n below 7 is n + 1."""
    made = []
    for _ in range(SONG_SECTORS):
        for channel in channels:
            group = b"\x0c" * 16 + bytes([(channel % 7 + 1) * 0x11]) * 112
            made.append(b"H" * 16 + bytes([1, channel, SOUND, coding]) * 2 + group * 18 + b"E" * 24)
    return made


def bind(parts):
    """Files put together: {name: bytes}, each at a whole word and with a 0 after it."""
    rows, body, at = b"BIND" + struct.pack("<I", len(parts)), b"", 8 + 40 * len(parts)
    for name, data in parts.items():
        rows += struct.pack("<32s2I", name.encode(), at + len(body), len(data))
        body += data.ljust((len(data) + 3) // 4 * 4 + 4, b"\0")
    return rows + body


SHAPE = struct.pack("<13I", 4, *range(1, 10), 0x80000201, 0xC0000403, 7) + struct.pack("<2I", 9, 0)   # corners, a plain face, one with a picture
PART_HEAD, NO_FACES = struct.pack("<I", 73) + b"measures of a part".ljust(68, b"."), struct.pack("<I", 5) + bytes(4)


def model(mark, *shapes):
    """A model with one mesh, that has a part for each of these: what is after its head."""
    mesh = struct.pack("<IHH32s", 41, 0, len(shapes), b"MESH")
    return struct.pack("<32sHH", b"HOUSE", 1, mark) + mesh + b"".join(PART_HEAD + shape for shape in shapes)


def number_of(shape):
    """FNV-1a, a word at a time"""
    value = 0x811C9DC5
    for word, in struct.iter_unpack("<I", shape):
        value = (value ^ word) * 0x01000193 & 0xFFFFFFFF
    return struct.pack("<I", value)


DOTS = bytes(range(32))                              # 16 x 4, two dots to a byte
PICTURE = struct.pack("<2I", 0x10, 8) + struct.pack("<I4H", 12 + 64, 0, 480, 16, 2) + bytes(64) + struct.pack("<I4H", 12 + 32, 320, 256, 4, 4) + DOTS
MEASURES_OF_PICTURE = b"PMAS" + struct.pack("<7I", 16, 4, 1280, 256, 16, 2, zlib.crc32(DOTS))
MODEL, MEASURES_OF_MODEL = model(0x8000, struct.pack("<I", len(SHAPE) | 1) + SHAPE, NO_FACES), model(0x8001, number_of(SHAPE), bytes(4))
BALL = 3                                             # a file that is nothing but a model
ENTRIES[BALL] = MODEL
OF_MENUS = (10, 12, *range(613, 664), *range(684, 954), *range(1254, 1269))
for number in OF_MENUS:
    ENTRIES[number] = b"" if number in (803, 1259) else PICTURE   # those two have the menus' sounds
COVERS = range(664, 684)                             # the pictures of the maps' loading that the launcher shows
for number in COVERS:
    ENTRIES[number] = PICTURE
THINGS = {"HOUSE.LOD": MODEL, "house.tim": PICTURE, "ICON.ICO": PICTURE, "PADCLUTS.TIM": PICTURE, "RULES.BIN": b"as it is"}
MEASURED = {**THINGS, "HOUSE.LOD": MEASURES_OF_MODEL, "house.tim": MEASURES_OF_PICTURE, "ICON.ICO": MEASURES_OF_PICTURE}
SUNG = ["MPW", "MPW_L1", "MPW_L2"]
MUSIC = {"TEAMBUDG.XA": songs(range(2), 1), **{name + ".XA": songs((0, 30, 31), 4) for name in SUNG}}


MAIN_AT = 0x80010000
PROGRAMS = {"SYS.BIN": (0x80038F80, 0x10000), "MNU.BIN": (0x80051800, 0x100), "ENG.BIN": (0x80051800, 0x6EC00), "GAME.BIN": (0x800C4200, 0x57000)}
TABLES = {                                          # of program_tables.cpp: file, name, address, kind, how many
    "minds": [("senses_of_time", 0x8010E664, "H", 4), ("item_after", 0x800BC054, "b", 19), ("sounds_to_say", 0x8010E69C, "H", 18)],
    "crates": [("pile_of_sides", 0x80118A84, "h", 43), ("sides_of_item", 0x80118ADC, "I", 19), ("sides_of_black", 0x80118B28, "I", 2),
               ("pile_of_black", 0x800B57F4, "B", 10)],
    "match": [("beside_meeting", 0x80053470, "h", 3)],
    "models": [("folders_with_dress", 0x800BD8C0, "H", 7), ("colour_of_flash", 0x800BCB74, "I", 5)],
    "vehicles": [("frames_of_move", 0x80119858, "H", 22), ("walker_parts", 0x80119884, "H", 11), ("boss_parts", 0x801198A0, "I", 11),
                 ("leg_points", 0x80119818, "h", 16), ("thrown_from", 0x800C7404, "h", 3), ("thrown_by", 0x800C740C, "h", 3),
                 ("middle_of_aeroplane", 0x800C6EC4, "h", 3), ("middle_of_walker", 0x800C717C, "h", 3), ("middle_of_boss", 0x800C73FC, "h", 3),
                 ("unshielded_sides", 0x800C7264, "H", 3), ("unshielded_middle", 0x800C726C, "h", 3)],
    "sounds": [("group_of_weapon", 0x80047890, "B", 89),
              ("people_of_colour", 0x80047978, "B", 10)],
    "weapons": [("sparks_from_boss", 0x800C7A58, "h", 3),
               ("sparks_to_boss", 0x800C7A60, "h", 3)],
    "buddies": [("middle_of_body", 0x80051DB4, "h", 3),
               ("feet_down", 0x8005196C, "H", 9),
               ("colour_of_debris", 0x800B28F0, "I", 62),
               ("footings", 0x800BD918, "H", 44),
               ("surprises", 0x800B29F8, "B", 8)],
    "map": [("sides_of_parted_body", 0x80053E24, "H", 3), ("middle_of_hidden_crate", 0x80053E2C, "h", 3),
            ("sun_towards", 0x800B57D8, "h", 3), ("sun_colour", 0x800B57D0, "h", 3), ("shade", 0x800B57E0, "h", 3)],
    "teams": [("orders_of_four", 0x800B580C, "B", 96), ("orders_of_two", 0x800B586C, "B", 8)],
    "effects": [("puffs", 0x800BC90C, "I", 60), ("flashes", 0x800BC8CC, "I", 12)],
}


def made_up(kind, count):
    """Numbers of that kind, the first of them the largest or, where there are any, one below 0."""
    first = -1 if kind.islower() else 256 ** struct.calcsize(kind) - 1
    return [first, *range(count - 1)]


NUMBERS = {at: struct.pack("<%d%s" % (count, kind), *made_up(kind, count)) for rows in TABLES.values() for _, at, kind, count in rows}
NUMBERS_FILES = {subject: "".join("%s %s\n" % (name, " ".join(map(str, made_up(kind, count)))) for name, _, kind, count in rows)
                 for subject, rows in TABLES.items()}

def programs():
    """The game's programs, with NUMBERS in the ones of a battle, and their list."""
    files, rows = {"SCES_029.86": bytes(24) + struct.pack("<I", MAIN_AT) + bytes(2020) + bytes(0x40000)}, b""
    for name, (at, size) in PROGRAMS.items():
        body = bytearray(b"\xaa" * size)
        for address, data in NUMBERS.items():
            if name != "MNU.BIN" and at <= address < at + size:
                body[address - at:address - at + len(data)] = data
        files[name] = bytes(body) + b"not loaded"
        rows += struct.pack("<16s4x4x4x4xII8x", b"\\" + name.encode() + b";1", at, size)
    return {**files, "OVERLAY.DAT": rows.ljust(0x400, b"\0")}


def wav(values, ears, rate, after=b""):
    head = b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 1, ears, rate, rate * ears * 2, ears * 2, 16) + b"data" + struct.pack("<I", len(values))
    return b"RIFF" + struct.pack("<I", len(head + values + after)) + head + values + after


def record(name, sector, size):
    raw = bytearray(33 + len(name) + (len(name) + 1) % 2)
    raw[0] = len(raw)
    struct.pack_into("<I", raw, 2, sector)
    struct.pack_into("<I", raw, 10, size)
    raw[32] = len(name)
    raw[33:33 + len(name)] = name
    return bytes(raw)


def image(files):
    """A disc's raw sectors, with these files in its root folder. A list is a file of raw sectors, as music is."""
    folder, body, at = record(b"\0", 18, SECTOR), [], 20
    for name, data in files.items():
        raw = data if isinstance(data, list) else raw_sectors(data)
        folder += record(name.encode() + b";1", at, len(raw) * SECTOR if isinstance(data, list) else len(data))
        body += raw
        at += len(raw)
    volume = bytearray(SECTOR)
    volume[1:6] = b"CD001"
    root = record(b"\0", 18, SECTOR)
    volume[156:156 + len(root)] = root
    return b"".join(raw_sectors(bytes(16 * SECTOR) + bytes(volume) + bytes(SECTOR) + folder.ljust(2 * SECTOR, b"\0")) + body)


def raw_sectors(data):
    return [b"H" * 24 + data[i:i + SECTOR].ljust(SECTOR, b"\0") + b"E" * 280 for i in range(0, len(data), SECTOR)]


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

    def disc(self, boot="SCES_029.86", dat=None, **others):
        return image({"SYSTEM.CNF": b"BOOT = cdrom:\\" + boot.encode() + b";1\r\n", "BUDDIES.DAT": archive(ENTRIES) if dat is None else dat, **MUSIC, **programs(), **others})

    def read(self, name):
        with open(os.path.join(self.data, name), "rb") as f:
            return f.read()

    def test_every_entry_as_it_is_and_the_list(self):
        self.assertEqual(self.convert(self.disc()), 0, self.said)
        for number, entry in enumerate(ENTRIES):
            if number not in (*LEVELS, *RULES, *SETTINGS, *OF_MENUS, BALL, VOICES, EFFECTS):
                self.assertEqual(self.read("entries/%04d.bin" % number), entry)
        lines = self.read("files.txt").decode().splitlines()
        self.assertEqual(lines[0], "TBDATA 15")
        there = sorted(os.path.relpath(os.path.join(at, name), self.data).replace(os.sep, "/")
                       for at, _, names in os.walk(self.data) for name in names if name != "files.txt")
        self.assertEqual(lines[1:], ["%s %d %s" % (fnv(self.read(name)), len(self.read(name)), name) for name in there])

    def test_models_and_pictures_leave_their_measures(self):
        entries = list(ENTRIES)
        entries[4], entries[5] = bind(THINGS), bind({"GROUND.TIM": PICTURE, "THINGS.BND": bind(THINGS)})
        self.assertEqual(self.convert(self.disc(dat=archive(entries))), 0, self.said)
        self.assertEqual(self.read("entries/%04d.bin" % BALL), MEASURES_OF_MODEL)
        self.assertEqual(self.read("entries/0004.bin"), bind(MEASURED))
        self.assertEqual(self.read("entries/0005.bin"), bind({"GROUND.TIM": MEASURES_OF_PICTURE, "THINGS.BND": bind(MEASURED)}))

    def test_a_model_that_is_cut_short(self):
        entries = list(ENTRIES)
        entries[4] = bind({"HOUSE.LOD": MODEL[:-60]})
        self.assertEqual(self.convert(self.disc(dat=archive(entries))), DISC_FAILED, self.said)

    def test_a_level_without_how_its_map_is_laid_out(self):
        self.assertEqual(self.convert(self.disc()), 0, self.said)
        for number in LEVELS:
            self.assertEqual(self.read("entries/%04d.bin" % number), THINGS_OF_LEVEL)

    def test_the_rules_and_the_times_are_left_out(self):
        self.assertEqual(self.convert(self.disc()), 0, self.said)
        for number in RULES:
            self.assertEqual(self.read("entries/%04d.bin" % number), b"")
        without = files_together([settings(zeros_for=[number for number in range(46) if number != 33]), b"units"])
        for number in SETTINGS:
            self.assertEqual(self.read("entries/%04d.bin" % number), without)

    def test_what_the_menus_have_is_left_out(self):
        self.assertEqual(self.convert(self.disc()), 0, self.said)
        for number in OF_MENUS:
            self.assertEqual(self.read("entries/%04d.bin" % number), b"")

    def test_damaged_settings(self):
        for damaged in (b"", b"BIND", files_together([settings()])[:400], files_together([settings()[:9000]]), files_together([b"\x30"])):
            entries = [*ENTRIES[:SETTINGS[0]], damaged, *ENTRIES[SETTINGS[0] + 1:]]
            self.assertEqual(self.convert(self.disc(dat=archive(entries))), DISC_FAILED)
            self.assertIn("settings", self.said)

    def test_a_damaged_level(self):
        for damaged in (b"", b"BIND", files_together(LEVEL_FILES[:6]), files_together(LEVEL_FILES)[:300]):
            entries = [*ENTRIES[:FIRST_LEVEL], damaged, *ENTRIES[FIRST_LEVEL + 1:]]
            self.assertEqual(self.convert(self.disc(dat=archive(entries))), DISC_FAILED)
            self.assertIn("level", self.said)

    def test_sounds(self):
        self.assertEqual(self.convert(self.disc()), 0, self.said)
        self.assertEqual(self.read("sounds/0023/000.wav"), wav(VALUES, 1, 11025))
        # the second round is the first that has a round before it, and all go on from there
        loop = b"smpl" + struct.pack("<I9I6I", 60, 0, 0, 125000, 60, 0, 0, 0, 1, 0, 0, 0, 28, 55, 0, 0)
        self.assertEqual(self.read("sounds/0023/001.wav"), wav(VALUES * 2, 1, 8000, loop))
        self.assertEqual(self.read("sounds/list.txt"), b"23 0 16\n23 1 16\n424 0 16\n424 1 16\n")
        self.assertEqual(sorted(os.listdir(os.path.join(self.data, "sounds"))), ["0023", "list.txt"])   # the effects are ours
        for number in (VOICES, EFFECTS):
            self.assertEqual(self.read("entries/%04d.bin" % number), b"")

    def test_music(self):
        self.assertEqual(self.convert(self.disc()), 0, self.said)
        values = 18 * 8 * 28 * SONG_SECTORS
        self.assertEqual(sorted(os.listdir(os.path.join(self.data, "music"))), SUNG)   # the battles' own songs are ours
        for name in SUNG:
            self.assertEqual(sorted(os.listdir(os.path.join(self.data, "music", name))), ["00.wav", "30.wav"])
            self.assertEqual(self.read("music/%s/00.wav" % name), wav(struct.pack("<h", 1) * values, 1, 18900))

    def test_numbers_of_the_programs(self):
        self.assertEqual(self.convert(self.disc()), 0, self.said)
        self.assertEqual(sorted(os.listdir(os.path.join(self.data, "numbers"))), sorted(name + ".txt" for name in NUMBERS_FILES))
        for name, text in NUMBERS_FILES.items():
            self.assertEqual(self.read("numbers/%s.txt" % name).decode(), text)

    def test_a_program_that_is_cut_short(self):
        self.assertEqual(self.convert(self.disc(**{"GAME.BIN": b"short"})), DISC_FAILED, self.said)
        self.assertEqual(self.convert(self.disc(**{"OVERLAY.DAT": bytes(0x400)})), DISC_FAILED, self.said)

    def test_again_over_old_data_and_what_a_stopped_run_left(self):
        for old in (self.data, self.data + ".new"):
            os.makedirs(old)
            with open(os.path.join(old, "old.bin"), "w"):
                pass
        self.assertEqual(self.convert(self.disc()), 0, self.said)
        self.assertEqual(sorted(os.listdir(self.data)), ["entries", "files.txt", "music", "numbers", "sounds"])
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
