#!/usr/bin/env python3
"""Packs and checks Buddy packs (.tbbuddy, docs/TBBUDDY_FORMAT.md) for the PC port.

  tbbuddy_pack.py FOLDER OUT.tbbuddy     pack FOLDER's manifest.json, animations.json, skins.json, its pictures and models
  tbbuddy_pack.py --check FILE.tbbuddy   read one back and say what it has
  tbbuddy_pack.py --template KIND[:EXPRESSION] OUT.png   the port's own picture of a kind of Buddy, to paint over: its
                                         clothes, with a hole where the face shows through; or one of its expressions

The checks are those of game/hd/buddies/buddy_pack.cpp.
"""
import json
import os
import re
import struct
import sys
import zipfile
import zlib

MAX_BYTES, ANIMATIONS, KEYS, LENGTH, MOVE, TURN = 1 << 20, 64, 64, 1500, 1000, 720
PARTS = ("body", "right_hand", "left_hand", "right_foot", "left_foot")
MOVES = ("still", "walk", "idle", "lookout", "jump", "kick", "order", "brake", "celebrate", "victory", "defeat")
RULES_MOVES = ("jump", "kick", "idle", "order", "brake", "celebrate", "victory")  # whose animations can count in the rules
RULES_LENGTH = 700  # ticks, of all of those together (game/battle/buddies/buddy_rules.h)
BUDDIES = ("trooper", "commando", "ninja", "medic", "stealth", "super", "cyborg", "eskimo", "legionnaire", "farmer", "shepherd",
           "yeti", "lifeguard", "tarzan", "hiker", "hostage", "scientist", "alien")
EXPRESSIONS = ("calm", "smirk", "happy", "focus", "angry", "scream", "pain", "sad", "worry", "laugh", "cold", "effort", "sleep", "ko",
               "calm_blink", "smirk_blink", "happy_blink", "focus_blink")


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


def check_rules(animation, of):
    rules = animation.get("rules", False)
    if not isinstance(rules, bool):
        raise ValueError('%s: "rules" must be true or false' % of)
    if rules and animation["for"] not in RULES_MOVES:
        raise ValueError('%s: "rules" is for %s' % (of, ", ".join(RULES_MOVES)))
    if rules and animation.get("loop"):
        raise ValueError('%s: one with "rules" has no "loop": the move ends with it' % of)


def check_buddies(who, of):
    if not isinstance(who, list) or not who:
        raise ValueError('%s: "buddies" must be a list of kinds of Buddy' % of)
    for name in who:
        if name not in BUDDIES:
            raise ValueError('%s: no kind of Buddy "%s"' % (of, name))


def check_picture(name, pictures, of):
    data = pictures.get(name) if isinstance(name, str) else None
    if data is None:
        raise ValueError('%s: no picture "%s" in the pack' % (of, name))
    ok = len(data) > 33 and data[:8] == b"\x89PNG\r\n\x1a\n" and data[12:16] == b"IHDR"
    if ok:
        w, h, depth, kind, _, _, lace = struct.unpack(">IIBBBBB", data[16:29])
        ok = w in (256, 512, 1024, 2048) and h == w // 2 and not lace and kind in (0, 2, 3, 4, 6) and (depth == 8 or (kind == 3 and depth in (1, 2, 4)))
    if not ok:
        raise ValueError("%s: %s must be a PNG of 256x128, 512x256, 1024x512 or 2048x1024, 8 bits a channel, not interlaced" % (of, name))


LOOKS = (".png", ".tbht")  # a skin's pictures and models
PIXELS = 16 << 20  # of all the pictures together (game/hd/buddies/buddy_skin.cpp)


def check_models(skin, files, of):
    models = skin.get("models", {"body": None})
    if not isinstance(models, dict) or not models:
        raise ValueError('%s: "models" must be an object of models' % of)
    for part, name in models.items():
        if part not in PARTS:
            raise ValueError('%s: no part "%s"' % (of, part))
        if "models" not in skin:
            continue
        data = files.get(name) if isinstance(name, str) else None
        if data is None:
            raise ValueError('%s: no model "%s" in the pack' % (of, name))
        if len(data) < 48 or data[:4] != b"TBHT":  # the game reads the rest: tbbuddy_model.py makes them right
            raise ValueError("%s: %s is not a model of tbbuddy_model.py" % (of, name))


def used_files(skins):
    """The names of the pictures and models that the skins have."""
    names = set()
    for skin in skins:
        names |= {skin.get("picture")} | set(skin.get("expressions", {}).values()) | set(skin.get("models", {}).values())
    return names - {None}


def check_skins(skins, pictures):
    if not isinstance(skins, list) or not 1 <= len(skins) <= 32:
        raise ValueError("skins.json is not a list of 1 to 32 skins")
    done = set()
    for i, skin in enumerate(skins):
        of = "skin %d" % (i + 1)
        fields(skin, ("buddies", "picture", "expressions", "models", "worn"), of)
        who = skin.get("buddies")
        check_buddies(who, of)
        if done & set(who):
            raise ValueError("%s: a kind of Buddy has two skins" % of)
        done |= set(who)
        if len(skin) < 2:
            raise ValueError("%s changes nothing" % of)
        if "picture" in skin:
            check_picture(skin["picture"], pictures, of)
        moods = skin.get("expressions", {"calm": None})
        if not isinstance(moods, dict) or not moods:
            raise ValueError('%s: "expressions" must be an object of pictures' % of)
        for name, picture in moods.items():
            if name not in EXPRESSIONS:
                raise ValueError('%s: no expression "%s"' % (of, name))
            if "expressions" in skin:
                check_picture(picture, pictures, of)
        check_models(skin, pictures, of)
        if not isinstance(skin.get("worn", True), bool) and skin["worn"] not in BUDDIES:
            raise ValueError('%s: "worn" must be true, false or a kind of Buddy' % of)
    sides = [struct.unpack(">II", pictures[name][16:24]) for name in used_files(skins) if name.endswith(".png")]
    if sum(w * h for w, h in sides) > PIXELS:
        raise ValueError("the pictures are more than 16 million pixels together")


def check(manifest, animations=None, skins=None, pictures=None):
    """Raises ValueError for a pack the game would refuse. None: the pack has no such file."""
    if not isinstance(manifest, dict) or manifest.get("format") != 1:
        raise ValueError("a format this version does not read")
    if animations is None and skins is None:
        raise ValueError("no animations.json and no skins.json")
    if skins is not None:
        check_skins(skins, pictures or {})
    if animations is None:
        return
    if not isinstance(animations, list) or not 1 <= len(animations) <= ANIMATIONS:
        raise ValueError("animations.json must have 1 to %d animations" % ANIMATIONS)
    for i, animation in enumerate(animations):
        of = "animation %d" % (i + 1)
        fields(animation, ("buddies", "for", "length", "loop", "rules", "parts"), of)
        if animation.get("for") not in MOVES:
            raise ValueError('%s: "for" must name one of the moves' % of)
        check_buddies(animation.get("buddies", ["trooper"]), of)
        if not number(animation.get("length"), 1, LENGTH):
            raise ValueError('%s: "length" must be a number from 1 to %d' % (of, LENGTH))
        if not isinstance(animation.get("loop", True), bool):
            raise ValueError('%s: "loop" must be true or false' % of)
        check_rules(animation, of)
        parts = animation.get("parts")
        if not isinstance(parts, dict) or not parts:
            raise ValueError('%s: no "parts"' % of)
        for name, keys in parts.items():
            if name not in PARTS:
                raise ValueError('%s: no part "%s"' % (of, name))
            check_part(keys, animation["length"], "%s %s" % (of, name))
    # the game's frames of each: its length rounded, a half away from 0
    if sum(max(2, int(a["length"] + 0.5)) for a in animations if a.get("rules")) > RULES_LENGTH:
        raise ValueError('the animations with "rules" are longer than %d ticks together' % RULES_LENGTH)


def read(path):
    """A pack's manifest, animations, skins (None: not in it), and pictures and models by name."""
    with open(path, "rb") as f:
        if len(f.read(MAX_BYTES + 1)) > MAX_BYTES:
            raise ValueError("larger than 1 MB")
    with zipfile.ZipFile(path) as z:
        names = z.namelist()
        if sum(z.getinfo(n).file_size for n in names) > MAX_BYTES:
            raise ValueError("larger than 1 MB once unpacked")
        have = lambda n: json.loads(z.read(n)) if n in names else None
        return have("manifest.json"), have("animations.json"), have("skins.json"), {n: z.read(n) for n in names if n.endswith(LOOKS)}


def read_folder(path):
    def have(name):
        if not os.path.exists(os.path.join(path, name)):
            return None
        with open(os.path.join(path, name), encoding="utf-8") as f:
            return json.load(f)
    pictures = {}
    for name in sorted(os.listdir(path)):
        if name.endswith(LOOKS):
            with open(os.path.join(path, name), "rb") as f:
                pictures[name] = f.read()
    return have("manifest.json"), have("animations.json"), have("skins.json"), pictures


# ---- templates: the port's own drawings, from game/hd/buddies/hd_buddy_shapes.inc
TEAM, TEAM_DARK, FACE = 0x1000000, 0x2000000, 0x4000000


def shapes():
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "game", "hd", "buddies", "hd_buddy_shapes.inc"), encoding="utf-8") as f:
        text = f.read()
    body = lambda name: re.search(re.escape(name) + r"\[[^=]*\] = \{(.*?)\};", text, re.S).group(1)
    numbers = lambda name: [int(v) for v in re.findall(r"\d+", body(name))]
    records = lambda name: [[int(v, 0) for v in r.split(",")] for r in re.findall(r"\{([^{}]+)\}", body(name))]
    return numbers("OP_P"), numbers("OP_I"), records("OPS"), numbers("PIC_OPS"), records("PICS")


def template(kind, expression=None, wide=1024):
    """Rows of (r, g, b, a): what all of a kind's expressions have in common, or what one has of its own."""
    points, index, ops, order, pics = shapes()
    at = 0 if kind == "trooper" else BUDDIES.index(kind) + 1  # after the trooper comes the hurt one, which has no name of its own
    moods = [order[a:a + n] for a, n in pics[at * len(EXPRESSIONS):(at + 1) * len(EXPRESSIONS)]]
    common = set(moods[0]).intersection(*moods) | {o for m in moods for o in m if ops[o][0] >= FACE}  # the skin: a cold one has its own
    paint = [o for o in moods[EXPRESSIONS.index(expression or "calm")] if (o in common) != bool(expression)]
    rows = [[(0, 0, 0, 0)] * wide for _ in range(wide // 2)]
    for o in paint:
        colour, p, _, i, n = ops[o]
        rgba = {TEAM: (255, 0, 255, 255), TEAM_DARK: (128, 0, 128, 255), 0x3000000: (247, 220, 0, 255)}.get(colour, (colour >> 16 & 255, colour >> 8 & 255, colour & 255, 255))
        if colour >= FACE:
            rgba = (0, 0, 0, 0)
        for t in range(i, i + n, 3):
            c = [(points[(p + k) * 2] * wide / 16384, points[(p + k) * 2 + 1] * wide / 16384) for k in index[t:t + 3]]
            for y in range(max(0, int(min(q[1] for q in c))), min(wide // 2, int(max(q[1] for q in c)) + 1)):
                xs = []
                for (ax, ay), (bx, by) in zip(c, c[1:] + c[:1]):
                    if (ay <= y + .5) != (by <= y + .5):
                        xs.append(ax + (bx - ax) * (y + .5 - ay) / (by - ay))
                if len(xs) == 2:
                    a, b = max(0, int(min(xs) + .5)), min(wide, int(max(xs) + .5))
                    if b > a:
                        rows[y][a:b] = [rgba] * (b - a)
    return rows


def png(rows):
    chunk = lambda kind, data: struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    head = struct.pack(">IIBBBBB", len(rows[0]), len(rows), 8, 6, 0, 0, 0)
    raw = b"".join(b"\0" + bytes(v for p in row for v in p) for row in rows)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", head) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")


def main(argv):
    if len(argv) == 3 and argv[1] == "--check":
        manifest, animations, skins, pictures = read(argv[2])
        check(manifest, animations, skins, pictures)
        print('"%s": %d animations (%s), %d skins (%s)' % (manifest.get("name", ""), len(animations or []), ", ".join(a["for"] for a in animations or []),
                                                          len(skins or []), ", ".join(b for s in skins or [] for b in s["buddies"])))
        return 0
    if len(argv) == 4 and argv[1] == "--template":
        kind, _, expression = argv[2].partition(":")
        if kind not in BUDDIES or (expression and expression not in EXPRESSIONS):
            raise ValueError("kinds: %s; expressions: %s" % (", ".join(BUDDIES), ", ".join(EXPRESSIONS)))
        data = png(template(kind, expression))
        with open(argv[3], "wb") as f:
            f.write(data)
        print("wrote", argv[3])
        return 0
    if len(argv) == 3:
        manifest, animations, skins, pictures = read_folder(argv[1])
        check(manifest, animations, skins, pictures)
        with zipfile.ZipFile(argv[2], "w", zipfile.ZIP_DEFLATED) as z:
            z.writestr("manifest.json", json.dumps(manifest, ensure_ascii=False, indent=1))
            if animations is not None:
                z.writestr("animations.json", json.dumps(animations, indent=1))
            if skins is not None:
                z.writestr("skins.json", json.dumps(skins, indent=1))
                for name in sorted(used_files(skins)):
                    z.writestr(name, pictures[name])
        read(argv[2])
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
