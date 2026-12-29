"""tools/animation_texts.py: made-up animations come out of made-up files of the disc as text."""
import os
import struct
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "..")]
import animation_texts  # noqa: E402


def poses(count, bones=2, seed=1):
    made = b"PAD0" + struct.pack("<HH", count, bones)
    for bone in range(bones):
        made += (b"BONE_%d" % bone).ljust(32, b"\0")
        for frame in range(count):
            word = (frame * 7919 + bone * 104729 + seed) * 2654435761
            made += struct.pack("<II", word & 0xFFFFFFFF, word >> 7 & 0xFFFFFFFF)
    return made


def bind(parts):
    rows, body, at = b"BIND" + struct.pack("<I", len(parts)), b"", 8 + 40 * len(parts)
    for name, data in parts:
        rows += struct.pack("<32sII", name.encode(), at + len(body), len(data))
        body += data.ljust((len(data) + 3) // 4 * 4, b"\xee")
    return rows + body


# three types of unit: the first has a walk and a kick of its own, the second a jump with the Buddies' poses, the third the Buddies' moves
MOVES = struct.pack("<4H", 9, 3, 1, 0) + struct.pack("<6H", 0, 4, 0, 0, 1, 1) + struct.pack("<6H", 4, 1, 1, 1, 0, 1) + struct.pack("<6H", 0, 12, 1, 1, 0, 1) \
    + struct.pack("<6H", 0, 1, 2, 3, 77, 1) + struct.pack("<4H", 4, 5, 88, 0x0808) + struct.pack("<4H", 1, 2, 99, 0x0204)
ENTRIES = [bind([("X.BIN", b"abc"), ("R_ANIMATIONS.BIN", MOVES), ("Y.BIN", b"after")]), bind([("A.TIM", b"12345"), ("AGENT0.PAD", poses(6)), ("B.LOD", b"model")]),
           bind([("AGENT4.PAD", poses(3, 3, 5))]), bind([("AGENT0.PAD", poses(6)), ("\\WEAP_2.PAD", poses(4, 2, 9))]), bind([("\\ICE_DISK.PAD", poses(2))]), b"no parts"]


class AnimationTexts(unittest.TestCase):
    def test_the_moves(self):
        lines = [line.split("#")[0].split() for line in animation_texts.texts_of(ENTRIES)["moves"].splitlines()]
        self.assertEqual([" ".join(line) for line in lines if line],
                         ["unit 0 AGENT0 buddy", "walk 0 1 2 3 own 1", "kick 4 5 own 2048", "unit 1 AGENT4 animal", "jump 1 2 buddy 0", "unit 2 like 1"])

    def test_the_poses(self):
        texts = animation_texts.texts_of(ENTRIES)
        self.assertEqual(sorted(texts), ["AGENT0", "AGENT4", "WEAP_2", "moves"])
        self.assertIn("# poses 4 to 5: kick\n", texts["AGENT0"])
        lines = [line for line in texts["AGENT4"].splitlines() if line[0] != "#"]
        self.assertEqual((lines[0], lines[1::4]), ("poses 3", ["bone BONE_0", "bone BONE_1", "bone BONE_2"]))

    def test_a_pose(self):
        # a sixteenth of a turn about x and back about z; x 1, y -2, z 4095
        self.assertEqual(animation_texts.unpack(struct.pack("<II", 0xF0 << 16 | 0x10, 1 << 26 | (-2 & 0x1FFF) << 13 | 4095)), [256, 0, 3840, 1, -2, 4095])


if __name__ == "__main__":
    unittest.main()
