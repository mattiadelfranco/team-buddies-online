"""The machines of the missions: the generator, the mechs' charger, and the power station under its white ball. They stand on one kind of
foot: steel corners, a riveted rim, a window on each side, black and yellow stripes at the ground."""
import math

from shapes.animal_parts import Body
from shapes.palette import (BLACK, HAT_SHEEN, HAZARD, INK, LIGHTNING, MACHINE_GREEN, MACHINE_GREEN_DARK, MACHINE_GREEN_LIGHT, MACHINE_NIGHT, MACHINE_POST,
                            MACHINE_RUNG, MACHINE_WHITE, RIM_BLUE, RIM_LIGHT, STEEL, TOWER_LIGHT, TOWER_WHITE, flat)
from shapes.building_parts import SIDES, on_walls, painted
from shapes.scenery_parts import ball, disc, narrowed, patch, pillar
from shapes.solid import MIDDLE, norm, part, rect, slab, turned_on

ASKEW = ((0, 1, 0), (0.025, 0, -1), (1, 0, 0.025))     # how the meshes lie


def rivet(look, u, v, r, out=8):
    """A round head with a black rim and a spot of light"""
    return [painted(INK, disc(u, v, r * 1.5, n=12), out), painted(look, disc(u, v, r, n=12), out + 4),
            painted(TOWER_WHITE, disc(u - r * 0.3, v + r * 0.34, r * 0.34, n=8), out + 8)]


def hazard(half, low, high, count, out=8):
    """Yellow strokes that lean, on black"""
    step, lean = 2 * half / count, (high - low) * 0.7
    strokes = []
    for k in range(-1, count + 1):
        a = -half + step * k
        whole = [(a, low), (a + step * 0.5, low), (a + step * 0.5 + lean, high), (a + lean, high)]
        strokes.append([(min(max(u, -half), half), v) for u, v in whole])
    return [painted(INK, rect(-half, half, low, high), out),
            *(painted(HAZARD, s, out + 4) for s in strokes if max(u for u, _ in s) - min(u for u, _ in s) > step * 0.5)]


def pill(u, v, wide, tall, n=6):
    """The outline of a window with round ends"""
    r = min(wide, tall)
    ends = [(u + (wide - r) * way + r * math.cos(t), v + r * math.sin(t)) for way, start in ((1, -math.pi / 2), (-1, math.pi / 2))
            for t in (start + math.pi * k / n for k in range(n + 1))]
    return ends


def lit_window(v, wide, tall, out=10):
    """A dark window with a pale lip under it and light across the glass"""
    stroke = lambda a, b: [(a - tall * 0.8, v - tall * 0.8), (b - tall * 0.8, v - tall * 0.8), (b + tall * 0.5, v + tall * 0.8),
                           (a + tall * 0.5, v + tall * 0.8)]
    return [painted(TOWER_LIGHT, pill(0, v - tall * 0.2, wide, tall), out), painted(INK, pill(0, v, wide, tall), out + 5),
            painted(MACHINE_RUNG, stroke(-wide * 0.3, wide * 0.16), out + 10), painted(TOWER_LIGHT, stroke(wide * 0.16, wide * 0.3), out + 10)]


# ---------------------------------------------------------------- the foot of the generator and of the charger
def machine_foot(half, rivets):
    """rivets: how many the rim has on each side"""
    top, share = 639, half / 655
    size = 0.55 + 0.45 * share
    side = [painted(INK, rect(-half * 0.72, half * 0.72, 4, 516), 4),
            painted(MACHINE_GREEN, [(-half * 0.55, 150), (half * 0.55, 150), (half * 0.55, 420), (half * 0.45, 500), (-half * 0.45, 500), (-half * 0.55, 420)],
                    8), *lit_window(322, half * 0.4, 92 * size), *hazard(half * 0.6, 6, 140, round(5 + 3 * share))]
    for way in (-1, 1):
        block = lambda grow: [(way * u, v)
                              for u, v in ((half * 0.6 - grow, 500), (half, 500), (half, 366 - grow), (half * 0.76 - grow, 366 - grow),
                                           (half * 0.6 - grow, 420 - grow))]
        side += [painted(INK, block(12), 8), painted(MACHINE_NIGHT, block(0), 13),
                 painted(TOWER_LIGHT, [(way * u, v) for u, v in ((half * 0.6, 480), (half, 480), (half, 498), (half * 0.6, 498))], 17)]
        side += [q for u in (0.71, 0.89) for q in rivet(MACHINE_RUNG, way * half * u, 424, 19 * size, 17)]
        side += [painted(TOWER_LIGHT, [(way * u, v) for u, v in ((half * 0.76, 330), (half, 330), (half, 344), (half * 0.76, 344))], 6)]
        side += [q for v in (92, 226) for q in rivet(MACHINE_RUNG, way * half * 0.87, v, 21 * size, 5)]
    rim = [painted(TOWER_LIGHT, rect(-half, half, 622, 638), 6), painted(MACHINE_GREEN_DARK, rect(-half, half, 528, 540), 6)]
    rim += [q for k in range(rivets) for q in rivet(MACHINE_GREEN_LIGHT, (2 * k + 1 - rivets) * half / rivets, 580, 25 * size, 6)]
    return [pillar(MACHINE_POST, half, (0, 512), 12), pillar(flat(INK), half - 6, (506, 530), 0), pillar(MACHINE_GREEN, half + 4, (524, top), 14),
            *on_walls(half, side), *on_walls(half + 4, rim)]


# ---------------------------------------------------------------- what stands on it
def coil(half, low, high):
    """The dark opening of a sloping side: a rod up its middle, rungs across it"""
    pieces = [painted(BLACK, rect(-half, half, low, high), 4), painted(MACHINE_POST, rect(-24, 24, low + 14, high - 40), 9)]
    for k in range(4):
        v, wide = low + 44 + (high - low - 60) * k / 4, half * 0.84
        pieces += [painted(MACHINE_RUNG, pill(0, v, wide, 27), 14), painted(MACHINE_POST, pill(0, v - 3, wide - 26, 11), 18),
                   painted(TOWER_LIGHT, rect(-30, 30, v - 15, v + 15), 22)]
    return pieces


def flash(v, r):
    """A stroke of lightning on a round black sign"""
    bolt = [(0.46, 0.7), (-0.8, 0), (-0.13, -0.02), (-0.46, -0.7), (0.8, 0.13), (0.09, 0.16)]
    return [painted(BLACK, disc(0, v, r, r * 1.04, 28), 4), painted(LIGHTNING, [(x * r, v + y * r) for x, y in bolt], 10)]


def sloping(low, half, inner, signs):
    """The white upper half, inner wide at its top. signs: the sides with the lightning; the others have a coil"""
    high = 1278
    wide = lambda p: (p[0] / (1 - (1 - inner / half) * (p[1] - low) / (high - low)), p[1], p[2])   # round once the sides lean
    sign = [p.each(wide, lambda n: n) for p in flash(low + 258, half * 0.64)]
    pieces = [pillar(MACHINE_WHITE, half, (low, high), 14), *on_walls(half, sign, *(s for s in SIDES if s not in signs)),
              *on_walls(half, coil(half * 0.7, low + 26, high - 34), *signs)]
    return [narrowed(p, low, high, inner / half, half) for p in pieces]


def arm(a, b, r, end, rings, bars=8):
    """A black arm from a to b, r wide and then `end`, in a net of bars and rings, bright where these meet"""
    way, long = norm([q - p for p, q in zip(a, b)]), math.dist(a, b)
    wide = lambda t: r + (end - r) * t / long

    def skin(lift):
        return lambda turn, t: ((math.sin(turn) * (wide(t) + lift), t, math.cos(turn) * (wide(t) + lift)), (math.sin(turn), 0, math.cos(turn)))
    pieces = [turned_on(BLACK, "y", MIDDLE, [(0, r), (long, end)], 0, 24)]
    heights = [long * (k + 0.5) / rings for k in range(rings)]
    thin = r * 0.12
    for t in heights:
        pieces.append(patch(flat(MACHINE_POST), skin(4), (0, math.tau), (t - thin, t + thin), 24, 1))
    for k in range(bars):
        turn, half = math.tau * k / bars, 0.12
        pieces.append(patch(flat(MACHINE_POST), skin(4), (turn - half, turn + half), (2, long - 2), 1, 1))
        pieces += [patch(flat(MACHINE_RUNG), skin(8), (turn - half, turn + half), (t - thin, t + thin), 1, 1) for t in heights]
    tilt, turn = math.acos(way[1]), math.atan2(way[0], way[2])

    def lean(v):
        y, z = v[1] * math.cos(tilt) - v[2] * math.sin(tilt), v[1] * math.sin(tilt) + v[2] * math.cos(tilt)
        return v[0] * math.cos(turn) + z * math.sin(turn), y, z * math.cos(turn) - v[0] * math.sin(turn)
    return [p.each(lean, lean).moved(*a) for p in pieces]


def black_ball(x, y, z, r):
    """With a soft light on it, from above"""
    def skin(turn, up):
        way = (math.sin(turn) * math.cos(up), math.sin(up), math.cos(turn) * math.cos(up))
        return (x + way[0] * (r + 3), y + way[1] * (r + 3), z + way[2] * (r + 3)), way
    return [ball(BLACK, (x, y, z), r, 28),
            *(patch(flat(HAT_SHEEN), skin, (turn - 0.42, turn + 0.42), (0.72, 0.94), 6, 2) for turn in (math.pi / 4 + math.pi / 2 * k for k in range(4)))]


def generator():
    pieces = machine_foot(655, 8) + [slab(MACHINE_WHITE, "y", rect(-652, 652, -652, 652), 634, 652, 6, 14)] + sloping(648, 366, 197, ("right", "left"))
    for a in (37, 143, 264):                     # the three arms, a ball on each
        x, z = math.sin(math.radians(a)), math.cos(math.radians(a))
        pieces += arm((x * 130, 1180, z * 130), (x * 480, 1650, z * 480), 78, 92, 5) + black_ball(x * 558, 1728, z * 558, 158)
    return {"whole": part(0x0C3D55CA, MIDDLE, pieces, turn=ASKEW)}


def charger():
    return {"foot": part(0xE055F1A2, MIDDLE, machine_foot(383, 8) + sloping(640, 378, 192, ("ahead", "left")), turn=ASKEW),
            "neck": part(0x1E325237, (1, 1279, 0), arm((0, 1276, 0), (0, 1744, 0), 134, 160, 4)),
            "ball": part(0x9DF3FACF, (1, 1988, 0), black_ball(0, 2022, 0, 288))}


# ---------------------------------------------------------------- the power station
class Dome(Body):
    """The white ball: a paper lies before it on each side"""

    def __init__(self, look, middle, r, rows=22, sides=36):
        self.middle = middle
        ring = lambda t: [(r * math.sin(t) * math.cos(q), middle - r * math.cos(t), r * math.sin(t) * math.sin(q))
                          for q in (math.tau * k / sides for k in range(sides))]
        super().__init__(look, [ring(math.pi * k / rows) for k in range(rows + 1)])

    def on_paper(self, p, way):
        return self.before(0)(p, way)

    def before(self, degrees):
        """The paper of who looks at it from there, 0 ahead of it and 90 on its right: to the right, up from the ball's middle"""
        c, s = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))
        return lambda p, way: (p[2] * s - p[0] * c, p[1] - self.middle) if way[0] * s + way[2] * c > 0.1 else None


def warning(dome, degrees):
    """The sign for what shines: three yellow blades around a dot, on black"""
    on = dome.before(degrees)
    blade = lambda a: [(r * math.cos(t), r * math.sin(t)) for r, turns in ((92, range(4, -1, -1)), (244, range(5)))
                       for t in (math.radians(a - 30 + 15 * k) for k in turns)]
    return [dome.painted(BLACK, disc(0, 0, 284, n=32), layer=2, on=on),
            dome.painted(HAZARD, *(blade(a) for a in (90, 210, 330)), disc(0, 0, 62, n=16), layer=4, on=on)]


def bolts(dome, degrees):
    on = dome.before(degrees)
    spots = [(u, v) for u in (-150, 150) for v in (-226, 0, 226)]
    return [dome.painted(INK, *(disc(u, v, 50, n=14) for u, v in spots), layer=2, on=on),
            dome.painted(RIM_BLUE, *(disc(u, v, 36, n=14) for u, v in spots), layer=4, on=on),
            dome.painted(TOWER_WHITE, *(disc(u - 10, v + 12, 13, n=8) for u, v in spots), layer=6, on=on)]


def power_station():
    half, inner = 655, 485
    side = [painted(MACHINE_GREEN_DARK, rect(-inner, inner, 130, 540), 5), painted(MACHINE_GREEN, rect(-inner + 26, inner - 26, 156, 514), 9),
            painted(MACHINE_GREEN_LIGHT, rect(-inner + 26, inner - 26, 500, 514), 12), painted(MACHINE_GREEN_DARK, rect(-7, 7, 156, 500), 12),
            painted(MACHINE_GREEN_DARK, rect(-inner + 26, inner - 26, 334, 348), 12), painted(MACHINE_GREEN_LIGHT, pill(0, 340, 452, 128), 16),
            *lit_window(340, 418, 98, 20), *hazard(inner, 6, 124, 9), painted(INK, rect(-half, half, 540, 556), 9),
            painted(RIM_BLUE, rect(-half, half, 556, 700), 5), painted(RIM_LIGHT, rect(-half, half, 684, 700), 9),
            *(q for u in (-370, -185, 0, 185, 370) for q in rivet(STEEL, u, 622, 27, 9))]
    for way in (-1, 1):
        post = lambda look, a, b, out: painted(look, rect(*sorted((way * a, way * b)), 4, 700), out)
        side += [post(INK, inner - 16, inner + 4, 11), post(MACHINE_POST, inner, half, 13), post(RIM_BLUE, half - 20, half - 4, 17),
                 *(q for v in (90, 345, 600) for q in rivet(STEEL, way * 574, v, 27, 17))]
    dome = Dome(MACHINE_WHITE, 1338, 604)
    seams = [dome.band(INK, v - 13, v + 13, 2, "y") for v in (1338 - 330, 1338 + 330)]
    signs = [q for a in (30, 150, 270) for q in warning(dome, a)] + [q for a in (90, 210, 330) for q in bolts(dome, a)]
    lid = [pillar(MACHINE_POST, half, (0, 706), 14), narrowed(slab(RIM_LIGHT, "y", rect(-half, half, -half, half), 700, 764, 12, 14), 706, 764, 0.92, half)]
    return {"whole": part(0x2B23984C, MIDDLE, [*lid, *on_walls(half, side), dome.body(), *seams, *signs], turn=ASKEW)}


MODELS = {"generator": generator, "charger": charger, "power station": power_station}
