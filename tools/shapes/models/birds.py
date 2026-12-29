"""Birds, and the seal: a round body with a painted face, two wings and webbed feet.

Every part lies where the game's own model has it before it is animated; how each is turned there comes with it (`turn`, solid.part).
"""
from shapes.animal_parts import Barrel, FOOT, Upright, across, hoof, oval, part, smooth, tube
from shapes.palette import BEAK, BREAST, DARK, PENGUIN, PUFFIN, SEAL, SEAL_LINE, STRIPES, TEAM, WHITE
from shapes.solid import MIDDLE

STANDING = ((0, 1, 0), (0, 0, -1), (1, 0, 0))  # a mesh whose first axis is up as the bird stands
RIGHT_WING = ((-0.021, -0.845, -0.535), (-0.011, 0.535, -0.845), (-1, 0.011, 0.021))
LEFT_WING = ((0, -0.845, -0.535), (-0.025, 0.535, -0.845), (-1, -0.013, 0.021))


def webbed(mesh, look, size=1):
    """A foot: thin at the ankle, then flat and wide, pointed at the toe"""
    line = [(0, 44, -6, 12, 10), (0, 12, 14, 24, 17), (0, -9, 56, 50, 16), (0, 2, 116, 54, 24), (0, -4, 166, 14, 9)]
    return part(mesh, MIDDLE, [tube(look, [tuple(v * size for v in p) for p in line])], turn=FOOT)


# ---------------------------------------------------------------- penguins
def penguin_body(mesh, size=1, band=False):
    """band: the ribbon in its team's colour, which leaves less room for the face"""
    body = Upright(PENGUIN, 97, -17, 307)
    top = 212 if band else 240
    face = smooth([(-64, 168), (-60, top - 30), (-40, top - 6), (0, top), (40, top - 6), (60, top - 30), (64, 168)], steps=3)
    down = [(-64, 168), (64, 168), (64, 46), (46, 14), (-46, 14), (-64, 46)]      # its breast, under the face
    steps = [168, 112, 58, 14]
    breast = [body.painted(look, [(-64, high), (64, high), (64, low), (-64, low)] if low > 46 else [(-64, high), (64, high), (64, 46), (46, 14), (-46, 14), (-64, 46)])
              for look, high, low in zip(BREAST, steps, steps[1:])]
    pieces = [body.body(), body.painted(WHITE, face), *breast, body.lines(DARK, [(-64, 168), (0, 168), (64, 168)], width=6),
              body.lines(DARK, [*face, *down[2:], face[0]], width=8), *body.eyes(27, 188 if band else 202, 14, 18 if band else 27),
              tube(BEAK, [(0, 206, 92, 4, 6), (0, 172, 98, 14, 16), (0, 138, 108, 20, 24), (0, 98, 136, 5, 8)])]
    if band:
        pieces += [body.band(DARK, 206, 258, axis="y"), body.band(TEAM, 214, 250, 2, axis="y")]
    return part(mesh, MIDDLE, [p.each(lambda c: tuple(v * size for v in c), lambda n: n) for p in pieces], turn=STANDING)


def penguin_wing(mesh, side, size=1):
    line = [(126, 256, -1, 9, 8), (133, 212, -15, 47, 27), (130, 164, -10, 28, 17), (127, 122, -6, 6, 5)]
    line = [tuple(v * size for v in (side * x, *more)) for x, *more in line]
    return part(mesh, (side * 128 * size, 264 * size, 0), [tube(PENGUIN, line, side=(0, 0, 1))], turn=RIGHT_WING if side > 0 else LEFT_WING)


def penguin():
    return {"body": penguin_body(0xE2F239FC), "right wing": penguin_wing(0x93088BFF, 1), "left wing": penguin_wing(0x48D0D82F, -1),
            "right foot": webbed(0x85161EB5, BEAK), "left foot": webbed(0x5A485D2F, BEAK)}


def team_penguin():
    size = 0.942                               # it is the same, a little smaller
    return {"body": penguin_body(0xFAF9CF6B, size, band=True), "right wing": penguin_wing(0x04D4EF83, 1, size), "left wing": penguin_wing(0xF0701850, -1, size),
            "right foot": webbed(0xF218D203, BEAK, size), "left foot": webbed(0x90F03EDF, BEAK, size)}


# ---------------------------------------------------------------- puffin
def puffin_wing(mesh, side):
    line = [(side * x, y, z, a, b) for x, y, z, a, b in ((34, 69, -3, 3, 3), (36, 56, -16, 14, 7), (35, 40, -21, 9, 5), (34, 28, -26, 2, 2))]
    turn = ((0, -0.845, -0.535), (0.025, -0.535, 0.845), (1, 0.013, -0.021))
    return part(mesh, (side * 34, 71, 0), [tube(PUFFIN, line, side=(0, 0, 1))], turn=turn)


def puffin():
    body = Upright(PUFFIN, 26, 0, 83)
    front = [(0, 66), (12, 64), (19, 54), (20, 38), (17, 22), (9, 13), (0, 11)]
    belly = smooth(front + across(front)[-2:0:-1], True, 3)
    beak = [(33, 52, 5.5, 12), (42, 51, 5, 11), (50, 47, 4, 8), (57, 41, 2, 4)]    # z, y, half its width, half its height
    stripes = [tube(look, [(0, y, z, a, b), (0, (y + v) / 2, (z + w) / 2, (a + c) / 2, (b + d) / 2), (0, v, w, c, d)])
               for look, (z, y, a, b), (w, v, c, d) in zip(STRIPES, [(22, 51, 5.5, 12), *beak], beak)]
    tail = tube(PUFFIN, [(0, 9, -18, 15, 5), (0, 5, -34, 12, 4), (0, 4, -46, 3, 2)])
    return {"body": part(0xA1BD4080, (0, 0, 0), [body.body(), *body.edged(WHITE, belly, 2), *body.eyes(8.5, 52, 3.6, 7), *stripes, tail], turn=STANDING),
            "left wing": puffin_wing(0xD9CD5A5B, -1), "right wing": puffin_wing(0xAABB11AB, 1),
            "left foot": webbed(0x7D760831, PUFFIN, 0.28), "right foot": webbed(0x54C832CA, PUFFIN, 0.28)}


# ---------------------------------------------------------------- seal
def seal():
    """Its only pose in the game has its face at the bottom: ours lies the right way up"""
    body = Barrel(SEAL, 35, -34, 37, 3, 125)
    lip = [(0, 31), (6, 24), (14, 24), (20, 29)]
    face = [*body.eyes(20, 66, 6, 10), *body.nose(42, 9, 7), body.lines(SEAL_LINE, [(0, 37), (0, 31)], lip, across(lip), width=2.4)]
    flippers = {name + " flipper": hoof(mesh, SEAL, (-w, w), (-8, 16), (-2, 38), narrow=0.6)
                for name, mesh, w in (("left hind", 0xC4B61843, 14), ("right hind", 0xD6C0B2DF, 14), ("right front", 0x52E8CCB1, 16), ("left front", 0x94C4875F, 16))}
    return {"body": part(0x9E274346, MIDDLE, [body.body(), *face], turn=FOOT), **flippers}


MODELS = {"penguin": penguin, "team penguin": team_penguin, "puffin": puffin, "seal": seal}
