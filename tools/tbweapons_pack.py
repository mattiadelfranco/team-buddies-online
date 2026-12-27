#!/usr/bin/env python3
"""Packs and checks weapon sets (.tbweapons, docs/TBWEAPONS_FORMAT.md) for the PC port.

  tbweapons_pack.py FOLDER OUT.tbweapons     pack FOLDER's manifest.json and weapons.json
  tbweapons_pack.py --check FILE.tbweapons   read one back and say what it changes

The checks are those of runtime/weapon_set.cpp: the same names and ranges.
"""
import json
import sys
import zipfile

WEAPONS, SHOTS = 89, 82
WEAPON_FIELDS = {
    "start_ammo": (0, 9999), "ammo_per_shot": (0, 9999), "ticks_between_shots": (0, 2000),
    "pause_after_burst": (0, 2000), "spread": (0, 4096), "shots_per_burst": (0, 1000), "ai_range": (0, 32767),
    "launch_speed": (0, 32767), "launch_elevation": (-4096, 4096), "shot": (0, SHOTS - 1),
    "lock_min_distance": (0, 32767), "lock_max_distance": (0, 32767), "shots_per_trigger": (1, 16),
    "fire_on_release": (0, 1), "recoil": (0, 511), "ai_value": (0, 32767), "ai_distance": (0, 32767),
    "sounds_like": (0, 88), "lasting_sound": (0, 1), "upgraded": (0, 1), "thrown": (0, 1),
}
SHOT_FIELDS = {
    "class": (1, 7), "acceleration": (-32768, 32767), "gravity": (-32768, 32767), "homing_turn": (0, 32767),
    "homing_speed": (0, 32767), "bounce": (0, 32767), "damage": (0, 255), "fuse_ticks": (-30, 32767),
    "blast_radius": (0, 32767), "range": (0, 32767), "seek_distance": (0, 32767), "seek_cone": (0, 4096),
    "retarget_ticks": (0, 32767), "max_speed": (0, 32767), "temperature": (-32768, 32767), "knockback": (0, 511),
    "child_shot": (0, SHOTS - 1), "child_count": (0, 8),
    "trail_like": (0, SHOTS - 1), "launch_effect_like": (0, SHOTS - 1), "end_effect_like": (0, SHOTS - 1),
}
MAX_BYTES = 1 << 20


def check_records(records, fields, count, what):
    if not isinstance(records, dict):
        raise ValueError('"%s" is not an object' % what)
    for key, record in records.items():
        if not key.isdigit() or int(key) >= count:
            raise ValueError("%s: no number %s" % (what, key))
        if not isinstance(record, dict):
            raise ValueError("%s %s is not an object" % (what, key))
        for name, value in record.items():
            if name not in fields:
                raise ValueError('%s %s: no field "%s"' % (what, key, name))
            low, high = fields[name]
            if isinstance(value, bool) or not isinstance(value, int) or not low <= value <= high:
                raise ValueError('%s %s: "%s" must be a whole number from %d to %d' % (what, key, name, low, high))


def check(manifest, numbers):
    """Raises ValueError for a set the game would refuse."""
    if not isinstance(manifest, dict) or manifest.get("format") != 1:
        raise ValueError("a format this version does not read")
    if not isinstance(numbers, dict):
        raise ValueError("weapons.json is not an object")
    check_records(numbers.get("weapons", {}), WEAPON_FIELDS, WEAPONS, "weapons")
    shots = numbers.get("shots", {})
    check_records(shots, SHOT_FIELDS, SHOTS, "shots")
    child = {int(k): v["child_shot"] for k, v in shots.items() if "child_shot" in v}
    for first in child:
        at, steps = child[first], 0
        while at in child:
            if at == first or steps > SHOTS:
                raise ValueError("shots %d: its children come back to it" % first)
            at, steps = child[at], steps + 1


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
