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
STEALTH = paint(70, 70, 65, paint=1)       # the hull of the stealth tanks
YELLOW = paint(232, 176, 30)
BLUE = paint(66, 128, 214)
DARK_BLUE = paint(24, 48, 86)
STEEL = paint(140, 146, 156)
IRON = paint(74, 78, 88)
RUBBER = paint(52, 53, 60)       # what tracks are made of
TYRE = paint(98, 103, 116)
LAMP = paint(244, 240, 222, 0.92)
PALE = paint(218, 216, 206, 0.72)
DARK = paint(26, 27, 31, 0.9)    # openings
TAIL_LAMP = paint(204, 62, 44, 0.8)
WHITE = paint(242, 240, 232, 0.72)
BRIGHT_YELLOW = paint(234, 218, 32)
RED = paint(222, 28, 20)
BUS_RED = paint(214, 58, 18)
GLASS = paint(76, 158, 212, 0.72)     # a windscreen
BRASS = paint(214, 196, 100, 0.72)    # window frames
