#!/usr/bin/env python3
"""Packs and checks weapon sets (.tbweapons, docs/TBWEAPONS_FORMAT.md) for the PC port.

  tbweapons_pack.py FOLDER OUT.tbweapons     pack FOLDER's manifest.json and weapons.json
  tbweapons_pack.py --check FILE.tbweapons   read one back and say what it changes

The checks are those of runtime/weapon_set.cpp: the same names and ranges.
"""
import base64
import binascii
import json
import sys
import zipfile

WEAPONS, SHOTS = 89, 82
NEW = 4  # the new weapons, shots and toys a set has room for: their numbers follow the game's
FREE = {"weapons": (29, 34, 35, 47), "shots": (35, 44, 45, 71), "toys": (36, 45, 49, 55)}  # the game's places they are kept at
WEAPON_FIELDS = {
    "start_ammo": (0, 9999), "ammo_per_shot": (0, 9999), "ticks_between_shots": (0, 2000),
    "pause_after_burst": (0, 2000), "spread": (0, 4096), "shots_per_burst": (0, 1000), "ai_range": (0, 32767),
    "launch_speed": (0, 32767), "launch_elevation": (-4096, 4096), "shot": (0, SHOTS + NEW - 1),
    "lock_min_distance": (0, 32767), "lock_max_distance": (0, 32767), "shots_per_trigger": (1, 16),
    "fire_on_release": (0, 1), "recoil": (0, 511), "ai_value": (0, 32767), "ai_distance": (0, 32767),
    "sounds_like": (0, 88), "lasting_sound": (0, 1), "upgraded": (0, 1), "thrown": (0, 1), "model_folder": (0, 61),
    "like": (0, WEAPONS - 1),
}
SHOT_FIELDS = {
    "class": (1, 7), "acceleration": (-32768, 32767), "gravity": (-32768, 32767), "homing_turn": (0, 32767),
    "homing_speed": (0, 32767), "bounce": (0, 32767), "damage": (0, 255), "fuse_ticks": (-30, 32767),
    "blast_radius": (0, 32767), "range": (0, 32767), "seek_distance": (0, 32767), "seek_cone": (0, 4096),
    "retarget_ticks": (0, 32767), "max_speed": (0, 32767), "temperature": (-32768, 32767), "knockback": (0, 511),
    "child_shot": (0, SHOTS + NEW - 1), "child_count": (0, 8),
    "trail_like": (0, SHOTS - 1), "launch_effect_like": (0, SHOTS - 1), "end_effect_like": (0, SHOTS - 1),
    "like": (0, SHOTS - 1),
}
COLORS = 32  # "hd_colors": the most colours of a weapon's HD drawing a set changes
MODELS = 8  # the most drawings of its own a weapon has
MODEL_BYTES = {"hd_models": 64 * 1024, "hd_textured": 192 * 1024}  # a drawing's bytes at most
TOYS = 180
TOY_NUMBERS = {"weapon": (0, WEAPONS + NEW - 1), "icon": (36, 62)}
MAX_BYTES = 1 << 20


def is_color(text):
    return isinstance(text, str) and len(text) == 6 and all(ch in "0123456789abcdefABCDEF" for ch in text)


def is_model(hash_, text, most):
    if not isinstance(hash_, str) or len(hash_) != 8 or not is_color(hash_[:6]) or not is_color(hash_[2:]) or not isinstance(text, str):
        return False
    try:
        return 0 < len(base64.b64decode(text, validate=True)) <= most
    except (binascii.Error, ValueError):
        return False


def check_records(records, fields, count, what, colors=False):
    if not isinstance(records, dict):
        raise ValueError('"%s" is not an object' % what)
    for key, record in records.items():
        if not key.isdigit() or int(key) >= count + NEW or int(key) in FREE[what]:
            raise ValueError("%s: no number %s" % (what, key))
        if not isinstance(record, dict):
            raise ValueError("%s %s is not an object" % (what, key))
        if (int(key) >= count) != ("like" in record):
            raise ValueError('%s %s: %s' % (what, key, 'a new one needs "like"' if int(key) >= count else '"like" is for a new one, from %d' % count))
        for name, value in record.items():
            if colors and name == "hd_colors":
                if not isinstance(value, dict) or len(value) > COLORS or not all(is_color(a) and is_color(b) for a, b in value.items()):
                    raise ValueError('%s %s: "hd_colors" must be up to %d colours, each "RRGGBB": "RRGGBB"' % (what, key, COLORS))
                continue
            if colors and name in MODEL_BYTES:
                most = MODEL_BYTES[name]
                if not isinstance(value, dict) or len(value) > MODELS or not all(is_model(a, b, most) for a, b in value.items()):
                    raise ValueError('%s %s: "%s" must be up to %d drawings of at most %d KB, each "a mesh\'s hash": "base64"' % (what, key, name, MODELS, most // 1024))
                continue
            if name not in fields:
                raise ValueError('%s %s: no field "%s"' % (what, key, name))
            low, high = fields[name]
            if isinstance(value, bool) or not isinstance(value, int) or not low <= value <= high:
                raise ValueError('%s %s: "%s" must be a whole number from %d to %d' % (what, key, name, low, high))
            if name in ("shot", "child_shot") and value in FREE["shots"]:
                raise ValueError('%s %s: "%s": no shot %d' % (what, key, name, value))


def check(manifest, numbers):
    """Raises ValueError for a set the game would refuse."""
    if not isinstance(manifest, dict) or manifest.get("format") != 1:
        raise ValueError("a format this version does not read")
    if not isinstance(numbers, dict):
        raise ValueError("weapons.json is not an object")
    check_records(numbers.get("weapons", {}), WEAPON_FIELDS, WEAPONS, "weapons", colors=True)
    shots = numbers.get("shots", {})
    check_records(shots, SHOT_FIELDS, SHOTS, "shots")
    child = {int(k): v["child_shot"] for k, v in shots.items() if "child_shot" in v}
    for first in child:
        at, steps = child[first], 0
        while at in child:
            if at == first or steps > SHOTS:
                raise ValueError("shots %d: its children come back to it" % first)
            at, steps = child[at], steps + 1
    toys = numbers.get("toys", {})
    if not isinstance(toys, dict):
        raise ValueError('"toys" is not an object')
    for key, toy in toys.items():
        if not key.isdigit() or int(key) >= TOYS + NEW or int(key) in FREE["toys"]:
            raise ValueError("toys: no number %s" % key)
        if not isinstance(toy, dict):
            raise ValueError("toys %s is not an object" % key)
        if int(key) >= TOYS and not ("weapon" in toy and "name_en" in toy):
            raise ValueError('toys %s: a new toy needs "weapon" and "name_en"' % key)
        if toy.get("weapon") in FREE["weapons"]:
            raise ValueError('toys %s: "weapon" must be a weapon\'s number, from 0 to 92' % key)
        for name, value in toy.items():
            if name in TOY_NUMBERS:
                low, high = TOY_NUMBERS[name]
                if isinstance(value, bool) or not isinstance(value, int) or not low <= value <= high:
                    raise ValueError('toys %s: "%s" must be a whole number from %d to %d' % (key, name, low, high))
            elif name in ("name_en", "name_it", "name_es"):
                if not isinstance(value, str) or not 1 <= len(value) <= 28 or any(not 32 <= ord(ch) <= 126 for ch in value):
                    raise ValueError('toys %s: "%s" must be 1 to 28 plain letters, digits or signs' % (key, name))
            else:
                raise ValueError('toys %s: no field "%s"' % (key, name))


def read(path):
    with open(path, "rb") as f:
        if len(f.read(MAX_BYTES + 1)) > MAX_BYTES:
            raise ValueError("larger than 1 MB")
    with zipfile.ZipFile(path) as z:
        names = z.namelist()
        if "manifest.json" not in names or "weapons.json" not in names:
            raise ValueError("no manifest.json or no weapons.json")
        return json.loads(z.read("manifest.json")), json.loads(z.read("weapons.json"))


def main(argv):
    if len(argv) == 3 and argv[1] == "--check":
        manifest, numbers = read(argv[2])
        check(manifest, numbers)
        print('"%s": %d weapons, %d shots changed' % (manifest.get("name", ""), len(numbers.get("weapons", {})),
                                                       len(numbers.get("shots", {}))))
        return 0
    if len(argv) == 3:
        with open(argv[1] + "/manifest.json", encoding="utf-8") as f:
            manifest = json.load(f)
        with open(argv[1] + "/weapons.json", encoding="utf-8") as f:
            numbers = json.load(f)
        check(manifest, numbers)
        with zipfile.ZipFile(argv[2], "w", zipfile.ZIP_DEFLATED) as z:
            z.writestr("manifest.json", json.dumps(manifest, ensure_ascii=False, indent=1))
            z.writestr("weapons.json", json.dumps(numbers, indent=1))
        print("wrote", argv[2])
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv))
    except (ValueError, OSError, zipfile.BadZipFile, json.JSONDecodeError) as e:
        print("error:", e)
        sys.exit(1)
