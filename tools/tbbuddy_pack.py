#!/usr/bin/env python3
"""Packs and checks Buddy packs (.tbbuddy, docs/TBBUDDY_FORMAT.md) for the PC port.

  tbbuddy_pack.py FOLDER OUT.tbbuddy     pack FOLDER's manifest.json and animations.json
  tbbuddy_pack.py --check FILE.tbbuddy   read one back and say what it has

The checks are those of runtime/buddy_pack.cpp.
"""
import json
import sys
import zipfile

MAX_BYTES, ANIMATIONS, KEYS, LENGTH, MOVE, TURN = 1 << 20, 64, 64, 1500, 1000, 720
PARTS = ("body", "right_hand", "left_hand", "right_foot", "left_foot")
MOVES = ("still", "walk", "idle", "lookout", "jump", "kick", "order", "brake", "celebrate", "victory", "defeat")
BUDDIES = ("trooper", "commando", "ninja", "medic", "stealth", "super", "cyborg", "eskimo", "legionnaire", "farmer", "shepherd",
           "yeti", "lifeguard", "tarzan", "hiker", "hostage", "scientist", "alien")


def number(value, low, high):
    return isinstance(value, (int, float)) and not isinstance(value, bool) and low <= value <= high


def fields(record, names, of):
    if not isinstance(record, dict):
        raise ValueError("%s is not an object" % of)
    for name in record:
        if name not in names:
            raise ValueError('%s: no field "%s"' % (of, name))


def check_part(keys, length, of):
    if not isinstance(keys, list) or not 1 <= len(keys) <= KEYS:
        raise ValueError("%s must be 1 to %d keys" % (of, KEYS))
    last = -1
    for key in keys:
        fields(key, ("at", "move", "turn"), of)
        if not number(key.get("at"), 0, length) or key["at"] <= last:
            raise ValueError('%s: "at" must grow from key to key, from 0 to "length"' % of)
        last = key["at"]
        for name, most in (("move", MOVE), ("turn", TURN)):
            value = key.get(name, [0, 0, 0])
            if not isinstance(value, list) or len(value) != 3 or not all(number(v, -most, most) for v in value):
                raise ValueError('%s: "%s" must be three numbers from -%d to %d' % (of, name, most, most))


def check(manifest, animations):
    """Raises ValueError for a pack the game would refuse."""
    if not isinstance(manifest, dict) or manifest.get("format") != 1:
        raise ValueError("a format this version does not read")
    if not isinstance(animations, list) or not 1 <= len(animations) <= ANIMATIONS:
        raise ValueError("animations.json must have 1 to %d animations" % ANIMATIONS)
    for i, animation in enumerate(animations):
        of = "animation %d" % (i + 1)
        fields(animation, ("buddies", "for", "length", "loop", "parts"), of)
        if animation.get("for") not in MOVES:
            raise ValueError('%s: "for" must name one of the moves' % of)
        who = animation.get("buddies", ["trooper"])
        if not isinstance(who, list) or not who:
            raise ValueError('%s: "buddies" must be a list of kinds of Buddy' % of)
        for name in who:
            if name not in BUDDIES:
                raise ValueError('%s: no kind of Buddy "%s"' % (of, name))
        if not number(animation.get("length"), 1, LENGTH):
            raise ValueError('%s: "length" must be a number from 1 to %d' % (of, LENGTH))
        if not isinstance(animation.get("loop", True), bool):
            raise ValueError('%s: "loop" must be true or false' % of)
        parts = animation.get("parts")
        if not isinstance(parts, dict) or not parts:
            raise ValueError('%s: no "parts"' % of)
        for name, keys in parts.items():
            if name not in PARTS:
                raise ValueError('%s: no part "%s"' % (of, name))
            check_part(keys, animation["length"], "%s %s" % (of, name))


def read(path):
    with open(path, "rb") as f:
        if len(f.read(MAX_BYTES + 1)) > MAX_BYTES:
            raise ValueError("larger than 1 MB")
    with zipfile.ZipFile(path) as z:
        names = z.namelist()
        if "manifest.json" not in names or "animations.json" not in names:
            raise ValueError("no manifest.json or no animations.json")
        if any(z.getinfo(n).file_size > MAX_BYTES for n in names):
            raise ValueError("a file in it is too big")
        return json.loads(z.read("manifest.json")), json.loads(z.read("animations.json"))


def main(argv):
    if len(argv) == 3 and argv[1] == "--check":
        manifest, animations = read(argv[2])
        check(manifest, animations)
        print('"%s": %d animations (%s)' % (manifest.get("name", ""), len(animations), ", ".join(a["for"] for a in animations)))
        return 0
    if len(argv) == 3:
        with open(argv[1] + "/manifest.json", encoding="utf-8") as f:
            manifest = json.load(f)
        with open(argv[1] + "/animations.json", encoding="utf-8") as f:
            animations = json.load(f)
        check(manifest, animations)
        with zipfile.ZipFile(argv[2], "w", zipfile.ZIP_DEFLATED) as z:
            z.writestr("manifest.json", json.dumps(manifest, ensure_ascii=False, indent=1))
            z.writestr("animations.json", json.dumps(animations, indent=1))
        print("wrote", argv[2])
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv))
    except (ValueError, OSError, zipfile.BadZipFile) as e:
        print("error:", e)
        sys.exit(1)
