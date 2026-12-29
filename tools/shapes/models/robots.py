"""What walks: the walkers and the big boss, put together from the same feet and hands; and the machine with two arms."""
import math
from shapes.palette import SOFT_BLACK, BRASS, BRIGHT_YELLOW, DARK, GREEN, WALKER_GREY, ORANGE, PALE, BRIGHT_RED, SKY, BOSS_METAL, ENAMEL, flat
from shapes.signs import on_side
from shapes.solid import MIDDLE, around, block, both, many_sided, part, rect, rod, rounded, slab, turned_on
from shapes.vehicle_parts import opening

# how the meshes of these bodies lie, as the disc has them at rest
HEAD_UP, WAIST_DOWN = ((0, 0.999, -0.049), (0, -0.049, -0.999), (1, 0, 0)), ((0, -1, -0.025), (0, 0.025, -1), (-1, 0, 0))
RIGHT_FOOT, LEFT_FOOT = ((0, -0.29, 0.957), (-0.025, -0.957, -0.29), (-1, 0.023, 0.007)), ((-0.007, -0.29, 0.957), (-0.048, -0.956, -0.29), (-0.999, 0.048, 0.007))
LEFT_HAND, RIGHT_HAND = ((0.471, -0.882, 0), (-0.882, -0.471, 0), (0, 0, 1)), ((-0.535, -0.845, 0.025), (0.845, -0.535, 0), (-0.013, -0.021, -1))
BACKWARDS = ((0, 1, 0.025), (-1, 0, 0), (0, 0.025, -1))


def foot(x, sole, upper, size=1):
    """The right foot, its middle at x: an open boot with a sole of another colour"""
    line = lambda *points: [(z * size, y * size) for z, y in points]
    at = lambda look, outline, by, r: slab(look, "x", outline, (x - 128 - by) * size, (x + 128 + by) * size, r * size, r * size * 1.3)
    return [at(sole, line((-320, -8), (252, -12), (241, 58), (-320, 58)), 0, 14), at(DARK, line((-316, 48), (238, 48), (236, 80), (-316, 80)), -4, 5),
            at(upper, line((-318, 72), (237, 72), (209, 217), (-75, 218), (-78, 98), (-316, 224)), 0, 14)]


def feet(right, left, sole, upper, size=1):
    """Both parts, by the hashes of the disc's meshes"""
    pieces = foot(172, sole, upper, size)
    lean = lambda degrees: (lambda p: p.turned("z", degrees, (172 * size, 114, 0)))
    return {"right foot": part(right, (197, 114, -325), [lean(-0.7)(p) for p in pieces], turn=RIGHT_FOOT),
            "left foot": part(left, (-191, 114, -325), [lean(2)(p).mirrored() for p in pieces], turn=LEFT_FOOT)}


def hand(look, at, size=1, half=93, glove=None):
    """The right hand, a claw that is open towards the body; at: the middle of its opening. glove: the look of the lower finger's end"""
    claw = [(-60, 78), (-7, 172), (74, 185), (183, 142), (187, -16), (82, -187), (-60, -125), (-60, -6), (56, -3), (-8, 80)]
    put = lambda look, points, by, r: slab(look, "z", [(x * size, y * size) for x, y in points], -half - by, half + by, r, r * 1.2).moved(*at)
    out = [put(look, claw, 0, 22)]
    if glove:
        out += [put(DARK, [(-34, -140), (6, -158), (6, 0), (-34, 0)], 3, 6), put(glove, [(-66, -128), (-20, -148), (-20, 3), (-66, -2)], 5, 12)]
    return out


# ---------------------------------------------------------------- the walkers
def walker_head(body, second):
    """A round shell with a black visor and two eyes, open at the top, and behind the opening half a dome"""
    ring = lambda r, a, b, steps: [(r * math.sin(t), r * math.cos(t)) for t in (math.radians(a + (b - a) * k / steps) for k in range(steps + 1))]
    drum = turned_on(body, "y", (0, 0, -52), [(626, 280), (858, 282)], 26, 40)
    visor = slab(DARK, "y", ring(287, -66, 66, 18), 664, 836, 6, 1).moved(0, 0, -52)
    behind = [((x, z), (x, z)) for x, z in ring(1, 90, 270, 20)]                                   # half a round
    dome = around(body, "y", [*behind, ((-1, 0), (0, 1)), ((1, 0), (0, 1))],
                  rounded([(634, 280), (862, 285), (980, 262), (1076, 190), (1149, 70), (1149, 0.1)], 90, 4, ends=True), grow=True).moved(0, 0, -52)
    arch = lambda look, r, low, out: slab(flat(look), "z", [(-r, low), (r, low), *((r * math.cos(t), 885 + r * math.sin(t))
                                          for t in (math.pi * k / 16 for k in range(17)))], -60, -52 + out)
    eye = turned_on(flat(second), "z", MIDDLE, [(-6, 54), (4, 54)], 0, 24).turned("y", -21).moved(103, 748, 214)
    return [drum, visor, *both(eye), opening((0, 858, 86), 112), dome, arch(DARK, 196, 866, 2), arch(second, 166, 884, 5)]


def walker_waist(body, second):
    neck = [(-104, -210), (104, -210), (166, -16), (0, 108), (-166, -16)]
    round_ = lambda look, *profile, r=16: turned_on(look, "y", (0, 0, -52), profile, r, 40)
    sign = lambda look, half, high, low, out: slab(look, "z", [(-half, high), (half, high), (0, low)], 120, out, 6, 10)
    return [slab(second, "y", neck, 480, 634, 16, 24), round_(second, (380, 280), (494, 288)), round_(DARK, (362, 284), (392, 291), r=4),
            round_(body, (206, 166), (370, 286)), sign(DARK, 74, 452, 296, 238), sign(flat(second), 42, 434, 340, 244)]


def walker(body, second, tool, right, left, letters=None, **behind):
    """letters: for the second of the two walkers, which has the same meshes (solid.part), and how far each lies behind them"""
    named = lambda name: {"only": (letters, behind[name])} if letters else {}
    mallet = [(-545, 746), (-355, 766), (-313, 382), (-502, 362)]
    return {"head": part(0x41A3398E, (0, 761, -32), walker_head(body, second), turn=HEAD_UP, **named("head")),
            "waist": part(0x8C04EA18, (0, 760, -32), walker_waist(body, second), turn=WAIST_DOWN, **named("waist")),
            **feet(right, left, second, body),
            "left hand": part(0x8994187A, (-472, 716, 0), [p.mirrored() for p in hand(body, (406, 540, -14))], turn=LEFT_HAND, **named("left_hand")),
            "right hand": part(0xB8F481DF, (475, 723, 0), hand(body, (396, 545, 5)), turn=RIGHT_HAND, **named("right_hand")),
            "hammer": part(0x32D88816, (-384, 576, 0), [block(tool, (-470, -386), (526, 618), (-216, 240), 14, "z"),
                                                        slab(tool, "z", mallet, 230, 427, 20, 26)], turn=BACKWARDS, **named("hammer"))}


def grey_walker():
    return walker(WALKER_GREY, BRIGHT_YELLOW, BRIGHT_YELLOW, 0x4C12F1DA, 0x9CE54F84)


def blue_walker():
    """Loaded, it keeps the name MECHWALKER_UP1 where the grey one has MECHWALKER1: the letters are those after the tenth"""
    return walker(SKY, BRIGHT_RED, SKY, 0x315CAB2E, 0xAE298291, letters="_UP1", head=1322, waist=1890, left_hand=3266, hammer=3770, right_hand=4058)


# ---------------------------------------------------------------- the big boss
def rivet(axis, x, y, z, way=1):
    ends = lambda a, b: [(way * a, 22), (way * b, 22)]
    return [turned_on(flat(DARK), axis, (x, y, z), ends(-6, 3), 0, 16),
            turned_on(flat(BRASS), axis, (x, y, z), [(way * -6, 13), (way * 7, 13)], 0, 12)]


def boss_head():
    sides = lambda by=0: [(230 + by / 2, 664 - by), (353 + by, 786), (353 + by, 1080), (230 + by / 2, 1187 + by), (-230 - by / 2, 1187 + by), (-353 - by, 1080), (-353 - by, 786),
                          (-230 - by / 2, 664 - by)]
    out = [slab(BOSS_METAL, "z", sides(), -238, -62, 22, 30), slab(DARK, "z", sides(-4), -74, -40, 4, 26), slab(BRIGHT_YELLOW, "z", sides(), -52, 80, 16, 30),
           slab(DARK, "x", [(40, 770), (222, 780), (72, 1090), (40, 1090)], -222, 222, 6),                                          # its face
           block(BOSS_METAL, (-230, 230), (668, 794), (0, 233), 26, "x"), block(BOSS_METAL, (-230, 230), (1084, 1190), (-40, 228), 14, "x"),  # chin, brow
           block(BRIGHT_YELLOW, (-138, 138), (1080, 1195), (-196, 233), 12, "x"), block(BRIGHT_YELLOW, (-126, 126), (660, 1150), (-245, -190), 12)]
    lean = math.degrees(math.atan2(150, 310))
    middle = (0, 935, 150)                                      # of the face, which leans back
    eye = [slab(flat(BRIGHT_RED), "z", [(26, -88), (110, -88), (110, 128), (26, 58)], 0, 6), turned_on(flat(BRIGHT_YELLOW), "z", (70, -24, 0), [(0, 20), (10, 20)], 0, 16)]
    out += both(*(p.turned("x", lean).moved(*middle) for p in eye))
    out += both(*(turned_on(flat(DARK), "z", (292, y, 80), [(-6, 50), (3, 50)]) for y in (860, 1000)))
    out += both(*rivet("z", 186, 1138, 228), *rivet("x", 353, 1030, 16), *rivet("x", 353, 934, 16), *rivet("x", 353, 838, 16), *rivet("y", 186, 1190, 170))
    ball = [(1420 + 96 * math.sin(t), 96 * math.cos(t)) for t in (math.pi * k / 12 for k in range(-5, 6))]
    return out + [rod(BOSS_METAL, (-4, 1180, -6), (-4, 1340, -6), 42, 6, 18), turned_on(BOSS_METAL, "y", (0, 0, -10), ball, 20, 24)]


def boss_waist():
    box = lambda look, half, low, high, r=12: block(look, (-half, half), (low, high), (-half, half), r)
    out = [box(BRIGHT_YELLOW, 134, 570, 757), box(BRIGHT_YELLOW, 304, 380, 456), box(DARK, 302, 440, 474, 4), box(BOSS_METAL, 308, 460, 585, 16),
           box(flat(BRIGHT_YELLOW), 196, 576, 590, 4)]
    for x in (-222, 222):
        for way in (1, -1):
            out += rivet("z", x, 526, 308 * way, way) + rivet("x", 308 * way, 526, x, way)
    return out


def big_boss():
    return {"head": part(0x05CAE8B5, (0, 884, -32), boss_head(), turn=HEAD_UP),
            "waist": part(0x458508EC, (0, 883, -32), boss_waist(), turn=WAIST_DOWN),
            **feet(0x894A0581, 0xE3AE7C3A, BOSS_METAL, BRIGHT_YELLOW, 1.2),
            "left hand": part(0xBED7952C, (-635, 872, 0), [p.mirrored() for p in hand(BOSS_METAL, (566, 692, -15), 1.2, 110, BRIGHT_YELLOW)], turn=LEFT_HAND),
            "right hand": part(0xF54B81FE, (717, 871, 0), hand(BOSS_METAL, (625, 696, 6), 1.2, 114, BRIGHT_YELLOW), turn=RIGHT_HAND)}


# ---------------------------------------------------------------- the machine with two arms, whose front looks back
def cabinet():
    """Its front as it is read: a screen between lamps; below it four buttons on the desk"""
    frame = lambda look, u, low, high, out: slab(flat(look), "z", rect(-u, u, low, high), 0, out)
    screen = [frame(ORANGE, 172, 288, 628, 3), frame(SOFT_BLACK, 162, 298, 618, 5), frame(ORANGE, 98, 412, 548, 7), frame(GREEN, 88, 422, 538, 9),
              frame(DARK, 77, 433, 527, 11)]
    lamps = [(-132 + 44 * k, v) for v in (586, 374) for k in range(7)] + [(u, v) for u in (-132, 132) for v in (533, 480, 427)]
    for k, (u, v) in enumerate(lamps):
        screen.append(slab(flat((BRIGHT_YELLOW, BRIGHT_RED, GREEN)[k % 3]), "z", rect(u - 16, u + 16, v - 18, v + 18), 0, 10, 4, 8))
    for k in range(9):                                          # what the screen shows
        u, v = -60 + 15 * k, 480 + 30 * math.sin(k * 2.4)
        screen.append(slab(flat((BRIGHT_YELLOW, BRIGHT_RED)[k % 2]), "z", rect(u - 5, u + 5, v - 5, v + 5), 8, 13))
    desk = [(-70, 262), (-90, 258), (-219, 197), (-96, 2), (-70, 2)]
    slope = math.degrees(math.atan2(61, 129))
    buttons = []
    for x, look in ((132, PALE), (44, GREEN), (-44, BRIGHT_RED), (-132, PALE)):
        for look_, r, up in ((BRIGHT_YELLOW if look is PALE else DARK, 34, 3), (look, 25, 7)):
            buttons.append(turned_on(flat(look_), "y", MIDDLE, [(-5, r), (up, r)], 0, 24).turned("x", slope).moved(x, 228, -154))
    trim = [slab(flat(ORANGE), "z", rect(-u, u, low, high), 0, 3) for u, low, high in ((168, 176, 186),)]
    trim += both(slab(flat(ORANGE), "z", rect(158, 168, 10, 180), 0, 3))
    lean = math.degrees(math.atan2(123, 195))
    trim = [p.turned("x", -lean).moved(0, 2, 96) for p in trim]
    shoulder = [(-67, 160), (0, 129), (50, 183), (14, 249), (-60, 234)]
    return {"cabinet": part(0x7FFEED59, MIDDLE, [block(SOFT_BLACK, (-191, 191), (-2, 641), (-82, 104), 14, "x"), slab(SOFT_BLACK, "x", desk, -190, 190, 12), *buttons,
                                                 *on_side("back", 82, screen), *on_side("back", 0, trim),
                                                 *both(slab(BRIGHT_RED, "x", shoulder, 186, 277, 14, 18))], turn=BACKWARDS)}


def arm(x, ball, cuff):
    """From the shoulder to the ball at its end, (y, z); cuff: where the white one begins and ends, of that way"""
    foot, end = (x, 192, 0), (x, *ball)
    on = lambda t: tuple(a + (b - a) * t for a, b in zip(foot, end))
    knob = [(38 * math.sin(t), 38 * math.cos(t)) for t in (math.pi * k / 10 for k in range(-4, 5))]
    return [rod(BRIGHT_RED, on(0.1), end, 25, 5), turned_on(ORANGE, "y", end, knob, 10, 18)], [rod(ENAMEL, on(cuff[0]), on(cuff[1]), 45, 16, 18)]


def two_arms():
    left, left_cuff = arm(-235, (473, -78), (0.44, 0.86))
    right, right_cuff = arm(235, (380, -230), (0.42, 0.84))
    tilted = ((0, 0.831, -0.556), (-1, 0, 0), (0, -0.556, -0.831))
    at = (0, 192, 0)
    return {"left arm": part(0x1FFE6F22, at, left, turn=BACKWARDS), "left cuff": part(0xCA4A6EB8, at, left_cuff, turn=BACKWARDS),
            "right arm": part(0x7BB6BCF3, at, right, turn=tilted), "right cuff": part(0x61705A9B, at, right_cuff, turn=((0, 1, 0), (-1, 0, 0), (0, 0, -1)))}


MODELS = {"grey walker": grey_walker, "blue walker": blue_walker, "big boss": big_boss, "machine": lambda: {**cabinet(), **two_arms()}}
