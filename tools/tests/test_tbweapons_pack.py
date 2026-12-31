import base64
import os
import struct
import sys
import unittest
import zlib

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))
import tbweapons_pack as t


def png(width=64, height=64, interlaced=0):
    """A plain RGBA picture as base64, the way "icon_png" carries it."""
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
    rows = (b"\0" + b"\x20\x60\xE0\xFF" * width) * height
    whole = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, interlaced)) +
             chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))
    return base64.b64encode(whole).decode()


class CheckTest(unittest.TestCase):
    def test_toy_picture(self):
        t.check({"format": 1}, {"toys": {"40": {"icon_png": png()}}})
        noise = base64.b64encode(os.urandom(20000)).decode()
        for bad in (png(32, 32), png(64, 65), png(interlaced=1), png()[:-8], "AAEC", noise, 7):
            with self.assertRaises(ValueError):
                t.check({"format": 1}, {"toys": {"40": {"icon_png": bad}}})

    def test_good_set(self):
        t.check({"format": 1, "name": "x"}, {"weapons": {"15": {"start_ammo": 200, "hd_colors": {"DE2A1E": "1e6bde"}, "hd_models": {"0563BC16": "AAEC"}, "hd_textured": {"0563BC16": "A" * 4 * 65000}}}, "shots": {"9": {"damage": 30}},
                                              "toys": {"40": {"weapon": 7, "icon": 39, "name_en": "CROSSBOW", "name_it": "BALESTRA"}}})

    def test_new_weapon(self):
        t.check({"format": 1}, {"weapons": {"89": {"like": 15, "shot": 82, "start_ammo": 40}}, "shots": {"82": {"like": 9, "child_shot": 83}, "83": {"like": 2}},
                                "toys": {"180": {"weapon": 89, "name_en": "BLUE BAZOOKA"}}})

    def test_new_vehicle(self):
        t.check({"format": 1}, {"weapons": {"89": {"like": 15}},
                                "vehicles": {"84": {"like": 0, "weapon": 89, "top_speed": 9000}, "85": {"like": 83},
                                             "86": {"like": 14, "engine_like": 1, "hd_hull": "2F6BE0", "hd_panel": "ffffff",
                                                    "hd_textured": {"0563BC16": "AAEC"}}},
                                "toys": {"180": {"vehicle": 84, "name_en": "FAST TANK"}, "181": {"vehicle": 85, "icon": 8, "name_en": "WALKER"},
                                         "2": {"vehicle": 5}}})

    def test_powerups(self):
        effects = [{"effect": "shield", "seconds": 10}, {"effect": "speed", "percent": 30, "for": "team"}, {"effect": "freeze"}]
        t.check({"format": 1}, {"powerups": {"23": {"effects": effects}},
                                "toys": {"68": {"powerup": 23}, "180": {"powerup": 23, "like": 68, "name_en": "RUSH"}}})
        for powerups, toys in [
            ({"22": {"effects": effects}}, {}),
            ({"23": {"effects": []}}, {}),
            ({"23": {"effects": effects * 3}}, {}),
            ({"23": {"effects": [{"effect": "wings"}]}}, {}),
            ({"23": {"effects": [{"effect": "speed"}]}}, {}),
            ({"23": {"effects": [{"effect": "speed", "percent": 201}]}}, {}),
            ({"23": {"effects": [{"effect": "freeze", "seconds": 3}]}}, {}),
            ({"23": {"effects": [{"effect": "shield", "for": "all"}]}}, {}),
            ({}, {"68": {"powerup": 23}}),
            ({"23": {"effects": effects}}, {"180": {"powerup": 23, "name_en": "RUSH"}}),
            ({"23": {"effects": effects}}, {"40": {"powerup": 23}}),
            ({"23": {"effects": effects}}, {"40": {"powerup": 23, "like": 82}}),
            ({"23": {"effects": effects}}, {"68": {"powerup": 23, "weapon": 1}}),
            ({}, {"40": {"weapon": 1, "like": 68}}),
            ({"23": {"effects": effects}}, {"180": {"powerup": 23, "vehicle": 5, "like": 68, "name_en": "BOTH"}}),
        ]:
            with self.assertRaises(ValueError):
                t.check({"format": 1}, {"powerups": powerups, "toys": toys})

    def test_refused(self):
        bad = [
            ({"format": 2}, {}),
            ({"format": 1}, {"weapons": {"89": {"start_ammo": 1}}}),
            ({"format": 1}, {"weapons": {"1": {"nothing": 1}}}),
            ({"format": 1}, {"weapons": {"1": {"hd_colors": {"red": "1E6BDE"}}}}),
            ({"format": 1}, {"weapons": {"1": {"hd_colors": {"DE2A1E": 255}}}}),
            ({"format": 1}, {"weapons": {"1": {"hd_colors": {"%06X" % n: "000000" for n in range(33)}}}}),
            ({"format": 1}, {"shots": {"1": {"hd_colors": {"DE2A1E": "1E6BDE"}}}}),
            ({"format": 1}, {"weapons": {"1": {"hd_models": {"0563BC16": "not base64!"}}}}),
            ({"format": 1}, {"weapons": {"1": {"hd_models": {"bazooka": "AAEC"}}}}),
            ({"format": 1}, {"weapons": {"1": {"hd_models": {"0563BC16": "A" * 4 * 66000}}}}),
            ({"format": 1}, {"weapons": {"1": {"hd_textured": {"0563BC16": "A" * 4 * 66000}}}}),
            ({"format": 1}, {"shots": {"1": {"damage": 256}}}),
            ({"format": 1}, {"shots": {"1": {"damage": 1.5}}}),
            ({"format": 1}, {"shots": {"1": {"child_shot": 2}, "2": {"child_shot": 1}}}),
            ({"format": 1}, {"shots": {"3": {"child_shot": 3}}}),
            ({"format": 1}, {"toys": {"180": {"weapon": 1}}}),
            ({"format": 1}, {"toys": {"184": {"weapon": 1, "name_en": "ONE TOO MANY"}}}),
            ({"format": 1}, {"weapons": {"93": {"like": 15}}}),
            ({"format": 1}, {"weapons": {"15": {"like": 14}}}),
            ({"format": 1}, {"weapons": {"29": {"start_ammo": 1}}}),
            ({"format": 1}, {"weapons": {"1": {"shot": 35}}}),
            ({"format": 1}, {"shots": {"82": {"damage": 3}}}),
            ({"format": 1}, {"shots": {"82": {"like": 9, "child_shot": 82}}}),
            ({"format": 1}, {"toys": {"40": {"weapon": 29}}}),
            ({"format": 1}, {"toys": {"45": {"weapon": 89}}}),
            ({"format": 1}, {"toys": {"45": {"name_en": "A NAME TOO LONG FOR THE GAME!"}}}),
            ({"format": 1}, {"toys": {"45": {"name_fr": "ARBALETE"}}}),
            ({"format": 1}, {"vehicles": {"84": {"top_speed": 9000}}}),
            ({"format": 1}, {"vehicles": {"84": {"like": 80}}}),
            ({"format": 1}, {"vehicles": {"84": {"like": True}}}),
            ({"format": 1}, {"vehicles": {"5": {"like": 5}}}),
            ({"format": 1}, {"vehicles": {"85": {"like": 5}}}),
            ({"format": 1}, {"vehicles": {"84": {"like": 5, "wings": 2}}}),
            ({"format": 1}, {"vehicles": {"84": {"like": 5, "engine_like": 84}}}),
            ({"format": 1}, {"vehicles": {"84": {"like": 5, "hd_hull": "red"}}}),
            ({"format": 1}, {"vehicles": {"84": {"like": 5, "hd_panel": 255}}}),
            ({"format": 1}, {"vehicles": {"84": {"like": 5, "hd_textured": {"0563BC16": "not base64!"}}}}),
            ({"format": 1}, {"vehicles": {"84": {"like": 5, "hd_models": {}}}}),
            ({"format": 1}, {"vehicles": {"84": {"like": 5, "top_speed": 0}}}),
            ({"format": 1}, {"vehicles": {"84": {"like": 5, "weapon": 29}}}),
            ({"format": 1}, {"toys": {"180": {"vehicle": 84, "name_en": "NOT IN THE SET"}}}),
            ({"format": 1}, {"toys": {"180": {"vehicle": 5}}}),
            ({"format": 1}, {"toys": {"180": {"vehicle": 5, "icon": 40, "name_en": "A WEAPON'S PICTURE"}}}),
            ({"format": 1}, {"toys": {"180": {"vehicle": 5, "weapon": 5, "name_en": "BOTH"}}}),
        ]
        for manifest, numbers in bad:
            with self.assertRaises(ValueError):
                t.check(manifest, numbers)


if __name__ == "__main__":
    unittest.main()
