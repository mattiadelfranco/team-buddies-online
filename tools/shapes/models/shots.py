"""The missiles and the bombs of what flies. Shells, rockets and grenades are drawn by game/hd/scene/scene_shots.cpp, which also says
in what colour these are painted (SHOT_PAINT here): every weapon has its own."""
from shapes.palette import BLAZE, BRIGHT_YELLOW, DARK, GREY_FIN, PALE, SHOT_METAL, SHOT_PAINT, flat
from shapes.solid import MIDDLE, part, slab, turned_on
from shapes.vehicle_parts import lying_on

LYING = ((0, 1, 0.025), (-1, 0, 0), (0, 0.025, -1))      # how most of their meshes lie
STRAIGHT = ((0, 1, 0), (-1, 0, 0), (0, 0, -1))


def body(profile, *bands, r=6):
    """What flies ahead: its profile [(how far ahead, how far from its middle)...] from its back to its point, in bands of one colour
    after the other, each (look, how far ahead it ends)"""
    def wide(z):
        for (a, one), (b, other) in zip(profile, profile[1:]):
            if a <= z <= b:
                return one + (other - one) * (z - a) / (b - a)

    pieces, back = [], profile[0][0]
    for look, front in bands:
        line = [(back, wide(back)), *((z, w) for z, w in profile if back < z < front), (front, wide(front))]
        pieces.append(turned_on(look, "z", MIDDLE, line, r))
        back = front - 2 * r                       # the next one begins within it: no gap where both are round
    return pieces


def nozzle(back, r, look):
    return [turned_on(flat(look), "z", MIDDLE, [(back - 3, r), (back + 6, r)]), turned_on(flat(DARK if look == DARK else PALE), "z", MIDDLE, [(back - 6, r * 0.7), (back + 6, r * 0.7)])]


def fins(look, front, back, far, *turns):
    """Sharp at their ends and dark at their feet: from `front` to `back`, how far out they go, and how each is turned from straight up"""
    outline = [(front, 26), (back + 0.62 * (front - back), 50), (back, far), (back + 0.36 * (front - back), 26)]
    foot = [(z, min(y, 48)) for z, y in outline]
    return [slab(one, "x", line, -wide, wide, 8, 6).turned("z", turn) for turn in turns for one, line, wide in ((look, outline, 11), (DARK, foot, 14))]


def arrows(back, front, half, low, high, *turns):
    """They point ahead on its sides, their heads twice `half` wide. low, high: how far its side is from its middle at the two ends of an arrow"""
    long = front - back
    shape = lambda by: [(-0.4 * half - by, back - by), (0.4 * half + by, back - by), (0.4 * half + by, front - 0.42 * long - by), (half + 2 * by, front - 0.42 * long - by),
                        (0, front + 1.8 * by), (-half - 2 * by, front - 0.42 * long - by), (-0.4 * half - by, front - 0.42 * long - by)]
    side = ((0, low, back), (10, low, back), (0, high, front))
    return [lying_on(look, shape(by), *side, thick).turned("z", turn) for turn in turns for look, by, thick in ((DARK, 5, 2), (PALE, 0, 4))]


def mean_missile():
    line = [(-36, 32), (4, 54), (106, 3)]
    return {"missile": part(0x5DD0E6AC, MIDDLE, [*body(line, (SHOT_PAINT, 6), (DARK, 24), (SHOT_METAL, 106)), *nozzle(-36, 20, DARK),
                                                *fins(BRIGHT_YELLOW, 14, -62, 76, -72, 72, 180)], turn=LYING)}


def jet_missile():
    line = [(-138, 32), (-92, 54), (399, 3)]
    return {"missile": part(0x19A22D1B, MIDDLE, [*body(line, (BRIGHT_YELLOW, -112), (DARK, -84), (SHOT_PAINT, 300), (DARK, 336), (BRIGHT_YELLOW, 399)), *nozzle(-138, 26, BLAZE),
                                                *fins(BRIGHT_YELLOW, -74, -165, 76, -72, 72, 180), *arrows(-10, 150, 17, 46, 28, -36, 36, -108, 108)], turn=STRAIGHT)}


def dropped_bomb():
    """It falls: its point is below"""
    line = [(-64, 40), (60, 52), (106, 4)]
    bomb = [*body(line, (DARK, -30), (SHOT_PAINT, 56), (DARK, 66), (SHOT_METAL, 106)), *fins(GREY_FIN, 10, -92, 62, 0, 90, 180, 270)]
    return {"bomb": part(0x55D44A5E, MIDDLE, [piece.turned("x", -90) for piece in bomb], turn=LYING)}


def guided_bomb():
    line = [(-124, 31), (82, 33), (154, 3)]
    return {"bomb": part(0x398816AE, MIDDLE, [*body(line, (SHOT_PAINT, 104), (DARK, 122), (BRIGHT_YELLOW, 154)), *nozzle(-124, 24, BLAZE),
                                             *arrows(-50, 60, 17, 32, 33, 0, 72, 144, 216, 288)], turn=LYING)}


def homing_missile():
    line = [(-96, 11), (0, 18), (106, 2)]
    return {"missile": part(0x0BA49687, MIDDLE, [*body(line, (SHOT_PAINT, -8), (DARK, 10), (SHOT_METAL, 106), r=3), *nozzle(-96, 8, DARK)], turn=LYING)}


MODELS = {"mean missile": mean_missile, "jet missile": jet_missile, "dropped bomb": dropped_bomb, "guided bomb": guided_bomb,
          "homing missile": homing_missile}
