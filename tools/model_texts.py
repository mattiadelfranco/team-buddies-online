#!/usr/bin/env python3
"""Writes models/, the measures and the names of the models and pictures of the battles' things, from the game's data files
(models/README.md says what the texts hold).

  model_texts.py GAME_DATA FOLDER

GAME_DATA is what the converter made of the disc, with the measures in it (converter/measures.h). It was run once to make the files of
this repository, which are the ones to change from then on. No shape, dot or colour of the disc goes into them. It ends with a count of
what it wrote, and of what it found that the texts have no place for. Standard library only.
"""
import collections
import os
import struct
import sys

from animation_texts import parts_of, unpack

SCREEN, BALL, UNITS, WEAPONS, VEHICLES = range(3), 3, (*range(1005, 1059), *range(1205, 1254)), range(1059, 1121), range(1121, 1205)
FIRST_LEVEL, LEVELS, LOBBY = 513, 46, 33
PICTURES, MODELS = 1, 2                          # the parts of a level that have them
MEASURED_PICTURE, MEASURED_MODEL = b"PMAS", 0x8001
MODEL_HEAD, PART_HEAD = 36, 72
MESHES_KEPT = 2                                  # a battle uses no other: the finest, and the next one or the wreck
GROUPS = ("screen", "units", "weapons", "vehicles", "scenery")


def letters(data):
    return data.split(b"\0")[0].decode("latin-1")


class Texts:
    def __init__(self):
        self.pictures = {}                       # what the text says of it: its name there
        self.names = set()
        self.models = {group: {} for group in GROUPS}
        self.files = []
        self.odd = collections.Counter()

    def called(self, name, kind):
        """The name, or with a number after it where another one has that"""
        number, free = 1, name
        while (kind, free) in self.names:
            number += 1
            free = "%s~%d" % (name, number)
        self.names.add((kind, free))
        return free

    # ---------------------------------------------------------------- a picture
    def picture(self, part, data):
        width, height, left, top, colours, rows, dots = struct.unpack_from("<7I", data, 4)
        name = part.replace("/", "\\").split("\\")[-1].rsplit(".", 1)[0].upper()
        said = "%d %d  %d %d  %d %d  %08X" % (width, height, left, top, colours, rows, dots)
        if (name, said) not in self.pictures:
            self.pictures[name, said] = self.called(name, "picture")
        return self.pictures[name, said]

    # ---------------------------------------------------------------- a model
    def part(self, data, at):
        head = struct.unpack_from("<I", data, at)[0] & ~1
        if head != PART_HEAD:
            self.odd["a part with a head of %d bytes" % head] += 1
        turns = unpack(data[at + 4:at + 12])
        colour, *box = struct.unpack_from("<I8h", data, at + 12)
        if struct.pack("<II", *packed(turns)) != data[at + 4:at + 12]:
            self.odd["a place that is not the same again"] += 1
        self.odd["highest byte of a colour %02X" % (colour >> 24)] += 1
        self.odd["fourth numbers of a box %d %d" % (box[3], box[7])] += 1
        picture, bone = letters(data[at + 32:at + 40]), letters(data[at + 40:at + 72])
        for text in (picture, bone):
            if " " in text or "#" in text or not text.isprintable():
                self.odd["a name with a letter that a text cannot have"] += 1
        shape = struct.unpack_from("<I", data, at + head)[0]
        numbers = turns[:3], turns[3:], box[:3], box[4:7]
        line = "part %s %s  %06X %s %08X" % (bone or "-", "  ".join(" ".join(map(str, three)) for three in numbers), colour & 0xFFFFFF, picture or "-", shape)
        return line, at + head + 4

    def model(self, group, data):
        name, (meshes, mark) = letters(data), struct.unpack_from("<HH", data, 32)
        if mark != MEASURED_MODEL:
            self.odd["a model without measures"] += 1
            return name
        lines, at = [], MODEL_HEAD
        self.odd["%d meshes" % meshes] += 1
        for number in range(meshes):
            head, half, parts = struct.unpack_from("<IHH", data, at)
            self.odd["the mesh's half word %d" % half] += 1
            mesh = ["mesh %s" % (letters(data[at + 8:at + 40]) or "-")]
            at += head & ~1
            for _ in range(parts):
                line, at = self.part(data, at)
                mesh.append(line)
            if number < MESHES_KEPT:
                lines += mesh
        if at != len(data):
            self.odd["a model with %d bytes more" % (len(data) - at)] += 1
        said = "\n".join(lines)
        for its_group in self.models.values():
            if (name, said) in its_group:
                return its_group[name, said]
        self.models[group][name, said] = self.called(name, "model")
        return self.models[group][name, said]

    # ---------------------------------------------------------------- a file
    def look(self, group, part, data):
        """The line for a part of a file; None: the texts have no place for it"""
        ending = part.rsplit(".", 1)[-1]
        if ending != ending.upper():
            self.odd["an ending in small letters, in %s" % group] += 1
        if ending.upper() in ("TIM", "ICO") and data[:4] == MEASURED_PICTURE:
            return "%s %s" % ("icon" if ending.upper() == "ICO" else "picture", self.picture(part, data))
        if ending.upper() == "LOD":
            return "model " + self.model(group, data)
        if ending.upper() == "PAD":
            return "moves " + part.lstrip("\\").rsplit(".", 1)[0]
        self.odd["left out of %s: %s, %d bytes" % (group, part, len(data))] += 1
        return None

    def file(self, number, group, data):
        lines = [self.look(group, part, data[at:at + size]) for part, at, size in parts_of(data)]
        if not lines:
            self.odd["file %d has no parts, but %d bytes" % (number, len(data))] += 1
        self.files.append((group, number, [line for line in lines if line]))


def packed(pose):
    """The other way round from unpack()"""
    turn, (x, y, z) = [-angle // 16 & 0xFF for angle in pose[:3]], (pose[3] & 0x3FFF, pose[4] & 0x1FFF, pose[5] & 0x1FFF)
    return x >> 6 << 24 | turn[0] << 16 | turn[1] << 8 | turn[2], (x & 0x3F) << 26 | y << 13 | z


def texts_of(entry):
    texts = Texts()
    for number in SCREEN:
        texts.file(number, "screen", entry(number))
    texts.files.append(("screen", BALL, ["model " + texts.model("screen", entry(BALL))]))
    for group, numbers in (("units", UNITS), ("weapons", WEAPONS), ("vehicles", VEHICLES)):
        for number in numbers:
            texts.file(number, group, entry(number))
    for level in range(LEVELS):
        if level != LOBBY:
            data = entry(FIRST_LEVEL + level)
            parts = [data[at:at + size] for _, at, size in parts_of(data)]
            lines = [texts.look("scenery", part, its[at:at + size]) for its in (parts[PICTURES], parts[MODELS]) for part, at, size in parts_of(its)]
            texts.files.append(("scenery", FIRST_LEVEL + level, [line for line in lines if line]))
    return texts


def written(texts):
    """name of the text: what is in it"""
    out = {"pictures": "\n".join("%s  %s" % (called, said) for (_, said), called in texts.pictures.items()) + "\n"}
    for group in GROUPS:
        out[group] = "\n\n".join("model %s\n%s" % (called, said) for (_, said), called in texts.models[group].items()) + "\n"
    out["files"] = "\n\n".join("[%d]\n%s" % (number, "\n".join(lines)) for _, number, lines in texts.files) + "\n"
    return out


def main(game_data, folder):
    def entry(number):
        with open(os.path.join(game_data, "entries", "%04d.bin" % number), "rb") as file:
            return file.read()

    texts = texts_of(entry)
    os.makedirs(folder, exist_ok=True)
    for name, text in written(texts).items():
        with open(os.path.join(folder, name + ".txt"), "w", encoding="utf-8", newline="\n") as file:
            file.write(text)
        print("%s.txt: %d lines, %d bytes" % (name, text.count("\n"), len(text)))
    print("pictures %d, with a number after the name %d" % (len(texts.pictures), sum("~" in name for name in texts.pictures.values())))
    for group in GROUPS:
        names = texts.models[group].values()
        print("%s: models %d, with a number after the name %d" % (group, len(names), sum("~" in name for name in names)))
    for what, count in sorted(texts.odd.items()):
        print("%6d  %s" % (count, what))


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
