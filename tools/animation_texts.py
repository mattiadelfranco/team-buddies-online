#!/usr/bin/env python3
"""Writes animations/, how the units, the weapons and the walking vehicles move, from the disc (animations/README.md says what the files
hold).

  animation_texts.py DISC.cue FOLDER       a text for each file of poses that a battle can use, and moves.txt

It was run once to make the files of this repository, which are the ones to change from then on. Only numbers and the names of the bones
come from the disc. Standard library only.
"""
import os
import struct
import sys

from level_texts import Disc

FIRST_ENTRY = 956                                # with the moves of the battles; after it come the folders of what they show
MOVES = "R_ANIMATIONS.BIN"
NOT_IN_BATTLES = "_DISK"                         # six that nothing reads
MAGIC, HEAD, NAME, POSE = b"PAD0", 8, 32, 8
KINDS = {0x0002: "laden", 0x0004: "jump", 0x0008: "kick", 0x0010: "idle", 0x0020: "lookout", 0x0040: "victory", 0x0080: "order", 0x0100: "celebrate",
         0x0400: "brake", 0x1000: "death", 0x2000: "sort_10", 0x4000: "defeat"}
ALL_KINDS, OF_BUDDY = sum(KINDS), 0x0200
BODIES, LIKE_BUDDY = {1: "animal", 2: "other", 4: "buddy"}, 8   # what a type of unit says about its body, and that its moves are the Buddy's
WHOSE = {"AGENT0": "Buddy", "AGENT1": "cyborg", "AGENT3": "medic", "AGENT4": "dog", "AGENT5": "pig", "AGENT6": "camel", "AGENT7": "cat",
         "AGENT8": "polar bear", "AGENT9": "penguin", "AGENT10": "lion", "AGENT11": "ram", "AGENT12": "monkey", "AGENT13": "bull", "AGENT14": "elephant",
         "AGENT15": "bird", "AGENT16": "lizard", "AGENT17": "horse", "AGENT18": "seal", "AGENT19": "commando", "AGENT20": "sheep", "AGENT21": "ghost",
         "AGENT22": "ninja", "AGENT23": "stealth Buddy", "AGENT24": "super Buddy", "AGENT25": "dog with a bomb", "AGENT26": "Hooley",
         "AGENT27": "boss of the Mad Mechs", "AGENT28": "grizzly", "MECH": "the vehicles that walk", "BADDIE_BOSS": "the big boss"}


# ---------------------------------------------------------------- a file made of parts
def parts_of(data):
    """(name, where it begins, how long it is) of each"""
    if data[:4] != b"BIND":
        return []
    rows = [struct.unpack_from("<32sII", data, 8 + 40 * i) for i in range(struct.unpack_from("<I", data, 4)[0])]
    return [(name.split(b"\0")[0].decode("latin-1"), at, size) for name, at, size in rows]


# ---------------------------------------------------------------- poses
def name_of(part):
    return part.lstrip("\\")[:-4]


def is_poses(part, data):
    return part.upper().endswith(".PAD") and data[:4] == MAGIC


def signed(value, bits):
    return value - (1 << bits) if value >> bits - 1 & 1 else value


def unpack(pose):
    """Three angles and three places from 8 bytes: an angle has 8 bits and counts the other way round, a place has 13"""
    first, second = struct.unpack("<II", pose)
    turns = [-(first >> shift & 0xFF) * 16 & 4095 for shift in (16, 8, 0)]
    x = (first >> 24) << 6 | second >> 26
    return turns + [signed(value & 0x1FFF, 13) for value in (x, second >> 13, second)]


def bones_of(poses):
    """The name of each bone, and where its poses begin"""
    count, bones = struct.unpack_from("<4xHH", poses)
    for i in range(bones):
        at = HEAD + i * (NAME + count * POSE)
        yield poses[at:at + NAME], at + NAME


def text_of_poses(name, poses, moves):
    count = struct.unpack_from("<4xH", poses)[0]
    lines = ["# %s: %s" % (name, WHOSE.get(name, "a way to hold a weapon"))]
    lines += ["# poses %d to %d: %s" % (first, last, move) for first, last, move in moves]
    lines.append("poses %d" % count)
    for bone, at in bones_of(poses):
        lines.append("bone " + bone.split(b"\0")[0].decode("latin-1"))
        lines += [" ".join(map(str, unpack(poses[at + i * POSE:at + (i + 1) * POSE]))) for i in range(count)]
    return "\n".join(lines) + "\n"


# ---------------------------------------------------------------- moves
def units_of(moves):
    """(type of unit, its poses' number, what it says about itself, where the rows of its moves are) of every type; the rows are
    ("walk" or None, where)"""
    kinds, walks = struct.unpack_from("<2xHH", moves)
    for unit in range(kinds):
        poses, flags, first_walk, first_move, walk_count, move_count = struct.unpack_from("<6H", moves, 8 + 12 * unit)
        rows = [("walk", 8 + 12 * (kinds + first_walk + i)) for i in range(walk_count)]
        yield unit, poses, flags, rows + [(None, 8 + 12 * (kinds + walks) + 8 * (first_move + i)) for i in range(move_count)]


def line_of_move(moves, walk, at):
    """Its words in moves.txt"""
    if walk:
        numbers, flags, named = struct.unpack_from("<4H", moves, at), struct.unpack_from("<10xH", moves, at)[0], 0
    else:
        numbers, flags = struct.unpack_from("<2H", moves, at), struct.unpack_from("<6xH", moves, at)[0]
        named = flags & ALL_KINDS if flags & ALL_KINDS in KINDS else 0
        walk = KINDS.get(named, "other")
    return [walk, *map(str, numbers), "buddy" if flags & OF_BUDDY else "own", str(flags & ~named & ~OF_BUDDY)]


def text_of_moves(moves):
    lines = ["# Which poses the moves of each type of unit go through (README.md)"]
    for unit, poses, flags, rows in units_of(moves):
        if flags & LIKE_BUDDY:
            lines.append("\nunit %d like 1" % unit)
        elif rows or flags or poses:
            whose = WHOSE.get("AGENT%d" % poses)
            lines.append("\nunit %d AGENT%d %s" % (unit, poses, BODIES[flags]) + ("   # " + whose if whose else ""))
            lines += [" ".join(line_of_move(moves, *row)) for row in rows]
    return "\n".join(lines) + "\n"


def moves_by_file(moves):
    """For each file of poses its moves, for the remarks: (first, last, what it is)"""
    found = {}
    for _, poses, flags, rows in units_of(moves):
        for row in rows if not flags & LIKE_BUDDY else []:
            words = line_of_move(moves, *row)
            numbers = list(map(int, words[1:-2]))
            name = "AGENT0" if words[-2] == "buddy" else "AGENT%d" % poses
            found.setdefault(name, {}).setdefault((numbers[0], numbers[-1]), set()).add(words[0])
    return {name: sorted((first, last, ", ".join(sorted(kinds))) for (first, last), kinds in ranges.items()) for name, ranges in found.items()}


# ---------------------------------------------------------------- all of them
def texts_of(entries):
    poses, moves = {}, None
    for data in entries:
        for part, at, size in parts_of(data):
            its = data[at:at + size]
            if part == MOVES:
                moves = its
            elif is_poses(part, its) and poses.setdefault(name_of(part), its) != its:
                sys.exit("the disc has two different files %s" % part)
    by_file = moves_by_file(moves)
    texts = {name: text_of_poses(name, its, by_file.get(name, [])) for name, its in poses.items() if not name.endswith(NOT_IN_BATTLES)}
    return {**texts, "moves": text_of_moves(moves)}


def main(cue, folder):
    disc = Disc(cue)
    os.makedirs(folder, exist_ok=True)
    count = struct.unpack("<2xH", disc.read(disc.archive, 4))[0]
    for name, text in texts_of(disc.entry(number) for number in range(FIRST_ENTRY, count)).items():
        with open(os.path.join(folder, name + ".txt"), "w", encoding="utf-8", newline="\n") as file:
            file.write(text)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
