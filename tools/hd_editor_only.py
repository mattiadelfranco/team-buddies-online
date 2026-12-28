#!/usr/bin/env python3
"""Adds what only a map or a set of weapons made with the Level Editor shows in a battle to the file of drawings tools/hd_arms.py packs:
the weapons the game never hands out, whose looks a set can choose ("model_folder", docs/TBWEAPONS_FORMAT.md), and the rocket, a
vehicle whose picture the battles' maps don't load.

  hd_editor_only.py ARMS.dat OUT.dat

Each is drawn here, as tools/hd_worn.py draws the things that are worn: in the axes and the units of the game's mesh it stands for.
"""
import math, sys
import hd_worn
from hd_arms import cross, norm, sub
from hd_worn import Drawing, add

BLACK, STEEL, WHITE = "#141416", "#a9adb3", "#f6f6f2"
BLUE, GREY, YELLOW = "#2840b4", "#74797f", "#f6cf12"
MAGENTA, PINK = "#e84ad2", "#f6a4e8"
HULL, HULL_DARK, HULL_BLUE = "#cdd2ba", "#5c6664", "#386eb6"

distance = math.dist
halfway = lambda a, b, t=.5: [x + (y - x) * t for x, y in zip(a, b)]


class Thing(Drawing):
    def beam(self, start, end, up, tall, wide, color, thinner=1, **how):
        """A bar with four sides; tall, wide: half its size along `up` and across; thinner: its far end against the near one."""
        corner = math.sqrt(2)  # of a square, against half its side
        self.tube(start, sub(end, start), [(0, corner), (distance(start, end), corner * thinner)], color, 4, (tall, wide), up, **how)

    def arrow(self, middle, way, up, out, size):
        """The white arrow the weapons have on their sides: flat, just off the side that faces `out`."""
        way, up = norm(way), norm(up)
        at = lambda ahead, high: add(add(add(middle, way, ahead * size), up, high * size), norm(out), .8)
        head = [at(1, 0), at(0, .8), at(0, -.8)]
        shaft = [at(0, .32), at(-.9, .32), at(-.9, -.32), at(0, -.32)]
        self.faces([head, shaft], WHITE, .9, False, inside=add(middle, norm(out), -10))


def bow():
    """Its limbs bend back from the grip along z; the string is behind it."""
    d, across = Thing(), [0, 1, 0]
    tips, ends, grip = ([32, -22, -342], [-43, -80, 331]), ([12, -29, -283], [-50, -75, 268]), ([60, -43, -50], [48, -51, 54])
    d.beam(*grip, [1, 0, 0], 17, 31, GREY)
    for tip, end, root in zip(tips, ends, grip):
        d.beam(root, end, [1, 0, 0], 13, 28, BLUE, .6)
        d.beam(halfway(root, end, -.02), halfway(root, end, .05), [1, 0, 0], 18.5, 32.5, BLACK)
        d.beam(halfway(root, end, .95), halfway(end, tip, .12), [1, 0, 0], 10.5, 20, BLACK)
        d.beam(end, tip, [1, 0, 0], 7, 16, STEEL, .75)
        front = norm(cross(across, sub(end, root)))
        front = front if front[0] > 0 else [-x for x in front]
        d.arrow(add(halfway(root, end), front, 10.8), sub(end, root), across, front, 21)
    knots = [add(end, [-1, 0, 0], 10) for end in ends]
    d.tube(knots[0], sub(knots[1], knots[0]), [(0, 2.6), (distance(*knots), 2.6)], WHITE, 4, low=.8)
    return d.parts


def double_barrel():
    d = Thing()
    muzzle, breech, bend, butt = [278, 52, -404], [80, -48, -84], [33, -74, 8], [73, -70, 128]
    way, up, apart = norm(sub(muzzle, breech)), [35, 10, 25], norm([-31, 84, 8])
    long = distance(muzzle, breech)
    for side in (-1, 1):
        at = add(breech, apart, 22.5 * side)
        d.tube(at, way, [(-6, 21), (long - 2, 21)], STEEL, 10, up=up)
        d.tube(at, way, [(long - 22, 25), (long, 25)], GREY, 10, up=up)
        d.disc(add(at, way, long + .8), way, 14, BLACK, 10, up=up)
    d.beam(add(breech, way, 96), add(breech, way, 190), up, 27, 49, BLUE)
    for side in (-1, 1):
        out = [x * side for x in apart]
        d.arrow(add(add(breech, way, 140), out, 49), way, up, out, 24)
    d.beam(add(breech, way, -4), add(breech, way, 14), up, 29, 51, BLACK)
    d.beam(breech, bend, up, 27, 45, BLUE)
    d.beam(halfway(bend, breech, .1), butt, [1, 0, -.35], 31, 37, WHITE, 1.1)
    return d.parts


def laser_upgrade():
    """The laser's bell grown into a drum with a lens; up is -z."""
    d, up = Thing(), [0, 0, -1]
    front, back, neck, joint, rear = [299, -386, -117], [243, -299, -117], [222, -267, -114], [168, -185, -109], [92, -66, -109]
    way = norm(sub(front, back))
    long = distance(front, back)
    d.tube(back, way, [(0, 68), (long, 56)], MAGENTA, 8, up=up)
    d.tube(back, way, [(-9, 72), (9, 72)], BLACK, 8, up=up)
    d.tube(back, way, [(long - 1, 47), (long + 5, 43)], PINK, 8, up=up)
    d.disc(add(back, way, long + 5.8), way, 30, WHITE, 12, up=up)
    d.disc(add(back, way, long + 7.2), way, 19, BLACK, 12, up=up)
    d.tube(neck, way, [(-6, 25), (distance(neck, back) - 6, 62)], YELLOW, 8, up=up)
    d.tube(joint, way, [(-8, 23), (distance(joint, neck) + 4, 23)], YELLOW, 8, up=up)
    d.beam(joint, rear, up, 46, 43, MAGENTA, .92)
    d.beam(add(joint, way, -10), add(joint, way, 5), up, 48, 45, BLACK)
    across = norm(cross(way, up))
    for side in (-1, 1):
        out = [x * side for x in across]
        d.arrow(add(halfway(joint, rear, .5), out, 41.6), way, up, out, 30)
    d.beam([102, -82, -72], [84, -56, 30], way, 34, 36, YELLOW)
    return d.parts


def animal_gun():
    """A short gun with a wide grip; up is -z."""
    d, up = Thing(), [0, 0, -1]
    muzzle, breech, rear = [135, -187, -36], [88, -89, -45], [55, -12, -45]
    way = norm(sub(muzzle, breech))
    long = distance(muzzle, breech)
    d.tube(breech, way, [(-6, 23), (long - 2, 23)], STEEL, 10, up=up)
    d.tube(breech, way, [(long - 18, 28), (long, 28)], GREY, 10, up=up)
    d.disc(add(breech, way, long + .8), way, 17, BLACK, 10, up=up)
    d.beam(breech, rear, up, 36, 31, GREY, 1.02)
    d.beam(add(breech, way, -4), add(breech, way, 8), up, 38, 33, BLACK)
    across = norm(cross(way, up))
    for side in (-1, 1):
        out = [x * side for x in across]
        d.arrow(add(halfway(breech, rear, .48), out, 31.8), way, up, out, 25)
    grip = [68, -38, 0]
    d.beam(add(grip, up, 14), add(grip, up, -10), way, 37, 31, BLACK)
    d.beam(add(grip, up, -8), add(grip, up, -42), way, 39, 33, BLUE)
    return d.parts


def rocket():
    """It flies along y, up is x: a drum with three fins, in front of it a bowl with the nose's ball and spike."""
    d, ahead, up, middle = Thing(), [0, 1, 0], [1, 0, 0], [-12, 0, 0]
    hull = lambda rings, color, **how: d.tube(middle, ahead, rings, color, 12, up=up, **how)
    hull([(-846, 6), (-540, 172)], HULL)
    hull([(-546, 184), (-516, 192)], HULL_DARK)
    hull([(-516, 180), (-20, 336)], HULL)
    hull([(-22, 352), (24, 356)], WHITE)
    hull([(24, 344), (380, 362)], HULL)
    for y in (110, 280):
        hull([(y, 362), (y + 26, 363)], HULL_DARK)
    hull([(380, 372), (413, 372)], HULL_DARK)
    for z in (-150, -50, 50, 150):  # the grille of its front, above the bowl
        d.beam([-20, 415, z], [270 - abs(z) * .5, 415, z], ahead, 6, 22, HULL, ink=False)

    # the bowl: half a ring at each place, open side up
    half_turn = [math.pi * (.5 + k / 8) for k in range(9)]
    rings = [[[top + deep * math.cos(a), y, wide * math.sin(a)] for a in half_turn] for y, top, deep, wide in ((413, -60, 312, 366), (653, -50, 240, 286), (830, -25, 118, 142))]
    skin = [[a[k], a[k + 1], b[k + 1], b[k]] for a, b in zip(rings, rings[1:]) for k in range(8)]
    d.faces(skin + [rings[0], rings[-1]], HULL_BLUE, inside=[-140, 600, 0])
    deck = [[a[0], a[-1], b[-1], b[0]] for a, b in zip(rings, rings[1:])]
    d.faces(deck, HULL_DARK, inside=[-140, 600, 0])
    plate = [[-52, 450, 230], [-52, 450, -230], [-44, 635, -170], [-44, 635, 170]]
    d.faces([[add(p, up, 3) for p in plate]], HULL, .8, False, inside=[-140, 600, 0])

    nose = [-90, 0, 0]
    d.tube(nose, ahead, [(815, 50), (875, 122), (940, 100)], HULL_BLUE, 8, up=up)
    d.tube(nose, ahead, [(940, 74), (962, 66)], WHITE, 8, up=up)
    d.tube(nose, ahead, [(962, 46), (1130, 24)], HULL_DARK, 8, up=up)
    d.tube(nose, ahead, [(1130, 24), (1277, 2)], HULL_BLUE, 8, up=up)

    for turn in (0, 120, 240):
        out = [math.cos(math.radians(turn)), 0, math.sin(math.radians(turn))]
        fin(d, out, [(10, 320, 52), (-267, 780, 38), (-345, 768, 38), (-150, 270, 52)], WHITE)
        fin(d, out, [(-150, 270, 50), (-345, 768, 36), (-619, 623, 28), (-470, 170, 40)], HULL_BLUE)
        fin(d, out, [(-345, 768, 36), (-1002, 667, 2), (-619, 623, 28)], HULL_BLUE)
    return d.parts


def fin(d, out, outline, color):
    """A flat piece that stands on the hull; outline: how far ahead, how far out, half how thick it is there."""
    side = cross(out, [0, 1, 0])
    left, right = ([add([far * out[0], along, far * out[2]], side, thick * k) for along, far, thick in outline] for k in (1, -1))
    ends = range(len(outline))
    centre = [sum(p[k] for p in left + right) / (2 * len(outline)) for k in range(3)]
    d.faces([left, right] + [[left[i - 1], left[i], right[i], right[i - 1]] for i in ends], color, inside=centre)


THINGS = [("bow", "668E2EFE", bow), ("double barrel", "5E074E42", double_barrel), ("laser upgrade", "926D0F67", laser_upgrade), ("animal gun", "8B8DEB6F", animal_gun),
          ("rocket", "5F4DA749", rocket)]

if __name__ == "__main__":
    hd_worn.main(*sys.argv[1:], things=THINGS)
