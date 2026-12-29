"""Rocks, snow, a heap of soil, the moon's mushrooms. Each is one part.

A rock is a block with a few flat sides (Stone), its edges soft. A mushroom is a limb with holes painted on its skin.
"""
import math

from shapes.nature_parts import Stone, at_height, bough, bows, hole, limb, oval, painted, round_thing, side, sized
from shapes.palette import CARROT, EYE, EYE_GLINT, FUNGI, GREY_ROCK, ROCK, SNOW, SOIL, SPADE, SPADE_GRIP, SPADE_WOOD, flat
from shapes.solid import MIDDLE, part, rod

UPRIGHT = ((0, 1, 0.025), (-1, 0, 0), (0, 0.025, -1))  # how these meshes lie: they lean a little
TURN = math.tau


def whole(name, mesh, pieces, turn=UPRIGHT):
    return {name: part(mesh, MIDDLE, pieces, turn=turn)}


# ---------------------------------------------------------------- the desert's rocks
def rock(mesh, sections, lies=UPRIGHT, **how):
    return whole("rock", mesh, [Stone(sections, **how).skin(ROCK)], lies)


# ---------------------------------------------------------------- in the snow
def snow_rock(size, mesh):
    """A spire, its upper half under snow that hangs down in points"""
    stone = Stone([(0, -42, 0, 282, 278), (430, -36, 0, 262, 258), (850, 0, 0, 14, 14)], 6, 0, sharp=16)
    edge = bows(9, 0.0, 0.2, 1.4, 0.2)
    return whole("rock", mesh, sized([stone.skin(GREY_ROCK), stone.skin(flat(SNOW), edge, 7, 54, 14)], size), ((0, 1, 0), (-1, 0, 0), (0, 0, -1)))


def snow_buddy():
    """A Buddy of snow. He looks where z is below 0"""
    line = side([(0, 92), (52, 136), (326, 136), (384, 98), (402, 40)], 54, 3)
    ahead = -TURN / 4
    pieces = [round_thing(SNOW, MIDDLE, line, 24)]

    def eye(turn, height, size):
        up = at_height(line, height)
        pieces.append(painted(flat(EYE), MIDDLE, line, ahead + turn, up, oval(size * 0.86, size)))
        pieces.append(painted(flat(EYE_GLINT), MIDDLE, line, ahead + turn - size * 0.0026, up + size * 0.00072, oval(size * 0.26, size * 0.32, 8), 1, 9))

    for way in (-1, 1):
        eye(way * 0.33, 272, 32)
        for turn, height in ((0.45, 200), (0.9, 232)):
            eye(way * turn, height, 22)
    eye(0, 186, 22)
    pieces.append(bough(CARROT, [((0, 250, -112), 34), ((0, 250, -190), 21), ((0, 244, -270), 4)], 12, 0.6))
    return whole("snowman", 0xEEC4CC51, pieces)


# ---------------------------------------------------------------- a spade in a heap
def heap():
    soil = Stone([(0, 0, 0, 236, 205), (100, 0, 26, 176, 150), (164, 20, 36, 92, 80)], 7, 0.3, (-0.15, 0.1), 10).skin(SOIL)
    foot, top = (-52, 158, 50), (-116, 322, 124)
    way = [(b - a) / math.dist(foot, top) for a, b in zip(foot, top)]
    across = (0.76, 0, 0.65)
    place = lambda up, out: tuple(foot[k] + way[k] * up + across[k] * out for k in range(3))
    blade = rod(SPADE, place(6, -62), place(6, 62), 25, 6, 12)
    grip = [rod(SPADE_GRIP, place(a, b), place(c, d), 14, 5, 10) for a, b, c, d in ((178, -46, 178, 46), (246, -46, 246, 46), (178, -40, 246, -40), (178, 40, 246, 40))]
    return whole("heap", 0xCB5D0DAB, [soil, blade, rod(SPADE_WOOD, place(0, 0), place(182, 0), 25, 4, 12), *grip])


# ---------------------------------------------------------------- the moon's mushrooms
def with_holes(colour, stations, holes, sides=16, end=0.6, bend=3):
    """A limb with holes, each with a paler rim. holes: [(how far up the skin, how many around, the first one's turn, wide, tall)...]"""
    skin, rim, inside = FUNGI[colour]
    rings = limb(stations, end, bend)
    pieces = [bough(skin, stations, sides, end, bend)]
    for along, count, first, wide, tall in holes:
        for k in range(count):
            turn = first + TURN * k / count
            pieces += [hole(flat(rim), rings, turn, along, wide + 9, tall + 9, 5), hole(flat(inside), rings, turn, along, wide, tall, 9)]
    return pieces


FOOT_HOLES = [(0.1, 6, 0.0, 44, 80), (0.24, 6, TURN / 12, 34, 74)]


def flat_mushroom(size, mesh, colour, lean):
    """A thin stem and a flat hat that hangs to one side. lean: where to, x and z"""
    stem = with_holes(colour, [((0, 0, 0), 192), ((0, 230, 4), 132), ((0, 460, 10), 84), ((0, 860, 20), 96), ((-16, 1260, 30), 116)], FOOT_HOLES, end=0)
    x, z = lean
    up = lambda h: (-16 + x * h * 0.7, 1200 + h, 30 + z * h * 0.7)
    hat = with_holes(colour, [(up(-40), 120), (up(66), 452), (up(104), 462), (up(210), 250)], [(0.56, 9, 0.3, 66, 54), (0.78, 6, 0.6, 58, 50)], 24, 0.12, 0)
    return whole("mushroom", mesh, sized([*stem, *hat], size))


def bent_mushroom(size, mesh, colour):
    """A stem that bends away and back, with a head like a bulb"""
    way = [((0, 0, 0), 182), ((14, 200, 4), 116), ((34, 408, 10), 72), ((150, 660, 16), 76), ((246, 880, 16), 88), ((196, 1060, -26), 142), ((104, 1230, -74), 196), ((44, 1486, -112), 186)]
    return whole("mushroom", mesh, sized(with_holes(colour, way, [(0.08, 6, 0.0, 44, 70), (0.2, 6, TURN / 12, 32, 62), (0.83, 5, 0.2, 84, 116)], 18, 0.85), size))


def fat_mushroom(size, mesh, colour):
    """A thick foot, a waist, and a head that nods"""
    way = [((0, 0, 0), 168), ((-8, 210, 0), 124), ((-30, 480, 0), 74), ((-70, 640, 70), 132), ((-88, 730, 112), 152), ((-116, 893, 186), 148)]
    return whole("mushroom", mesh, sized(with_holes(colour, way, [(0.13, 6, 0.0, 44, 86), (0.36, 6, TURN / 12, 32, 84), (0.76, 6, 0.3, 56, 116)], 18, 0.8), size))


MODELS = {
    "rock 1": lambda: rock(0xBFFD45FE, [(-6, -36, -20, 150, 104), (262, 34, 0, 58, 92)], sides=5, turn=1.0, slope=(-0.18, 0.1)),
    "rock 2": lambda: rock(0x6B2A2505, [(-10, 0, 0, 160, 150), (106, 0, 0, 222, 222), (292, 40, 10, 112, 122)], sides=6, turn=0.2, slope=(0.1, -0.12)),
    "rock 3": lambda: rock(0x4CB201BE, [(-10, -8, -26, 186, 178), (690, 62, -106, 128, 118)], ((0.049, 0.999, 0), (-0.998, 0.049, -0.025), (0.025, -0.001, -1)), sides=5, turn=0.7, slope=(-0.25, 0.3), sharp=11),
    "rock 4": lambda: rock(0xAB150790, [(-10, 6, -30, 262, 296), (470, 26, 74, 166, 142)], ((0.025, 1, 0), (-0.999, 0.025, -0.025), (0.025, -0.001, -1)), sides=6, turn=0.5, slope=(-0.12, 0.2)),
    "rock 5": lambda: rock(0xD60B81A6, [(-10, 50, -56, 324, 330), (680, 150, 164, 158, 138)], sides=5, turn=0.2, slope=(0.2, -0.1)),
    "rock 6": lambda: rock(0x73A13E2C, [(-10, 4, 6, 380, 340), (340, -44, 0, 312, 316), (690, 76, 80, 158, 116)], sides=5, turn=0.1, slope=(-0.1, -0.12)),
    "snowy rock, large": lambda: snow_rock(1, 0x775392ED),
    "snowy rock, medium": lambda: snow_rock(0.814, 0x2169A655),
    "snowy rock, small": lambda: snow_rock(0.61, 0x321257DA),
    "snowman": snow_buddy,
    "heap": heap,
    "flat mushroom, blue": lambda: flat_mushroom(1, 0xEA6B8185, "blue", (-0.6, 0.62)),
    "flat mushroom, red": lambda: flat_mushroom(0.5, 0xB81E90E3, "red", (-0.72, -0.42)),
    "bent mushroom, blue": lambda: bent_mushroom(1, 0x73A85783, "blue"),
    "bent mushroom, green": lambda: bent_mushroom(0.6665, 0xB6312D0C, "green"),
    "fat mushroom, yellow": lambda: fat_mushroom(1, 0x9B5A4225, "yellow"),
    "fat mushroom, red": lambda: fat_mushroom(0.679, 0xDBAB3FE0, "red"),
}
