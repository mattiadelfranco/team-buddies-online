#!/usr/bin/env python3
"""Packs and checks weapon sets (.tbweapons, docs/TBWEAPONS_FORMAT.md) for the PC port.

  tbweapons_pack.py FOLDER OUT.tbweapons     pack FOLDER's manifest.json and weapons.json
  tbweapons_pack.py --check FILE.tbweapons   read one back and say what it changes

The checks are those of game/battle/weapons/weapon_set.cpp and game/battle/vehicles/vehicle_set.cpp: the same names and ranges.
"""
import base64
import binascii
import json
import struct
import sys
import zipfile
import zlib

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
    "homing_speed": (0, 32767), "seek_slowdown": (0, 32767), "seek_turn": (0, 32767), "bounce": (0, 32767), "damage": (0, 255), "fuse_ticks": (-30, 32767),
    "blast_radius": (0, 32767), "range": (0, 32767), "seek_distance": (0, 32767), "seek_cone": (0, 4096),
    "retarget_ticks": (0, 32767), "max_speed": (0, 32767), "temperature": (-32768, 32767), "knockback": (0, 511),
    "child_shot": (0, SHOTS + NEW - 1), "child_count": (0, 8),
    "trail_like": (0, SHOTS - 1), "launch_effect_like": (0, SHOTS - 1), "end_effect_like": (0, SHOTS - 1),
    "like": (0, SHOTS - 1), "model_like": (0, SHOTS - 1),
}
COLORS = 32  # "hd_colors": the most colours of a weapon's HD drawing a set changes
MODELS, MODEL_BYTES = 8, 192 * 1024  # "hd_models", "hd_textured": the most drawings of its own a weapon has, and a drawing's bytes
TOYS = 180
TOY_NUMBERS = {"weapon": (0, WEAPONS + NEW - 1), "icon": (36, 62), "powerup": (23, 255), "like": (62, 83)}
POWERUP_TOYS = set(range(62, 84)) - {82}  # the game's own power-ups; 82 is a weapon
EFFECTS_MOST = 7
# a power-up's effects: the field of the strength with its range (None: it has none), and whether it lasts
EFFECTS = {
    "speed": ("percent", -90, 200, True), "damage_taken": ("percent", -100, 400, True), "reload": ("percent", -90, 400, True),
    "life_per_second": ("points", -1000, 1000, True), "heal": ("points", 1, 9999, False), "ammo": ("points", 1, 500, False),
    "base_life": ("points", 1, 9999, False), "freeze": (None, 0, 0, False), "teleport": (None, 0, 0, False),
}
for _name in ("fast_feet", "frenzy", "shield", "jet_pack", "rocket_boots", "super_vision", "phreak", "fishy", "heavy_boots"):
    EFFECTS[_name] = (None, 0, 0, True)
VEHICLE_TOY_NUMBERS = {"vehicle": (0, 147), "icon": (8, 35)}
VEHICLES, NEW_VEHICLES = 84, 64
LIKE_VEHICLES = (*range(78), 83)  # the game's vehicles a new one can start as: the others are the missions'
VEHICLE_FIELDS = {
    "weapon": (0, WEAPONS + NEW - 1), "second_weapon": (0, WEAPONS + NEW - 1), "top_speed": (64, 16383),
    "reverse_speed": (0, 16383), "acceleration": (64, 600000), "reverse_acceleration": (0, 600000),
    "braking": (0, 600000), "slowing": (0, 600000), "steering": (0, 1000000), "steering_return": (0, 1000000),
    "wheel_angle": (0, 1024), "turn_acceleration": (0, 36000), "turn_speed": (0, 2000000), "health": (1, 9999),
    "stealth": (0, 1), "blast_damage": (0, 255), "blast_radius": (0, 32767),
}
MAX_BYTES = 1 << 20


def is_color(text):
    return isinstance(text, str) and len(text) == 6 and all(ch in "0123456789abcdefABCDEF" for ch in text)


def is_model(hash_, text):
    if not isinstance(hash_, str) or len(hash_) != 8 or not is_color(hash_[:6]) or not is_color(hash_[2:]) or not isinstance(text, str):
        return False
    try:
        return 0 < len(base64.b64decode(text, validate=True)) <= MODEL_BYTES
    except (binascii.Error, ValueError):
        return False


def check_models(value, what, key, name):
    if not isinstance(value, dict) or len(value) > MODELS or not all(is_model(a, b) for a, b in value.items()):
        raise ValueError('%s %s: "%s" must be up to %d drawings of at most 192 KB, each "a mesh\'s hash": "base64"' % (what, key, name, MODELS))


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
            if colors and name in ("hd_models", "hd_textured"):
                check_models(value, what, key, name)
                continue
            if name not in fields:
                raise ValueError('%s %s: no field "%s"' % (what, key, name))
            low, high = fields[name]
            if isinstance(value, bool) or not isinstance(value, int) or not low <= value <= high:
                raise ValueError('%s %s: "%s" must be a whole number from %d to %d' % (what, key, name, low, high))
            if name in ("shot", "child_shot") and value in FREE["shots"]:
                raise ValueError('%s %s: "%s": no shot %d' % (what, key, name, value))


def is_whole(value, low, high):
    return isinstance(value, int) and not isinstance(value, bool) and low <= value <= high


def is_disc_vehicle(value):
    return is_whole(value, 0, VEHICLES - 1) and value in LIKE_VEHICLES


def check_vehicles(vehicles):
    if not isinstance(vehicles, dict):
        raise ValueError('"vehicles" is not an object')
    for key, vehicle in vehicles.items():
        if not key.isdigit() or not VEHICLES <= int(key) < VEHICLES + NEW_VEHICLES:
            raise ValueError("vehicles: no number %s" % key)
        if not isinstance(vehicle, dict):
            raise ValueError("vehicles %s is not an object" % key)
        if not is_disc_vehicle(vehicle.get("like")):
            raise ValueError('vehicles %s: needs "like", a vehicle of the game\'s from 0 to 77, or 83' % key)
        for name, value in vehicle.items():
            if name == "like":
                continue
            if name == "engine_like":
                if not is_disc_vehicle(value):
                    raise ValueError('vehicles %s: "engine_like" must be a vehicle of the game\'s from 0 to 77, or 83' % key)
                continue
            if name in ("hd_hull", "hd_panel"):
                if not is_color(value):
                    raise ValueError('vehicles %s: "%s" must be a colour, "RRGGBB"' % (key, name))
                continue
            if name == "hd_textured":
                check_models(value, "vehicles", key, name)
                continue
            if name not in VEHICLE_FIELDS:
                raise ValueError('vehicles %s: no field "%s"' % (key, name))
            low, high = VEHICLE_FIELDS[name]
            if not is_whole(value, low, high):
                raise ValueError('vehicles %s: "%s" must be a whole number from %d to %d' % (key, name, low, high))
            if name in ("weapon", "second_weapon") and value in FREE["weapons"]:
                raise ValueError('vehicles %s: "%s": no weapon %d' % (key, name, value))
    for i, number in enumerate(sorted(int(key) for key in vehicles)):
        if number != VEHICLES + i:
            raise ValueError("vehicles %d: the numbers must follow each other from %d" % (number, VEHICLES))


def check_powerups(powerups):
    if not isinstance(powerups, dict):
        raise ValueError('"powerups" is not an object')
    for key, powerup in powerups.items():
        if not key.isdigit() or not 23 <= int(key) <= 255:
            raise ValueError("powerups: no number %s" % key)
        effects = powerup.get("effects") if isinstance(powerup, dict) and len(powerup) == 1 else None
        if not isinstance(effects, list) or not 1 <= len(effects) <= EFFECTS_MOST:
            raise ValueError('powerups %s: it must have "effects", a list of 1 to %d' % (key, EFFECTS_MOST))
        for effect in effects:
            what = effect.get("effect") if isinstance(effect, dict) else None
            if not isinstance(what, str) or what not in EFFECTS:
                raise ValueError('powerups %s: an effect without an "effect" this version knows' % key)
            amount, low, high, lasts = EFFECTS[what]
            if amount and amount not in effect:
                raise ValueError('powerups %s: %s needs "%s"' % (key, what, amount))
            for name, value in effect.items():
                if name == "effect":
                    continue
                if name == amount:
                    good, must = is_whole(value, low, high), "a whole number from %d to %d" % (low, high)
                elif name == "seconds" and lasts:
                    good, must = is_whole(value, 1, 1000), "a whole number from 1 to 1000"
                elif name == "for":
                    good, must = value in ("self", "team"), '"self" or "team"'
                else:
                    raise ValueError('powerups %s: %s has no field "%s"' % (key, what, name))
                if not good:
                    raise ValueError('powerups %s: "%s" must be %s' % (key, name, must))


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
    vehicles = numbers.get("vehicles", {})
    check_vehicles(vehicles)
    powerups = numbers.get("powerups", {})
    check_powerups(powerups)
    toys = numbers.get("toys", {})
    if not isinstance(toys, dict):
        raise ValueError('"toys" is not an object')
    for key, toy in toys.items():
        if not key.isdigit() or int(key) >= TOYS + NEW or int(key) in FREE["toys"]:
            raise ValueError("toys: no number %s" % key)
        if not isinstance(toy, dict):
            raise ValueError("toys %s is not an object" % key)
        if sum(kind in toy for kind in ("weapon", "vehicle", "powerup")) > 1:
            raise ValueError('toys %s: it is one of "weapon", "vehicle" and "powerup", not two' % key)
        if int(key) >= TOYS and not (("weapon" in toy or "vehicle" in toy or "powerup" in toy) and "name_en" in toy):
            raise ValueError('toys %s: a new toy needs "weapon", "vehicle" or "powerup", and "name_en"' % key)
        if "powerup" in toy:
            if str(toy["powerup"]) not in powerups:
                raise ValueError('toys %s: "powerup" is not one of "powerups"' % key)
            if "icon" in toy:
                raise ValueError('toys %s: with "powerup" it has no "icon"' % key)
            if "like" not in toy and int(key) not in POWERUP_TOYS:
                raise ValueError('toys %s: with "powerup" it needs "like"' % key)
        elif "like" in toy:
            raise ValueError('toys %s: "like" goes with "powerup"' % key)
        if toy.get("like", 62) not in POWERUP_TOYS:
            raise ValueError('toys %s: "like" must be one of the game\'s power-up toys, 62 to 81 or 83' % key)
        if toy.get("weapon") in FREE["weapons"]:
            raise ValueError('toys %s: "weapon" must be a weapon\'s number, from 0 to 92' % key)
        fields = VEHICLE_TOY_NUMBERS if "vehicle" in toy else TOY_NUMBERS
        for name, value in toy.items():
            if name in fields:
                low, high = fields[name]
                if isinstance(value, bool) or not isinstance(value, int) or not low <= value <= high:
                    raise ValueError('toys %s: "%s" must be a whole number from %d to %d' % (key, name, low, high))
                if name == "vehicle" and value not in LIKE_VEHICLES and str(value) not in vehicles:
                    raise ValueError('toys %s: "vehicle" must be a vehicle\'s number, from 0 to 77, 83, or one of the set\'s' % key)
            elif name == "icon_png":
                if not is_icon(value):
                    raise ValueError('toys %s: "icon_png" must be a PNG of 64 x 64 pixels, at most 16 KB, as base64' % key)
            elif name in ("name_en", "name_it", "name_es"):
                if not isinstance(value, str) or not 1 <= len(value) <= 28 or any(not 32 <= ord(ch) <= 126 for ch in value):
                    raise ValueError('toys %s: "%s" must be 1 to 28 plain letters, digits or signs' % (key, name))
            else:
                raise ValueError('toys %s: no field "%s"' % (key, name))


ICON_SIDE, ICON_BYTES = 64, 16 * 1024
# colour type of a PNG: values in a pixel, and the bit depths the game reads it in
PNG_KINDS = {0: (1, (8,)), 2: (3, (8,)), 3: (1, (1, 2, 4, 8)), 4: (2, (8,)), 6: (4, (8,))}


def is_icon(text):
    """A toy's own picture: base64 of a whole PNG the game reads, 64 x 64, not interlaced."""
    try:
        png = base64.b64decode(text, validate=True) if isinstance(text, str) else b""
        if not 0 < len(png) <= ICON_BYTES or png[:8] != b"\x89PNG\r\n\x1a\n":
            return False
        at, header, data, ended = 8, None, b"", False
        while at + 12 <= len(png) and not ended:
            size, kind = struct.unpack(">I4s", png[at:at + 8])
            body = png[at + 8:at + 8 + size]
            if len(body) != size or zlib.crc32(kind + body) != struct.unpack(">I", png[at + 8 + size:at + 12 + size])[0]:
                return False
            if kind == b"IHDR":
                header = struct.unpack(">IIBBBBB", body)
            elif kind == b"IDAT":
                data += body
            ended = kind == b"IEND"
            at += 12 + size
        if not ended or header is None:
            return False
        width, height, depth, colour, _, _, interlaced = header
        if (width, height) != (ICON_SIDE, ICON_SIDE) or interlaced or colour not in PNG_KINDS or depth not in PNG_KINDS[colour][1]:
            return False
        row = 1 + (width * PNG_KINDS[colour][0] * depth + 7) // 8
        return len(zlib.decompress(data)) == row * height
    except (binascii.Error, ValueError, struct.error, zlib.error):
        return False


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
        print('"%s": %d weapons, %d shots changed, %d new vehicles' % (manifest.get("name", ""), len(numbers.get("weapons", {})),
                                                                       len(numbers.get("shots", {})), len(numbers.get("vehicles", {}))))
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
