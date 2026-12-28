"""The colours of the port's own models. They are ours: nothing here is read from the disc's pictures."""
from shapes.solid import Look

LOW = 0.6  # what is left of a colour on the side away from the sun


def paint(r, g, b, low=LOW, ink=True, paint=0):
    return Look((r, g, b), low, ink, paint)


def flat(look):
    """The same colour with no line around it, for what lies on something"""
    return look._replace(ink=False)


HULL = paint(170, 174, 38, paint=1)       # the vehicles' olive
PANEL = paint(86, 98, 46, paint=3)        # their second colour
STEEL = paint(140, 146, 156)
IRON = paint(74, 78, 88)
RUBBER = paint(52, 53, 60)       # what tracks are made of
TYRE = paint(98, 103, 116)
LAMP = paint(244, 240, 222, 0.92)
PALE = paint(218, 216, 206, 0.72)
DARK = paint(26, 27, 31, 0.9)    # openings
TAIL_LAMP = paint(204, 62, 44, 0.8)

# what grows, and what lies on it
LEAVES = paint(56, 178, 66, 0.66)         # the park's trees and those with fruit
LEAVES_PALE = paint(124, 218, 106, 0.72)  # the light top of the park's trees
FIR = paint(32, 130, 26, 0.62)
SNOW = paint(244, 246, 250, 0.68)
CACTUS = paint(34, 190, 44, 0.62)
PALM_EDGE = paint(38, 122, 24, 0.62)
PALM_LEAF = paint(140, 204, 24, 0.68)
WILLOW = paint(72, 160, 94, 0.62)
WILLOW_DEEP = paint(38, 98, 60, 0.62)
BLOSSOM = paint(170, 34, 70, 0.66)
BLOSSOM_DEEP = paint(84, 18, 38, 0.7)
WOOD = paint(168, 98, 38, 0.55)
PALM_WOOD = paint(166, 112, 46, 0.55)
LOG = paint(96, 62, 30, 0.58)
CUT_WOOD = paint(126, 86, 42, 0.8)        # where a trunk is cut through
CHARRED = paint(58, 46, 38, 0.6)
APPLE = paint(214, 54, 32, 0.6)
LEMON = paint(248, 214, 20, 0.68)
PETAL = paint(84, 158, 240, 0.7)
FLOWER_HEART = paint(250, 176, 24, 0.8)
