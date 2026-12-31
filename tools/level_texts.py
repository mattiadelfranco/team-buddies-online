#!/usr/bin/env python3
"""Writes levels/map_NN.txt, how the game's maps are laid out, and levels/rules_NN.txt, the rules of the battles and missions, from the
disc (levels/README.md says what the files hold).

  level_texts.py DISC.cue FOLDER

It was run once to make the files of this repository, which are the ones to change from then on. No picture, colour, model,
sound or word of the disc goes into them. tools/tests/test_level_text.py proves that the game makes the same level of them again.
Standard library only.
"""
import os
import re
import struct
import sys

import rule_texts

SECTOR, RAW_SECTOR, RAW_HEAD = 2048, 2352, 24
FIRST_ENTRY = 513
SETTINGS_ENTRY = 955                             # of all the maps: its first part is LEVELS.BIN
MAPS = [number for number in range(46) if number != 33]   # that one is the lobby, which nothing opens
KNOWN_TILES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "shared", "ground", "known_tiles.inc")
LISTED = b"PMAS"                                 # how the ground's pictures begin in a level that was made of a text
NO_WAY_ON = 46340                                # the distance after the last point of a line that ends


# ---------------------------------------------------------------- the disc
class Disc:
    def __init__(self, cue):
        name = re.search(r'FILE\s+"([^"]+)"', open(cue, encoding="utf-8", errors="replace").read()).group(1)
        self.image = open(os.path.join(os.path.dirname(cue), name), "rb")
        root = self.read(16, SECTOR)[156:190]
        place, size = struct.unpack_from("<I", root, 2)[0], struct.unpack_from("<I", root, 10)[0]
        self.archive = self.find(self.read(place, size), b"BUDDIES.DAT")

    def read(self, sector, size):
        out = b""
        for number in range(sector, sector + (size + SECTOR - 1) // SECTOR):
            self.image.seek(number * RAW_SECTOR + RAW_HEAD)
            out += self.image.read(SECTOR)
        return out[:size]

    @staticmethod
    def find(folder, name):
        at = 0
        while at < len(folder):
            length = folder[at]
            if not length:
                at = (at // SECTOR + 1) * SECTOR
                continue
            if folder[at + 33:at + 33 + folder[at + 32]].split(b";")[0] == name:
                return struct.unpack_from("<I", folder, at + 2)[0]
            at += length
        raise SystemExit("no BUDDIES.DAT on the disc")

    def entry(self, number):
        sector, size = struct.unpack("<II", self.read(self.archive, SECTOR * 6)[4 + 8 * number:12 + 8 * number])
        return self.read(self.archive + sector, size)


# ---------------------------------------------------------------- the level's files
class Reader:
    def __init__(self, data, at=0):
        self.data, self.at = data, at

    def take(self, layout):
        values = struct.unpack_from("<" + layout, self.data, self.at)
        self.at += struct.calcsize("<" + layout)
        return values

    def number(self, layout="H"):
        return self.take(layout)[0]


def parts_of(bind):
    count = struct.unpack_from("<I", bind, 4)[0]
    for i in range(count):
        name, at, size = struct.unpack_from("<32sII", bind, 8 + 40 * i)
        yield name.split(b"\0")[0].decode("ascii"), bind[at:at + size]


TURNS = [(0, (63, 0, 0, 63)), (0, (0, 63, 63, 0)), (1, (0, 63, -63, 0)), (1, (-63, 0, 0, 63)),
         (2, (63, 0, 0, -63)), (2, (0, -63, 63, 0)), (3, (-63, 0, 0, -63)), (3, (0, -63, -63, 0))]


def hash_of(numbers):
    """The one that shared/ground/tile_look.cpp knows a picture by"""
    value = 0xCBF29CE484222325
    for number in numbers:
        value = (value ^ number) * 0x100000001B3 & 0xFFFFFFFFFFFFFFFF
    return value


class Pictures:
    """The cells of the level's big picture that its squares show, each with a palette: numbered as they come."""
    def __init__(self, file):
        self.file, self.known = file, {}

    def token(self, x, y, sides, palette):
        turn = TURNS.index(((x % 64 == 63) + 2 * (y % 64 == 63), sides))
        cell = (x // 64, y // 64, palette)
        return "%d%s" % (self.known.setdefault(cell, len(self.known)), "abcdefgh"[turn])

    def names(self):
        with open(KNOWN_TILES, encoding="utf-8") as table:
            name_of = {(int(dots, 16), int(colours, 16)): name for name, dots, colours in
                       re.findall(r'^{"([^"]+)", 0x([0-9A-F]+)ull, 0x([0-9A-F]+)ull', table.read(), re.MULTILINE)}
        hashes = self.listed if self.file[:4] == LISTED else self.measured
        return [name_of[hashes(cell)] for cell in self.known]

    def listed(self, cell):
        """Of a file that the game made of a text (game/data/ground_pictures.cpp)"""
        return struct.unpack_from("<QQ", self.file, 32 + 16 * cell[0])

    def measured(self, cell):
        """Of the disc's .TIM: its colours, then its dots, two a byte"""
        across, down, palette = cell
        size, _, _, in_row, _ = struct.unpack_from("<I4H", self.file, 8)
        colours = struct.unpack_from("<%dH" % in_row, self.file, 20 + 2 * in_row * palette)
        wide, dots = struct.unpack_from("<H", self.file, 8 + size + 8)[0] * 2, self.file[8 + size + 12:]
        rows = (dots[(down * 64 + row) * wide + across * 32:][:32] for row in range(64))
        return hash_of(dot for row in rows for pair in row for dot in (pair & 15, pair >> 4)), hash_of(colour & 0x7FFF for colour in colours)


class Text:
    def __init__(self):
        self.lines = []

    def section(self, name, about, lines):
        lines = list(lines)
        if lines:
            self.lines += ["", *("# " + line for line in about.split("\n")), "[%s]" % name, *lines]


def spaced(values):
    return " ".join(str(value) for value in values)


def rows(values, wide):
    return [spaced(values[at:at + wide]) for at in range(0, len(values), wide)]


def terrain(text, data, ground):
    file = Reader(data, 4)
    model_count, thing_count, wide, deep = file.take("4H")
    wide, deep = wide - 1, deep - 1
    models = [file.take("32s")[0].split(b"\0")[0].decode("ascii") for _ in range(model_count)]
    things = [file.take("I4h2hi") for _ in range(thing_count)]
    vehicles = [file.take("10h") for _ in range(file.number())]
    heights = file.take("%dh" % ((wide + 1) * (deep + 1)))
    pictures, squares, folds = Pictures(ground), [], []
    for place in range(wide * deep):
        x, y, *sides, palette, _, fold = file.take("HB4bB16sI")
        squares.append(pictures.token(x, y, tuple(sides), palette))
        column, row = place % wide, place // wide
        corner = [heights[(row + down) * (wide + 1) + column + across] for down in (0, 1) for across in (0, 1)]
        if fold != (3 if abs(corner[0] - corner[3]) > abs(corner[1] - corner[2]) else 0):
            folds.append(spaced((column, row, fold)))
    file.at += 4 * wide * deep                     # a second table of the ground's kinds, which the game never reads
    frames = []
    for _ in range(file.number("h")):
        x, y, *sides, palette, _ = file.take("HB4bB4s")
        frames.append(pictures.token(x, y, tuple(sides), palette))
    moving = []
    for _ in range(file.number()):
        place, how, _, _, _, count, _, first = file.take("HBBHHHHI")
        moving.append(spaced((place % wide, place // wide, how, first, count)))

    text.lines.append("squares %d %d" % (wide, deep))
    text.section("heights", "How high the corners of the squares are, 8 as high as a square is wide: a row of corners a line", rows(heights, wide + 1))
    text.section("pictures", "The pictures of the ground on this map, numbered from 0, by their names (shared/ground/known_tiles.inc)",
                 pictures.names())
    text.section("squares", "What each square shows: a picture's number, and which way it lies (a to h)", rows(squares, wide))
    text.section("folds", "The squares not folded along the diagonal that is nearer to level: column, row, fold (0 or 3)", folds)
    text.section("frames", "The pictures of the squares that move, numbered from 0 on, 16 a line", rows(frames, 16))
    text.section("moving squares", "Column, row, how it moves, its first frame, how many", moving)
    text.section("models", "The models that stand on the map, by the names they have on the disc", models)
    text.section("things", "What stands on the map: model, x, height, z (8 a square, z from the far side), type, tilt, turned (4096 all round)",
                 [spaced((models[model], x, y, z, kind, tilt, turned & 0xFFFF)) for model, x, y, z, kind, tilt, turned, _ in things])
    text.section("vehicles", "Vehicles and turrets: x, height, z, type, turned",
                 [spaced((x, y, z, kind, turned & 0xFFFF)) for _, _, x, y, z, kind, _, turned, _, _ in vehicles])
    return wide, deep


def grid(values, wide):
    return ["".join("%x" % value if value else "." for value in values[at:at + wide]) for at in range(0, len(values), wide)]


def kinds(text, data, wide, deep):
    cells, file = data[:4 * wide * deep], Reader(data, 4 * wide * deep)
    text.section("ground", "What the ground is, four to a square: . plain, 1 ice, 2 snow or sand, 3 water, 4 lava, 5 mud, 7 poison",
                 grid([cell & 15 for cell in cells], 2 * wide))
    text.section("areas", "Where the computer's units go, four to a square: twice the area's number (0 all but a few maps), and 1 more where they don't",
                 grid([cell >> 4 for cell in cells], 2 * wide))
    ways = []
    for area in range(8):
        count, _ = file.take("2H")
        ways += [spaced((area, *file.take("2H"))) for _ in range(count)]
    text.section("ways", "From an area, to another, through which tunnel", ways)


def zone_line(cells, wide):
    runs = []
    for cell in cells:
        row, column = divmod(cell, 2 * wide)
        if runs and runs[-1][0] == row and runs[-1][2] + 1 == column:
            runs[-1][2] = column
        else:
            runs.append([row, column, column])
    return " ".join("%d:%d-%d" % tuple(run) for run in runs)


def line_points(file, count):
    points = [file.take("4hI") for _ in range(count)]
    return points[-1][4] == NO_WAY_ON, [spaced(point[:4]) for point in points]


def placements(text, data, wide):
    begins = struct.unpack_from("<17I", data, 8)

    def part(number):
        return Reader(data, 8 + begins[number])

    def records(number, layout, pick):
        file = part(number)
        return [spaced(pick(*file.take(layout))) for _ in range(file.number("I"))]

    place = "x, z (512 a square, from the middle of the map)"
    text.section("bases", "The teams' pads, then those that are nobody's: " + place, records(0, "4h", lambda x, z, *_: (x, z)))
    text.section("endings", "Where the winners meet, one of them by chance: " + place, records(1, "4h", lambda x, _, z, __: (x, z)))
    text.section("lying toys", "What lies there from the start: x, z, which", records(2, "4h", lambda x, _, z, which: (x, z, which)))
    file = part(3)
    zones = []
    for _ in range(file.number("I")):
        count = file.number("I")
        zones.append(zone_line(file.take("%dH" % count), wide))
        file.at += count % 2 * 2
    text.section("crate zones", "Where crates fall, a line a zone, four places to a square: row:first column-last column", zones)
    text.section("litter", place, records(4, "4h", lambda x, _, z, __: (x, z)))
    file = part(6)
    count, _ = file.take("2H")
    text.section("units", "Type, side, round (0 none), x, z", [spaced(file.take("H2B2h")) for _ in range(count)])
    file = part(7)
    outlines = []
    for _ in range(file.number("I")):
        ends, points = line_points(file, file.number("I"))
        outlines += ["open" if ends else "closed", *points]
    text.section("outlines", "The ways round what stands in the way, closed or open: x, z of a point, and the way out from there (4096 long)", outlines)
    text.section("tunnels", "To which tunnel, kind (256 more: open), first column and row, last column and row, four places to a square",
                 records(10, "6H", lambda *values: values))
    text.section("powerups", "Where power-ups come: x, z", records(12, "2h", lambda *values: values))
    text.section("posts ahead", "Where the computer's units wait: x, z, a number of unknown meaning", records(14, "4h", lambda x, _, z, word: (x, z, word)))
    text.section("posts at home", "The same, near their base", records(15, "4h", lambda x, _, z, word: (x, z, word)))
    file = part(16)
    rounds = []
    for _ in range(file.number("I")):
        file.number("I")
        ends, points = line_points(file, file.number("I"))
        rounds += ["open" if ends else "closed", *points]
    text.section("rounds", "The ways that units walk, as the outlines", rounds)


def edges(text, data):
    file, lines = Reader(data), []
    for _ in range(file.number("I")):
        count, sectors, outline = file.take("H2B")
        corners = [file.take("4h") for _ in range(count)]
        outward = [file.take("4h") for _ in range(count)]
        beside, lists = {}, []
        for _ in range(sectors):
            _, sector, _, edge_count = file.take("I2BH")
            in_sector = [file.take("4B") for _ in range(edge_count)]
            beside.update((first, points) for first, _, *points in in_sector)
            lists.append("sector " + spaced((sector, *(edge[0] for edge in in_sector))))
        lines.append("outline %d" % outline)
        lines += [spaced((x, y, z, outward[i][0], outward[i][2], *beside[i])) for i, (x, y, z, _) in enumerate(corners[:-1])]
        lines += ["end " + spaced(corners[-1][:3]), *lists]
    text.section("edges", "The edges of high land, each with its outline's number. A corner: x, height, z, the way out from the edge to the next\n"
                 "corner (x, z, 4096 long), and the outline's points nearest to both. After the last one, the edges near each part of the\n"
                 "map of 8 x 8 squares: its number, then theirs", lines)


def times(text, settings, number):
    """When crates and power-ups fall on a map: of its record in the settings, which rows of the tables behind the records are its own"""
    maps = Reader(settings).number()
    counts = 4 + maps * 128
    powerups, toys = struct.unpack_from("<2I", settings, counts)
    first_powerup, first_toy = counts + 8, counts + 8 + powerups * 28
    first_crates = first_toy + toys * 4 + 4
    record = 4 + number * 128

    def rows(place, first_row, width):
        count, first = struct.unpack_from("<2I", settings, record + place)
        return [struct.unpack_from("<%di" % width, settings, first_row + (first + i) * width * 4) for i in range(count)]

    text.section("powerup times", "When they come, a line for each place: once or again and again, every so many seconds, from and to when (0: without an\n"
                 "end), the toys, one of them by chance",
                 [spaced(("once" if once else "again", every, start, end, *struct.unpack_from("<%dI" % count, settings, first_toy + first * 4)))
                  for once, every, start, end, _, first, count in rows(100, first_powerup, 7)])
    text.section("crate times", "When crates fall, a line for each crate zone, normal and mega ones: how many as the battle begins, then from and to\n"
                 "when (steps of 25 a second; to: 0 none at all, below 0 without an end), a crate every so many steps, the most in the zone",
                 [spaced(("normal", *row[0::2], "mega", *row[1::2])) for row in rows(116, first_crates, 10)])


def level_text(bind, settings, number):
    parts = list(parts_of(bind))
    text = Text()
    text.lines += ["TBLEVEL 1", "name " + parts[3][0].rsplit(".", 1)[0]]
    wide, deep = terrain(text, parts[4][1], parts[0][1])
    kinds(text, parts[6][1], wide, deep)
    placements(text, parts[3][1], wide)
    times(text, settings, number)
    edges(text, parts[5][1])
    return "\n".join(text.lines) + "\n"


def main():
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    disc = Disc(sys.argv[1])
    settings = dict(parts_of(disc.entry(SETTINGS_ENTRY)))["LEVELS.BIN"]
    files = {"map_%02d.txt" % number: level_text(disc.entry(FIRST_ENTRY + number), settings, number) for number in MAPS}
    files.update(("rules_%02d.txt" % number, rule_texts.rules_text(disc.entry(rule_texts.FIRST_ENTRY + number))) for number in range(rule_texts.SCRIPTS))
    for name, text in files.items():
        with open(os.path.join(sys.argv[2], name), "w", encoding="ascii", newline="\n") as out:
            out.write(text)


if __name__ == "__main__":
    main()
