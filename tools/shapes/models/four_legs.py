"""The animals on four legs. A body with its head is one part, the tail another, and each foot its own: the game moves them.

Bodies and tails lie as the animal stands, feet around the joint they turn about.
"""
from shapes.animal_parts import Barrel, across, hoof, oval, paw, tube
from shapes.palette import (BLACK_FUR, CAT, CAT_LINE, COLLAR, CREAM, DARK, DOG, DOG_LINE, JAW, LIP, PIG, WHITE, flat)
from shapes.solid import both, part, slab

# How the axes of a mesh lie as the animal stands (solid.part), where they do not lie straight
UPRIGHT = ((0, 0, 1), (0, 1, 0), (1, 0, 0))
DOG_BODY = ((0.001, 0.025, 1), (0.147, 0.989, -0.024), (0.989, -0.147, 0.003))
DOG_TAIL = ((0, 0.893, -0.45), (0, 0.45, 0.893), (-1, 0, 0))
CAT_TAIL = ((0, 0.707, -0.707), (0, 0.707, 0.707), (-1, 0, 0))
PIG_BODY = ((0, 0.074, 0.997), (0.122, 0.99, -0.073), (0.992, -0.122, 0.009))


def feet(make, look, *places, **more):
    """places: for each foot its name, its mesh, and from where to where it goes in x, y and z"""
    return {name + " foot": make(mesh, look, x, y, z, **more) for name, mesh, x, y, z in places}


# ---------------------------------------------------------------- dogs
def dog_tail(mesh):
    return part(mesh, (0, 320, -135), [tube(BLACK_FUR, [(3, 294, -106, 14, 14), (3, 340, -150, 37, 23), (6, 408, -174, 34, 20), (13, 488, -164, 5, 5)])], turn=DOG_TAIL)


def dog_ears():
    """Out to the side, then hanging down"""
    return both(tube(BLACK_FUR, [(48, 350, 134, 42, 13), (100, 376, 134, 40, 12), (137, 384, 134, 30, 11), (160, 326, 134, 7, 7)], side=(0, 0, 1)))


def dog_face(body):
    whiskers = [(-32, 45), (-22, 49), (-12, 45)]
    return [*body.jaw(JAW, LIP), *body.eyes(19, 66), *body.nose(42), body.lines(DOG_LINE, whiskers, across(whiskers), width=1.6)]


def team_dog():
    body = Barrel(DOG, 122, 127, 374, -157, 264)
    collar = [body.band(DARK, -48, 30), body.band(COLLAR, -38, 20, layer=2)]
    return {"body": part(0xBF4EE7B2, (0, 220, -224), [body.body(), *collar, *dog_face(body), *dog_ears()], turn=DOG_BODY)}


def dog():
    body = Barrel(DOG, 122, 127, 374, -157, 264)
    return {"body": part(0x34E8D69A, (0, 220, -224), [body.body(), *dog_face(body), *dog_ears()], turn=DOG_BODY), "tail": dog_tail(0x63EAC31C),
            **feet(paw, DOG, ("right front", 0x638B76D5, (-67, 34), (-27, 56), (-29, 112)), ("left front", 0x21EEC9DE, (-39, 63), (-27, 55), (-28, 110)),
                   ("left hind", 0xF01385D4, (-45, 58), (-25, 60), (22, 163)), ("right hind", 0x128B21FF, (-55, 45), (-24, 59), (23, 163)), toes=DOG_LINE)}


# ---------------------------------------------------------------- the cat
def cat():
    body = Barrel(CAT, 97, 81, 271, -164, 165)
    patch = oval(24, 65, 15, 21)
    dots = [oval(x, y, 1.3, 1.6, 8) for x, y in ((12, 34), (20, 35), (16, 28))]
    face = [body.painted(WHITE, patch, across(patch), layer=2), *body.eyes(24, 65), *body.nose(47, 12, 8), *body.jaw(JAW, LIP),
            body.lines(CAT_LINE, [(0, 38), (0, 30), (0, 21)], width=1.6), body.painted(CAT_LINE, *dots, *map(across, dots), layer=2)]
    ears = both(tube(CAT, [(48, 236, 92, 34, 20), (62, 262, 98, 21, 14), (72, 296, 104, 5, 5)]))
    tail = tube(CAT, [(8, 222, -124, 23, 18), (-6, 286, -138, 21, 17), (18, 326, -160, 17, 12), (26, 356, -180, 5, 5)])
    paws = feet(paw, CAT, ("right front", 0x20743B5C, (-22, 56), (-8, 57), (-5, 100)), ("left hind", 0xBB883F67, (-81, -2), (-10, 56), (-2, 107)),
                ("right hind", 0x9468D0A9, (1, 79), (-16, 52), (0, 105)), toes=CAT_LINE)
    white_paw = feet(paw, CREAM, ("left front", 0x36008BD0, (-64, 14), (-8, 57), (-6, 101)), toes=CAT)
    return {"body": part(0xA83691C0, (0, 170, -163), [body.body(), *face, *ears], turn=UPRIGHT),
            "tail": part(0x921FDED8, (0, 229, -148), [tail], turn=CAT_TAIL), **paws, **white_paw}


# ---------------------------------------------------------------- pigs
def pig():
    body = Barrel(PIG, 131, 112, 371, -225, 222)
    snout = [slab(PIG, "z", [(-34, 136), (34, 136), (66, 182), (56, 244), (0, 268), (-56, 244), (-66, 182)], 180, 274, 14, 26)]
    snout += both(slab(flat(DARK), "z", oval(28, 200, 15, 22), 270, 275))
    ears = both(tube(PIG, [(66, 332, 128, 42, 22), (84, 366, 136, 27, 16), (100, 412, 146, 6, 6)]))
    tail = tube(PIG, [(0, 344, -170, 17, 17), (8, 358, -206, 15, 14), (14, 384, -214, 12, 11), (4, 402, -198, 9, 9), (-16, 408, -214, 5, 5)])
    trotters = feet(hoof, PIG, ("right front", 0x22098AAD, (-38, 37), (-29, 33), (10, 115)), ("left front", 0xF96AE71B, (-40, 33), (-29, 33), (11, 115)),
                    ("left hind", 0xFD32B942, (-40, 35), (-30, 32), (27, 130)), ("right hind", 0x2F5309FA, (-41, 34), (-30, 32), (22, 125)))
    return {"body": part(0xD6C02C52, (0, 222, -263), [body.body(), *body.jaw(JAW, LIP), *body.eyes(22, 64), *snout, *ears, tail], turn=PIG_BODY), **trotters}


MODELS = {"dog": dog, "team dog": team_dog, "cat": cat, "pig": pig}
