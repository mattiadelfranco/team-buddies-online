"""Trees, palms, cactuses. A crown and its trunk are two parts; a tree that has burnt down is a stump, which many kinds share.

Three sizes of one kind are one model, larger or smaller. The trees with fruit share their meshes too: which fruit is on one, the
name of its model says ("named").
"""
import math

from shapes.nature_parts import at_height, bough, bows, button, drape, hat, length, on_the_way, round_thing, side, sized, spot, wrapped
from shapes.palette import (APPLE, BLOSSOM, BLOSSOM_DEEP, CACTUS, CHARRED, CUT_WOOD, FIR, FLOWER_HEART, LEAVES, LEAVES_PALE, LEMON, LOG, PALM_EDGE, PALM_LEAF, PALM_WOOD,
                            PETAL, SNOW, WILLOW, WILLOW_DEEP, WOOD, flat)
from shapes.solid import MIDDLE, part, slab, turned_on

UPRIGHT = ((0, 1, 0.025), (-1, 0, 0), (0, 0.025, -1))  # how the meshes of what grows lie: they lean a little
TURN = math.tau


def grown(mesh, height, pieces, **named):
    return part(mesh, (0, height, 0) if isinstance(height, int) else height, pieces, turn=UPRIGHT, **named)


def trunk(height, foot, top, look=WOOD):
    """Up into the crown a little, so that nothing shows between the two"""
    return bough(look, [((0, 0, 0), foot), ((0, height * 0.45, 4), (foot + top) / 2 * 0.94), ((0, height + 20, 8), top)], 14, 0)


# ---------------------------------------------------------------- the park's trees
def park_tree(size, crown, trunk_mesh, crown_mesh, base, foot):
    line = side(crown, 230, 3)
    from_top = at_height(line, crown[-1][0] - (crown[-1][0] - crown[0][0]) * 0.13)
    leaves = [round_thing(LEAVES, (0, 0, 14), line, 24),
              wrapped(flat(LEAVES_PALE), (0, 0, 14), line, bows(8, from_top, 0.15, 0.7), lambda a: 1)]
    return {"trunk": grown(trunk_mesh, 0, sized([trunk(base, foot, 118)], size)), "crown": grown(crown_mesh, round(base * size), sized(leaves, size))}


def long_tree(size, trunk_mesh, crown_mesh):
    return park_tree(size, [(434, 128), (690, 432), (1560, 446), (1786, 170)], trunk_mesh, crown_mesh, 434, 178)


def round_tree(size, trunk_mesh, crown_mesh):
    return park_tree(size, [(494, 130), (740, 520), (1080, 620), (1440, 520), (1700, 180)], trunk_mesh, crown_mesh, 496, 192)


# ---------------------------------------------------------------- fruit and flowers
CROWN_WITH_FRUIT = side([(548, 420), (640, 580), (1080, 616), (1440, 480), (1664, 120)], 330, 4)
ROUND_IT = [(k / 4 + turn, height) for k in range(4) for turn, height in ((-0.052, 1290), (0.063, 1090), (-0.098, 1000), (-0.045, 750), (0.055, 780))]  # five on each quarter


def fruit(look):
    return [button(look, (0, 0, 13), CROWN_WITH_FRUIT, TURN * turn, at_height(CROWN_WITH_FRUIT, height), 112, 112, 84, 12, 14) for turn, height in ROUND_IT]


def flowers():
    out = []
    for turn, height in ROUND_IT:
        middle = at_height(CROWN_WITH_FRUIT, height)
        for k in range(3):
            a = TURN * (k / 3 + turn * 1.7)
            out.append(button(PETAL, (0, 0, 13), CROWN_WITH_FRUIT, TURN * turn + math.cos(a) * 0.12, middle + math.sin(a) * 0.044, 66, 66, 24, 9, 4))
        out.append(button(FLOWER_HEART, (0, 0, 13), CROWN_WITH_FRUIT, TURN * turn, middle, 40, 40, 44, 8, 4))
    return out


CROWN_AFTER_NAME = 576  # from the name of a loaded fruit tree to the mesh of its crown


def fruit_tree(size, trunk_mesh, crown_mesh):
    base = round(560 * size)
    parts = {"trunk": grown(trunk_mesh, 0, sized([trunk(560, 192, 118)], size))}
    for name, on in (("apples", fruit(APPLE)), ("lemons", fruit(LEMON)), ("flowers", flowers())):
        named = {"apples": "APPL", "lemons": "LEMO", "flowers": "FLOW"}[name]
        parts["crown with " + name] = grown(crown_mesh, base, sized([round_thing(LEAVES, (0, 0, 13), CROWN_WITH_FRUIT, 24), *on], size), named=(CROWN_AFTER_NAME - len("INF_TREE_"), named))
    return parts


# ---------------------------------------------------------------- firs, in the snow
def fir(size, mesh):
    foot = side([(0, 122), (330, 88)], 20)
    needles = side([(296, 90), (455, 272), (800, 262), (1440, 10)], 60, 3)
    snow = at_height(needles, 760)
    return {"tree": grown(mesh, 0, sized([
        round_thing(WOOD, (0, 0, 4), foot, 14), wrapped(flat(SNOW), (0, 0, 4), foot, lambda a: at_height(foot, 14), bows(6, 0.36, -0.14, 1), columns=36),
        round_thing(FIR, (0, 0, 10), needles, 18), wrapped(flat(SNOW), (0, 0, 10), needles, bows(6, snow, 0.12, 0.8), lambda a: 1)], size))}


# ---------------------------------------------------------------- of Japan: a flat crown, and what hangs from it
def japanese(trunk_mesh, crown_mesh, at, crown, top, foot, lean, hangs):
    """crown: (the middle x and z; how high it hangs down to, its edge and its middle are; how wide it is); lean: where the trunk's top is; hangs: what
    is under the crown's edge, made of these measures and the crown's line"""
    (x, z), floor, low, high, wide = crown
    line = drape([(low - 30, wide), (low + (high - low) * 0.8, wide * 0.62), (high, wide * 0.2)], wide * 0.3, 3)
    stem = bough(WOOD, [((0, 0, 0), foot), ((lean[0] * 0.4, top * 0.5, lean[1] * 0.4), foot * 0.72), ((lean[0], top + 60, lean[1]), foot * 0.5)], 12, 0)
    return {"trunk": grown(trunk_mesh, 0, [stem]), "crown": grown(crown_mesh, at, hangs((x, z), floor, low, high, wide, line))}


def blossoms(middle, floor, low, high, wide, line):
    """Under the green, bunches of flowers that end in points"""
    x, z = middle
    drop = low - floor
    curtain = drape([(floor, wide * 0.95), (low - 10, wide * 0.93)], 8)
    bunches, whole = 9, length(curtain)
    pieces = [hat(WILLOW, (x, 0, z), line, bows(bunches, 0.16, 0.16, 0.8), 14, 45, 4),
              hat(BLOSSOM_DEEP, (x, 0, z), curtain, bows(bunches, 0.32, 0.26, 1.2), 12, 45, 2)]
    for k in range(bunches):
        for across, down in ((-0.3, 0.1), (0.0, 0.14), (0.3, 0.1), (-0.17, 0.27), (0.16, 0.26), (0.0, 0.4)):
            turn, at = TURN * (k + 0.5 + across) / bunches, (drop * (1 - 2 * down) + 10) / whole
            pieces += [button(look, (x, 0, z), curtain, turn, at, size, size, out, sides) for look, size, out, sides in ((BLOSSOM, wide * 0.13, 26, 8), (flat(WILLOW_DEEP), wide * 0.05, 34, 5))]
    return pieces


def willow(middle, floor, low, high, wide, line):
    """Two layers of hanging twigs, the lighter one shorter"""
    x, z = middle
    over = drape([(floor + (low - floor) * 0.22, wide * 0.98), (low, wide), (low + (high - low) * 0.8, wide * 0.62), (high, wide * 0.2)], wide * 0.25, 2)
    under = drape([(floor, wide * 0.93), (low, wide * 0.9), (low + 20, wide * 0.7)], 10)
    return [hat(WILLOW, (x, 0, z), over, bows(11, 0.36, 0.34, 1.3), 14, 66, 4), hat(WILLOW_DEEP, (x, 0, z), under, bows(11, 0.62, 0.6, 1.1, 0.28), 12, 66, 3)]


# ---------------------------------------------------------------- palms
def palm_stem(top, sway):
    """Its bands lie where the original's do; sway: how far it bends back, for one in the wind"""
    way = [((0, 0, 0), 122), ((0, top * 0.6, 20 - sway), 56), ((6, top, 32), 54)]
    stem = bough(PALM_WOOD, way, 14, 0, 5)
    bands = []
    for share in (0.12, 0.38, 0.6, 0.82):
        lower, upper = (on_the_way(way, share + s) for s in (-0.012, 0.012))
        bands.append(bough(flat(LOG), [(lower[0], lower[1] + 4), (upper[0], upper[1] + 4)], 14, 0))
    return [stem, *bands]


def palm_crown(size, lean):
    """Five broad leaves that hang down from the top; the original's middle is at 0"""
    line = drape([(-315, 496), (0, 460), (190, 320), (290, 90)], 150, 2)
    first = 0.35                                 # where the first leaf points
    edge = lambda a: 0.34 * (1 - abs(math.cos((a - first) * 5 / 2)) ** 1.5)
    pieces = [hat(PALM_EDGE, MIDDLE, line, edge, 14, 50)]
    pieces += [spot(flat(PALM_LEAF), MIDDLE, line, first + TURN * k / 5, 0.42, 165, 215, 14, 4, 12) for k in range(5)]
    return sized([p.turned("x", lean) for p in pieces], size)


def palm(size, height, trunk_mesh, crown_mesh, other_trunk, other_crown, middle, other_middle, bent=False):
    """The second trunk and crown are those that the game shows from afar"""
    sway = 130 if bent else 0
    stem = lambda top: sized(palm_stem(top / size, sway), size)
    crown = lambda y, lean: [p.moved(0, y, 0) for p in palm_crown(size, lean)]
    return {"trunk": grown(trunk_mesh, 0, stem(height)), "crown": grown(crown_mesh, middle, crown(middle, 20 if bent else 0)),
            "trunk far away": grown(other_trunk, 0, stem(height)), "crown far away": grown(other_crown, other_middle, crown(other_middle, 0))}


def bent_small_palm():
    """From afar its crown is the straight one's, which has that drawing already"""
    parts = palm(0.704, 864, 0x6D1805E3, 0x074BFBA2, 0xFBE0BC2E, 0, 832, 896, True)
    del parts["crown far away"]
    return parts


# ---------------------------------------------------------------- cactuses
def pillar(at, foot, top, height, low=0):
    x, z = at
    return round_thing(CACTUS, (x, 0, z), side([(low, foot), (height, top)], top * 0.8, 4), 16)


def cactus_with_one_arm():
    arm = bough(CACTUS, [((40, 296, 6), 46), ((150, 290, 6), 58), ((210, 370, 10), 66), ((212, 590, 14), 74)], 14, 0.8)
    return {"cactus": grown(0xB3B5D44C, 0, [pillar((0, 8), 72, 88, 650), arm])}


def cactus_with_two_arms():
    return {"cactus": grown(0xD4F12D95, 0, [pillar((0, 10), 88, 104, 798), pillar((-196, 18), 92, 108, 807, 462), pillar((196, 20), 96, 108, 917, 564)])}


def cactus_with_three_arms():
    arms = [((-4, 500, 8), (-296, 660, 18)), ((22, 500, -10), (150, 600, -238)), ((16, 480, 26), (156, 596, 284))]
    return {"cactus": grown(0x78B8843A, 0, [pillar((8, 4), 70, 92, 584), *(bough(CACTUS, [(a, 40), (b, 46)], 12, 0.7) for a, b in arms)])}


# ---------------------------------------------------------------- what is left
def stump(size, height, foot, top):
    """Burnt: dark from above, in points"""
    line = side([(0, foot), (height, top)], 12)
    middle = at_height(line, height * 0.5)
    pieces = [round_thing(WOOD, (0, 0, 2), line, 14), wrapped(flat(CHARRED), (0, 0, 2), line, bows(7, middle, 0.1, 1), lambda a: 1, 4, 42)]
    return sized(pieces, size)


def stumps():
    return {name: grown(mesh, 0, stump(size, 498, 196, 112)) for name, mesh, size in (("large", 0x76F1893F, 1), ("medium", 0x37D36790, 0.81))} | {
        name: grown(mesh, 0, stump(size, 298, 118, 78)) for name, mesh, size in (("small", 0xFAA9918C, 1), ("smaller", 0x3E8E2FF8, 0.866), ("smallest", 0x1F9853C3, 0.706))}


def palm_stump():
    way = [((0, 0, 0), 96), ((-30, 262, -46), 66), ((-78, 520, -112), 42)]
    burnt = [on_the_way(way, 0.55), on_the_way(way, 0.78), ((-79, 526, -113), 41)]
    return {"stump": grown(0x59EEA92C, 0, [bough(PALM_WOOD, way, 12, 0), bough(flat(CHARRED), [(p, r + 4) for p, r in burnt], 12, 0)])}


def log():
    bark = turned_on(LOG, "y", (0, 0, 4), [(0, 136), (490, 136)], 14, 18)
    rings = [turned_on(flat(look), "y", (0, 0, 4), [(480, r), (494 + 2 * k, r)], 0, 24) for k, (look, r) in enumerate([(CUT_WOOD, 122), (LOG, 100), (CUT_WOOD, 82), (LOG, 58), (CUT_WOOD, 40), (LOG, 18)])]
    return {"log": part(0x47FF23B0, MIDDLE, [bark, *rings], turn=((0, 1, 0), (0, 0, -1), (1, 0, 0)))}


MODELS = {
    "long tree, large": lambda: long_tree(1, 0xFAC4F48B, 0x0404DA23),
    "long tree, medium": lambda: long_tree(0.854, 0x9DBBDB0E, 0xD7C864F6),
    "long tree, small": lambda: long_tree(0.691, 0xFD83C0C7, 0x18971585),
    "round tree, large": lambda: round_tree(1, 0x015613A3, 0x801985D3),
    "round tree, medium": lambda: round_tree(0.811, 0x6D660940, 0x431E18A7),
    "round tree, small": lambda: round_tree(0.61, 0xFFBBFDE8, 0x3EDB1C28),
    "fruit tree, large": lambda: fruit_tree(1, 0x6495FDA6, 0x776A6123),
    "fruit tree, medium": lambda: fruit_tree(0.846, 0xF1FD24CE, 0x6670F4E1),
    "fruit tree, small": lambda: fruit_tree(0.684, 0xD3F0E045, 0x255669B1),
    "fir, large": lambda: fir(1, 0x14F83CA6),
    "fir, medium": lambda: fir(0.868, 0x3918AF8F),
    "fir, small": lambda: fir(0.708, 0x39CD07DF),
    "tree in blossom, small": lambda: japanese(0x444DC6A7, 0x5A1B8CFB, (46, 819, 13), ((66, -20), 308, 596, 820, 396), 621, 84, (61, 16), blossoms),
    "tree in blossom, large": lambda: japanese(0x59DD9B07, 0xA6555434, (-13, 969, 69), ((24, 70), 473, 762, 972, 466), 771, 96, (5, 95), blossoms),
    "willow, small": lambda: japanese(0xC5500625, 0xF3616E5F, (46, 635, 13), ((50, -16), 72, 464, 632, 290), 467, 64, (46, 11), willow),
    "willow, large": lambda: japanese(0xE8DD3041, 0x0030D22D, (-13, 930, 69), ((24, 60), 217, 742, 930, 416), 685, 86, (5, 84), willow),
    "palm, large": lambda: palm(1, 1261, 0xF647698E, 0xE47E443C, 0x30B62A26, 0xE26D965E, 1280, 1280),
    "palm, medium": lambda: palm(0.864, 1090, 0xBA9DAE4F, 0xCD29CF75, 0xFA757990, 0xA244C20F, 1088, 1088),
    "palm, small": lambda: palm(0.704, 887, 0x74BF4740, 0x2F7955EC, 0xF239B6A2, 0xD70BE7F8, 896, 896),
    "bent palm, large": lambda: palm(1, 1214, 0x422B0BA4, 0x064CFFF3, 0xC11EA88D, 0x46AADE78, 1216, 1216, True),
    "bent palm, medium": lambda: palm(0.864, 1065, 0xE39C0F91, 0x2BBB957E, 0xC7FB8CF0, 0x4D3E86D4, 1024, 1088, True),
    "bent palm, small": bent_small_palm,
    "cactus with one arm": cactus_with_one_arm,
    "cactus with two arms": cactus_with_two_arms,
    "cactus with three arms": cactus_with_three_arms,
    "stump": stumps,
    "palm's stump": palm_stump,
    "log": log,
}
