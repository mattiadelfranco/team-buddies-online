import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))
import tbbuddy_pack as t


def one(**changes):
    animation = {"for": "still", "length": 50, "parts": {"body": [{"at": 0}, {"at": 25, "move": [0, 40, 0], "turn": [0, 0, 10.5]}]}}
    animation.update(changes)
    return [animation]


def picture(w=256, h=128):
    return t.png([[(255, 0, 255, 255)] * w] * h)


class CheckTest(unittest.TestCase):
    def test_good_pack(self):
        t.check({"format": 1, "name": "x"}, one(buddies=["trooper", "medic"], loop=False))

    def test_refused(self):
        bad = [
            [], {}, one() * 65,
            one(**{"for": "fly"}), one(buddies=["robot"]), one(buddies=[]), one(length=0), one(length=float("nan")), one(loop=1), one(speed=2),
            one(parts={}), one(parts={"tail": [{"at": 0}]}), one(parts={"body": []}),
            one(parts={"body": [{"at": 10}, {"at": 10}]}), one(parts={"body": [{"at": 51}]}), one(parts={"body": [{"at": 0, "move": [0, 0]}]}),
            one(parts={"body": [{"at": 0, "turn": [0, 0, 721]}]}), one(parts={"body": [{"at": 0, "size": 2}]}),
        ]
        for animations in bad:
            with self.assertRaises(ValueError, msg=str(animations)[:80]):
                t.check({"format": 1}, animations)
        with self.assertRaises(ValueError):
            t.check({"format": 2}, one())

    def test_rules(self):
        kick = {"for": "kick", "rules": True, "loop": False}
        t.check({"format": 1}, one(**kick, length=700))
        t.check({"format": 1}, one(rules=False))
        for change in ({"length": 701}, {"for": "walk"}, {"for": "defeat"}, {"loop": True}, {"rules": 1}):
            with self.assertRaises(ValueError, msg=str(change)):
                t.check({"format": 1}, one(**dict(kick, **change)))
        with self.assertRaises(ValueError):
            t.check({"format": 1}, one(**kick, length=400) * 2)

    def test_skins(self):
        pictures = {"a.png": picture(), "square.png": picture(256, 256), "odd.png": picture(300, 150), "text.png": b"hello"}
        good = {"buddies": ["trooper"], "picture": "a.png", "expressions": {"calm": "a.png", "calm_blink": "a.png"}, "worn": "commando"}
        t.check({"format": 1}, None, [good, {"buddies": ["ninja", "alien"], "worn": False}], pictures)
        bad = [
            [], {}, [{"buddies": ["trooper"]}], [{"picture": "a.png"}], [good, good], [dict(good, buddies=["robot"])], [dict(good, size=1)],
            [dict(good, picture="b.png")], [dict(good, picture=3)], [dict(good, picture="square.png")], [dict(good, picture="odd.png")], [dict(good, picture="text.png")],
            [dict(good, expressions={})], [dict(good, expressions={"bored": "a.png"})], [dict(good, expressions={"calm": None})],
            [dict(good, worn="hat")], [dict(good, worn=2)],
        ]
        for skins in bad:
            with self.assertRaises(ValueError, msg=str(skins)[:80]):
                t.check({"format": 1}, None, skins, pictures)
        with self.assertRaises(ValueError):
            t.check({"format": 1})

    def test_template(self):
        rows = t.template("trooper", wide=256)
        self.assertEqual((len(rows), len(rows[0])), (128, 256))
        self.assertEqual(rows[10][128], (255, 0, 255, 255))   # the top of the head: the team's cloth
        self.assertEqual(rows[53][128][3], 0)                 # the face: a hole
        eyes = t.template("trooper", "angry", 256)
        self.assertEqual(eyes[10][128][3], 0)
        self.assertTrue(any(p[3] for row in eyes for p in row))


if __name__ == "__main__":
    unittest.main()
