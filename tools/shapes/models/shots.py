"""The missiles and the bombs of what flies. Shells, rockets and grenades are drawn by game/hd/scene/scene_shots.cpp."""
from shapes.palette import SHOT
from shapes.solid import MIDDLE, part, slab, turned_on

LYING = ((0, 1, 0.025), (-1, 0, 0), (0, 0.025, -1))      # how most of their meshes lie
STRAIGHT = ((0, 1, 0), (-1, 0, 0), (0, 0, -1))


def round_shot(profile, r):
    """A shot that flies ahead: its profile [(how far ahead, how far from its middle)...], from its back to its point"""
    return turned_on(SHOT, "z", MIDDLE, profile, r)


def fins(front, back, far, *turns):
    """Its fins, sharp at their ends: from `front` to `back`, how far out they go, and how each is turned from straight up"""
    outline = [(front, 26), (back + 0.62 * (front - back), 50), (back, far), (back + 0.36 * (front - back), 26)]
    return [slab(SHOT, "x", outline, -11, 11, 8, 6).turned("z", turn) for turn in turns]


def mean_missile():
    return {"missile": part(0x5DD0E6AC, MIDDLE, [round_shot([(-36, 30), (4, 52), (106, 4)], 12), *fins(24, -62, 76, -72, 72, 180)], turn=LYING)}


def harrier_missile():
    return {"missile": part(0x19A22D1B, MIDDLE, [round_shot([(-138, 30), (-92, 52), (399, 4)], 12), *fins(-74, -165, 76, -72, 72, 180)], turn=STRAIGHT)}


def dropped_bomb():
    """It falls: its point is below"""
    bomb = [round_shot([(-64, 38), (62, 50), (106, 5)], 14), *fins(-4, -92, 60, 0, 90, 180, 270)]
    return {"bomb": part(0x55D44A5E, MIDDLE, [piece.turned("x", -90) for piece in bomb], turn=LYING)}


def guided_bomb():
    return {"bomb": part(0x398816AE, MIDDLE, [round_shot([(-124, 30), (82, 31), (154, 3)], 8)], turn=LYING)}


def homing_missile():
    return {"missile": part(0x0BA49687, MIDDLE, [round_shot([(-96, 10), (0, 17), (106, 2)], 6)], turn=LYING)}


MODELS = {"mean missile": mean_missile, "harrier missile": harrier_missile, "dropped bomb": dropped_bomb, "guided bomb": guided_bomb,
          "homing missile": homing_missile}
