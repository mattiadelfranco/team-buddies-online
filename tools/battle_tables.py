#!/usr/bin/env python3
"""Writes the texts of values/ that are more than a record for each thing, from the disc: how the computer's Buddies decide, the types of
scenery, who begins where, which battles each map has, the maps' settings, the numbers of the game's programs, the voices' pauses.

  battle_tables.py DISC.cue GAME_DATA FOLDER

GAME_DATA is what the converter made of the same disc (its recordings of the voices say how long they are). It was run once to make the
files of this repository, which are the ones to change from then on (values/README.md). tools/tests/test_battle_tables.py proves that the
game makes the same tables of them again. Standard library only.
"""
import math
import os
import re
import struct
import sys

from level_texts import SECTOR, Disc, Reader, parts_of

COMMON, SETTINGS, FIRST_UNITS, BALL_MINDS, FIRST_MINDS, BATTLES = 954, 955, 957, 958, 959, 4
MAPS = 46
PARTS_FROM = 1000                                # a sense with a question from this on joins others

PROGRAM_TABLES = {                               # the file, then: name, address in the console's memory, kind, how many
    "minds": [("senses_of_time", 0x8010E664, "H", 4), ("item_after", 0x800BC054, "b", 19), ("sounds_to_say", 0x8010E69C, "H", 18)],
    "crates": [("pile_of_sides", 0x80118A84, "h", 43), ("sides_of_item", 0x80118ADC, "I", 19), ("sides_of_black", 0x80118B28, "I", 2),
               ("pile_of_black", 0x800B57F4, "B", 10)],
    "match": [("beside_meeting", 0x80053470, "h", 3)],
    "models": [("folders_with_dress", 0x800BD8C0, "H", 7), ("colour_of_flash", 0x800BCB74, "I", 5)],
    "vehicles": [("frames_of_move", 0x80119858, "H", 22), ("walker_parts", 0x80119884, "H", 11), ("boss_parts", 0x801198A0, "I", 11),
                 ("leg_points", 0x80119818, "h", 16), ("thrown_from", 0x800C7404, "h", 3), ("thrown_by", 0x800C740C, "h", 3),
                 ("middle_of_aeroplane", 0x800C6EC4, "h", 3), ("middle_of_walker", 0x800C717C, "h", 3), ("middle_of_boss", 0x800C73FC, "h", 3),
                 ("unshielded_sides", 0x800C7264, "H", 3), ("unshielded_middle", 0x800C726C, "h", 3)],
    "sounds": [("group_of_weapon", 0x80047890, "B", 89), ("people_of_colour", 0x80047978, "B", 10)],
    "weapons": [("sparks_from_boss", 0x800C7A58, "h", 3), ("sparks_to_boss", 0x800C7A60, "h", 3)],
    "buddies": [("middle_of_body", 0x80051DB4, "h", 3), ("feet_down", 0x8005196C, "H", 9), ("colour_of_debris", 0x800B28F0, "I", 62),
                ("footings", 0x800BD918, "H", 44), ("surprises", 0x800B29F8, "B", 8)],
    "map": [("sides_of_parted_body", 0x80053E24, "H", 3), ("middle_of_hidden_crate", 0x80053E2C, "h", 3), ("sun_towards", 0x800B57D8, "h", 3),
            ("sun_colour", 0x800B57D0, "h", 3), ("shade", 0x800B57E0, "h", 3)],
    "teams": [("orders_of_four", 0x800B580C, "B", 96), ("orders_of_two", 0x800B586C, "B", 8)],
    "effects": [("puffs", 0x800BC90C, "I", 60), ("flashes", 0x800BC8CC, "I", 12)],
}

SETTINGS_OF_MAP = [                              # name, place in the record, kind, what it is
    ("motion_1", 48, "i", None), ("falling", 52, "i", "how strongly things fall"), ("motion_3", 56, "i", None),
    ("cold_limit", 60, "i", "the usual temperature: units that are colder grow slow"), ("lava_temperature", 64, "i", None),
    ("song", 72, "i", "which song is played"), ("pause", 76, "i", "steps between two crates, where the map's own text says none"),
    ("word_108", 108, "i", None), ("word_112", 112, "i", None),
    ("hidden_toy_1", 124, "h", "a toy that the map itself hides, a record of toys.txt, -1 none"), ("hidden_toy_2", 126, "h", None)]


def heading(mark, *remarks):
    return ["%s 1" % mark, *("# " + remark for remark in remarks), ""]


def joined(values):
    return "/".join(map(str, values))


def text_of(lines):
    return "\n".join(line.rstrip() for line in lines) + "\n"


# ---------------------------------------------------------------- how the computer's Buddies decide
def senses(data, *remarks):
    file = Reader(data)
    count, point_count, part_count = file.take("3I")
    in_lists = [file.number("i") for _ in range(2 * point_count + part_count)]   # each sense's own after those of the one before it
    lines = heading("TBSENSES", *remarks,
                    "A number, then `asks`, a question, and what its answers are worth: answer/points, and what is between two answers is worth what",
                    "is between their points. Or `joins`, how (a question of 1000 or more), and the senses it puts together.")
    for number in range(count):
        first, question, its = file.take("3I")
        joins = question >= PARTS_FROM
        a_word = 1 if joins else 2
        words = [joined(in_lists[a_word * i:a_word * (i + 1)]) for i in range(its)]
        del in_lists[:a_word * its]
        assert first == number, "a sense out of its order: %d for %d" % (first, number)
        lines.append(" ".join([str(number), "joins" if joins else "asks", str(question), *words]))
    assert not in_lists, "lists longer than what the senses take"
    return text_of(lines)


def orders(data):
    file = Reader(data)
    count, part_count = file.take("2I")
    parts = [file.number("i") for _ in range(part_count)]
    lines = heading("TBORDERS", "The orders that a computer's Buddy can give itself, a line each: its number, its sort (which goal carries it out), how long it may",
                    "take in thousandths of a second, a number whose use nobody has found yet, how much it weighs, then the smaller orders it is made of.")
    for _ in range(count):
        number, sort, its, time, unknown, weight = file.take("6i")
        lines.append(" ".join(map(str, (number, sort, time, unknown, weight, *parts[:its]))))
        del parts[:its]
    assert not parts, "a list longer than what the orders take"
    return text_of(lines)


def mind(data):
    file = Reader(data)
    states, way_count = file.take("2I")
    ways = [file.take("3i") for _ in range(way_count)]
    lines = []
    for _ in range(states):
        number, its = file.take("2i")
        lines.append(" ".join(["state", str(number), *map(joined, ways[:its])]))
        del ways[:its]
    assert not ways, "a list longer than what the states take"
    return tuple(lines)


def minds(files):
    """files: what to call each, its parts"""
    known, uses = {}, []
    for called, parts in files:
        uses += ["", called]
        uses += ["type %s %d" % (name, known.setdefault(mind(data), len(known))) for name, data in parts]
    lines = heading("TBMINDS", "How the computer's units decide. A mind has states: `state`, its number, then for each way out of it sense/order/next state",
                    "(senses.txt, orders.txt). After them which mind each type of unit has, in the order of units.txt: `ball` in Bomb Ball, then map by map.")
    for states, number in known.items():
        lines += ["mind %d" % number, *states, ""]
    return text_of(lines + uses[1:])


# ---------------------------------------------------------------- the rest
def scenery(data):
    file = Reader(data)
    _, count, gift_count = file.take("3I")
    rows = [file.take("32s8i") for _ in range(count)]
    gifts = [file.take("Hxxi") for _ in range(gift_count)]
    lines = heading("TBSCENERY", "The types of scenery, in the order the maps number them: a name, flags, life, how much of its warmth it keeps (of 4096), the chance that it",
                    "leaves something behind, a number whose use nobody has found yet, how strong the blast is when it breaks, then what it can leave:",
                    "a toy (a record of toys.txt)/how many.")
    for name, flags, life, warmth, its, first, chance, unknown, blast in rows:
        called = re.sub(r"[^A-Z0-9_.]", "_", name.split(b"\0")[0].decode("ascii", "replace").upper()) or "-"
        lines.append(" ".join(map(str, (called, flags, life, warmth, chance, unknown, blast, *map(joined, gifts[first:first + its])))))
    return text_of(lines)


def first_units(data):
    file = Reader(data)
    row_count, team_count = file.take("2I")
    rows, teams = [file.take("2I") for _ in range(row_count)], [file.take("2I") for _ in range(team_count)]
    unit_count = max(first + count for count, first in teams)
    units = [file.take("Hxx3i") for _ in range(unit_count)]
    lines = heading("TBFIRSTUNITS", "Who each team begins with. `row` begins a way to start, which a battle has by its number, and `team` a team of it: for each unit",
                    "its type (units.txt)/its weapon (weapons.txt)/its vehicle (vehicles.txt), -1 none/1 when it has a crate in its arms.")
    for number, (count, first) in enumerate(rows):
        lines.append("row %d" % number)
        lines += [" ".join(["team", *map(joined, units[at:at + its])]) for its, at in teams[first:first + count]]
    return text_of(lines)


def battles(data):
    lines = heading("TBBATTLES", "The battles that each map has: its number, then for each of them the type/for how many teams at most/whose rules (levels/rules_NN.txt).")
    for number in range(struct.unpack_from("<H", data, 2)[0]):
        count, first = struct.unpack_from("<2H", data, 4 + 4 * number)
        its = [struct.unpack_from("<2BH", data, 4 * (first + i)) for i in range(count)]
        if its:
            lines.append(" ".join([str(number), *(joined((kind, teams, rules)) for teams, kind, rules in its)]))
    return text_of(lines)


def maps(data):
    lines = ["# The settings of the maps, by the map's number. When crates and power-ups fall there is in levels/map_NN.txt.", "#"]
    lines += ["# %s: %s" % (name, about) for name, _, _, about in SETTINGS_OF_MAP if about]
    for number in range(struct.unpack_from("<H", data)[0]):
        lines += ["", "[%d]" % number]
        lines += ["%s %d" % (name, struct.unpack_from("<" + kind, data, 4 + 128 * number + at)[0]) for name, at, kind, _ in SETTINGS_OF_MAP]
    return text_of(lines)


# ---------------------------------------------------------------- the game's programs
class Programs:
    def __init__(self, disc):
        root = disc.read(16, SECTOR)[156:190]
        self.disc, self.root = disc, disc.read(*struct.unpack_from("<I4xI", root, 2))
        self.rows = {}
        listed = self.file("OVERLAY.DAT")
        for at in range(0, 8 * 48, 48):
            name = listed[at:at + 16].split(b"\0")[0].strip(b"\\").split(b".")[0].decode("ascii", "replace")
            place, size = struct.unpack_from("<2I", listed, at + 32)
            if name in ("SYS", "ENG", "GAME"):
                self.rows[name] = (place, self.file(name + ".BIN")[:size])

    def file(self, name):
        at = 0
        while at < len(self.root):
            length = self.root[at]
            if not length:
                at = (at // SECTOR + 1) * SECTOR
                continue
            if self.root[at + 33:at + 33 + self.root[at + 32]].split(b";")[0] == name.encode():
                return self.disc.read(*struct.unpack_from("<I4xI", self.root, at + 2))
            at += length
        raise SystemExit("no %s on the disc" % name)

    def numbers(self, address, kind, count):
        # those of the pictures and the battle lie at the same places as the menus', which are not among the rows
        for begins, data in self.rows.values():
            if begins <= address < begins + len(data):
                return struct.unpack_from("<%d%s" % (count, kind), data, address - begins)
        raise SystemExit("no program has %08x" % address)


def numbers(programs, subject):
    lines = ["TBNUMBERS 1", "# Numbers of the battles: a table a line. What each is for: game/data/%s_numbers.h." % NAMES.get(subject, subject), ""]
    for name, address, kind, count in PROGRAM_TABLES[subject]:
        lines.append(" ".join([name, *map(str, programs.numbers(address, kind, count))]))
    return text_of(lines)


NAMES = {"minds": "mind", "crates": "crate", "models": "model", "vehicles": "vehicle", "sounds": "sound", "weapons": "weapon", "buddies": "buddy",
         "teams": "team", "effects": "effect"}


# ---------------------------------------------------------------- the sounds
VOICES, SPEAKERS, PEOPLES, HABITS = 71, 70, range(62, 70), 5110
LANGUAGES = [(19, 23), (20, 136), (21, 282)]     # the list of the voices, the first file of them


def seconds_of(path):
    with open(path, "rb") as file:
        data = file.read()
    rate = struct.unpack_from("<I", data, data.index(b"fmt ") + 12)[0]
    return struct.unpack_from("<I", data, data.index(b"data") + 4)[0] / 2 / rate


def recordings(disc, game_data):
    """-> for each voice how long the peoples' recordings of it are, in every language"""
    with open(os.path.join(game_data, "sounds", "list.txt"), encoding="ascii") as text:
        in_file = {}
        for line in text:
            number = int(line.split()[0])
            in_file[number] = in_file.get(number, 0) + 1
    found = [[] for _ in range(VOICES)]
    for listed, first_file in LANGUAGES:
        data = disc.entry(listed)
        for speaker in PEOPLES:
            file, place = first_file + struct.unpack_from("<H", data, 2 * speaker)[0], 0
            for voice in range(VOICES):
                for _ in range(data[2 * SPEAKERS + speaker * VOICES + voice]):
                    if place == in_file.get(file, 0):
                        file, place = file + 1, 0
                    if place < in_file.get(file, 0):
                        found[voice].append(seconds_of(os.path.join(game_data, "sounds", "%04d" % file, "%03d.wav" % place)))
                    place += 1
    return found


def voices(disc, game_data):
    lines = heading("TBVOICES", "What the Buddies say, a line each: its number, for how many seconds no one of the same people says it again, the sign that is shown over",
                    "who says it (below 0, else none), and for how many steps of the battle, 25 a second, who says it is speaking: 0, no one ever says it.",
                    "The recordings are the player's own disc's, if there is one: without it the Buddies say all this in silence.")
    habits = disc.entry(LANGUAGES[0][0])[HABITS:]
    for voice, lengths in enumerate(recordings(disc, game_data)):
        pause, sign = struct.unpack_from("<2xBb", habits, 4 * voice)
        lines.append("%d %d %d %d" % (voice, pause, sign, math.ceil(max(lengths, default=0) * 25)))
        print("voice %d: %d recordings, %s" % (voice, len(lengths), " ".join("%.2f" % one for one in sorted(lengths))), file=sys.stderr)
    return text_of(lines)


def weapon_sounds(data):
    names = ("shot", "loading", "hit", "falls", "burst")
    lines = heading("TBWEAPONSOUNDS", "Which sounds each group of weapons has: its number (group_of_weapon in numbers_sounds.txt), then their names. The groups that have",
                    "none are not here.")
    lines += [" ".join([str(group), *(name for bit, name in enumerate(names) if mask >> bit & 1)]) for group, mask in enumerate(data[:89]) if mask & 31]
    return text_of(lines)


def main():
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)
    disc = Disc(sys.argv[1])
    common, programs = dict(parts_of(disc.entry(COMMON))), Programs(disc)
    files = {
        "senses.txt": senses(common["PERCEPT.BIN"], "What a computer's Buddy asks itself about the world."),
        "senses_of_time.txt": senses(common["ATTITUDE.BIN"], "Four senses for each map, in the maps' order, which take the place of those named in numbers_minds.txt; a set after them is for",
                                     "battles without a player."),
        "orders.txt": orders(common["ACTION.BIN"]),
        "minds.txt": minds([("ball", parts_of(disc.entry(BALL_MINDS))), *(("map %d" % number, parts_of(disc.entry(FIRST_MINDS + number))) for number in range(MAPS))]),
        "scenery.txt": scenery(common["STATICS.BIN"]),
        "first_units.txt": first_units(disc.entry(FIRST_UNITS)),
        "battles.txt": battles(disc.entry(BATTLES)),
        "maps.txt": maps(dict(parts_of(disc.entry(SETTINGS)))["LEVELS.BIN"]),
        "voices.txt": voices(disc, sys.argv[2]),
        "weapon_sounds.txt": weapon_sounds(disc.entry(22)),
        **{"numbers_%s.txt" % subject: numbers(programs, subject) for subject in PROGRAM_TABLES},
    }
    for name, text in files.items():
        with open(os.path.join(sys.argv[3], name), "w", encoding="ascii", newline="\n") as out:
            out.write(text)


if __name__ == "__main__":
    main()
