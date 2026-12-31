"""What the disc has no shape of: the paint gun, and what the longbow, the snowball, the paint gun and the mine machine shoot (scene_shots.cpp).
The numbers of their shapes are ours: models/weapons.txt has that of the gun, with what it measures."""
import math

from shapes.palette import (ARROW_WOOD, BRIGHT_RED, BRIGHT_YELLOW, DARK, GUN_BLUE, PAINT_GREEN, PAINT_PINK, PAINT_PINK_LIGHT, SNOWBALL, SNOWBALL_SHADE,
                            SNOWBALL_SHINE, SOFT_BLACK, STEEL, flat)
from shapes.solid import MIDDLE, block, part, rod, slab, turned_on

ARROW, THROWN_SNOW, PAINT, PAINT_GUN, MINE = 0xA0B00001, 0xA0B00002, 0xA0B00003, 0xA0B00004, 0xA0B00005


def ball(look, r, at=MIDDLE):
    """Smooth, a lathe's half circle"""
    line = [(-r, 0.12 * r), (-0.92 * r, 0.39 * r), (-0.71 * r, 0.71 * r), (-0.39 * r, 0.92 * r), (0, r),
            (0.39 * r, 0.92 * r), (0.71 * r, 0.71 * r), (0.92 * r, 0.39 * r), (r, 0.12 * r)]
    return turned_on(look, "z", at, line, 0.2 * r)


def spot(look, r, wide, *turns):
    """A round patch on a ball of radius r, turned about x and then y from straight ahead"""
    patch = turned_on(flat(look), "z", MIDDLE, [(r * 0.86, wide), (r * 1.03, wide * 0.8)], 3)
    return patch.turned("x", turns[0]).turned("y", turns[1])


def arrow():
    """It flies ahead: a steel head, a thin shaft, three red feathers"""
    head = [(-24, 96), (0, 190), (24, 96), (0, 110)]
    feather = [(-150, 6), (-176, 34), (-104, 34), (-78, 6)]
    return {"arrow": part(ARROW, MIDDLE, [rod(ARROW_WOOD, (0, 0, -160), (0, 0, 118), 8), *(slab(STEEL, "y", head, -6, 6, 4, 3).turned("z", turn) for turn in (0, 90)),
                                          *(slab(BRIGHT_RED, "x", feather, -4, 4, 3, 4).turned("z", turn) for turn in (0, 120, 240))])}


def thrown_snow():
    r = 58
    return {"snowball": part(THROWN_SNOW, MIDDLE, [ball(SNOWBALL, r), spot(SNOWBALL_SHADE, r, 17, 60, 20), spot(SNOWBALL_SHADE, r, 12, 20, 110),
                                                   spot(SNOWBALL_SHADE, r, 15, 30, -100), spot(SNOWBALL_SHINE, r, 14, -50, 30)])}


def paint_shot():
    r = 40
    return {"paint": part(PAINT, MIDDLE, [ball(PAINT_PINK, r), spot(PAINT_PINK_LIGHT, r, 11, -50, 30)])}


def mine():
    """The star of its icon: green, with yellow points"""
    long, waist = 82, 25
    star = [(r * math.cos(k * math.pi / 4), r * math.sin(k * math.pi / 4)) for k, r in enumerate((long, waist) * 4)]
    near = 0.45                                     # of a point: from here on it is yellow
    side = [long + (waist * math.cos(math.pi / 4) - long) * near, waist * math.sin(math.pi / 4) * near]
    point = [(long + 1, 0), (side[0], side[1] + 1), (side[0], -side[1] - 1)]
    tips = [slab(flat(BRIGHT_YELLOW), "y", point, -15, 15, 3, 2).turned("y", 90 * k) for k in range(4)]
    return {"mine": part(MINE, MIDDLE, [slab(PAINT_GREEN, "y", star, -13, 13, 5, 3), *tips, turned_on(BRIGHT_YELLOW, "y", MIDDLE, [(-22, 12), (22, 12)], 6)])}


# How it lies in the hand, as the laser does: across the first two axes of its mesh, upside down in the third
AIMED = ((0.841, 0, 0.541), (0.541, 0, -0.841), (0, -1, 0))
BREECH = (-41.7, -110, -105.3)                          # the mesh's middle, from the end of the barrel in the gun's body


def paint_gun():
    """A yellow body, a ball of paint on top, a steel barrel"""
    side = [turned_on(flat(look), "x", (0, y, z), [(-37, r), (37, r)], 3) for look, y, z, r in ((PAINT_PINK, 6, 40, 17), (PAINT_GREEN, -9, 84, 13), (PAINT_PINK, 15, 112, 8))]
    pieces = [block(BRIGHT_YELLOW, (-34, 34), (-36, 36), (-24, 146), 14), *side,
              block(SOFT_BLACK, (-25, 25), (-132, -28), (-26, 28), 10), block(SOFT_BLACK, (-10, 10), (-78, -30), (52, 66), 5), block(SOFT_BLACK, (-10, 10), (-82, -68), (20, 66), 5),
              turned_on(DARK, "y", (0, 0, 62), [(30, 24), (52, 24)], 4), ball(GUN_BLUE, 54, (0, 94, 62)), turned_on(SOFT_BLACK, "y", (0, 0, 62), [(140, 22), (154, 22)], 5),
              rod(STEEL, (0, 4, 136), (0, 4, 282), 17), rod(DARK, (0, 4, 262), (0, 4, 290), 23), turned_on(flat(PAINT_PINK), "z", (0, 4, 0), [(286, 14), (293, 14)], 2)]
    return {"paint gun": part(PAINT_GUN, BREECH, pieces, turn=AIMED)}


MODELS = {"arrow": arrow, "thrown snow": thrown_snow, "paint shot": paint_shot, "paint gun": paint_gun, "mine": mine}
