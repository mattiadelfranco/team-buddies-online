import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))
import tbbuddy_pack as t


def one(**changes):
    animation = {"for": "still", "length": 50, "parts": {"body": [{"at": 0}, {"at": 25, "move": [0, 40, 0], "turn": [0, 0, 10.5]}]}}
    animation.update(changes)
    return [animation]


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


if __name__ == "__main__":
    unittest.main()
