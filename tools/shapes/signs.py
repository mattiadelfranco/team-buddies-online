"""What lies flat on an upright side of a thing: windows and lettering.

Such a piece is made as it is read, u to the reader's right, v up, d towards the reader. `on_side` then puts it on the model.
"""
import math
from shapes.palette import BRASS, DARK, PALE, flat
from shapes.solid import block, rect, slab

# From (u, v, d) to the model's axes, for a side that looks that way
SIDES = {"front": lambda p: (-p[0], p[1], p[2]), "back": lambda p: (p[0], p[1], -p[2]),
         "right": lambda p: (p[2], p[1], p[0]), "left": lambda p: (-p[2], p[1], -p[0])}


def on_side(side, far, pieces):
    """The pieces on the side that looks that way, so far from the model's middle"""
    turn = SIDES[side]
    return [p.moved(z=far).each(turn, turn) for p in pieces]


def window(u, v, across=1, up=1, frame=24):
    """A window from corner to corner, u = (from, to), its frame around so many black panes, each with two streaks of light"""
    out = [block(flat(BRASS), u, v, (-10, 6), 0)]
    wide, high = ((u[1] - u[0] - frame) / across, (v[1] - v[0] - frame) / up)
    for i in range(across):
        for j in range(up):
            left, low = u[0] + frame + i * wide, v[0] + frame + j * high
            w, h = wide - frame, high - frame
            out.append(slab(flat(DARK), "z", rect(left, left + w, low, low + h), 0, 8, 0, 0))
            for foot, thick in ((0.22, 0.17), (0.5, 0.08)):    # the streaks rise to the right, from edge to edge
                line = [(left, low + h * foot), (left + w, low + h * (foot + 0.3)), (left + w, low + h * (foot + 0.3 + thick)), (left, low + h * (foot + thick))]
                out.append(slab(flat(PALE), "z", line, 4, 10))
    return out


# ---------------------------------------------------------------- lettering: strokes in a box 1 high, a letter's middle at u = 0
def arc(u, v, wide, high, a, b, steps=9):
    """Points on an oval around (u, v), from angle a to b in degrees, 0 to the right"""
    turns = [math.radians(a + (b - a) * k / steps) for k in range(steps + 1)]
    return [(u + wide * math.cos(t), v + high * math.sin(t)) for t in turns]


def oval(u, v, wide, high):
    return [arc(u, v, wide, high, 0, 180), arc(u, v, wide, high, 180, 360)]


STEM = 0.36  # how far from a letter's middle its upright stroke is
LETTERS = {
    "b": [[(-STEM, 0), (-STEM, 1)], *oval(0, 0.32, STEM, 0.32)],
    "d": [[(STEM, 0), (STEM, 1)], *oval(0, 0.32, STEM, 0.32)],
    "u": [[(-STEM, 0.66), *arc(0, 0.32, STEM, 0.32, 180, 360), (STEM, 0.66)], [(STEM, 0.4), (STEM, 0)]],
    "i": [[(0, 0), (0, 0.6)], [(0, 0.84), (0, 1)]],
    "e": [[(-STEM, 0.32), (STEM, 0.32)], arc(0, 0.32, STEM, 0.32, 0, 315)],
    "1": [[(-0.2, 0.78), (0.08, 1), (0.08, 0)]],
    "0": oval(0, 0.5, STEM, 0.5),
    "4": [[(0.18, 0), (0.18, 1), (-0.36, 0.3), (0.38, 0.3)]],
}


def stroke(look, line, thick, d):
    """A line of points, made so thick: a piece for each step of it, as the line may cross itself; its corners are mitred"""
    sides = []
    for k, (u, v) in enumerate(line):
        before, after = line[max(k - 1, 0)], line[min(k + 1, len(line) - 1)]
        ways = [(math.atan2(b[1] - a[1], b[0] - a[0])) for a, b in ((before, (u, v)), ((u, v), after)) if a != b]
        turn = math.remainder(ways[-1] - ways[0], math.tau) / 2
        way, reach = ways[0] + turn + math.pi / 2, thick / 2 * min(1.6, 1 / math.cos(turn))
        sides.append((reach * math.cos(way), reach * math.sin(way)))
    edges = [((u + a, v + b), (u - a, v - b)) for (u, v), (a, b) in zip(line, sides)]
    return [slab(look, "z", [here[0], here[1], there[1], there[0]], *d) for here, there in zip(edges, edges[1:])]


def lettering(text, u, v, thick, d=(4, 8)):
    """The text in black from u[0] to u[1], as high as v = (from, to); every letter gets the same room"""
    room, high = (u[1] - u[0]) / len(text), v[1] - v[0] - thick
    out = []
    for n, letter in enumerate(text):
        middle, wide = u[0] + (n + 0.5) * room, min(room * 0.95, high * 2)
        for line in LETTERS[letter]:
            out += stroke(flat(DARK), [(middle + a * wide, v[0] + thick / 2 + b * high) for a, b in line], thick, d)
    return out
