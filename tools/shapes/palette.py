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

# The scenery
INK = paint(20, 20, 22, 1, ink=False)     # a line drawn on something
SAND = paint(226, 210, 132)               # the Egyptian stones
SAND_SHADE = paint(142, 122, 68)
MARBLE = paint(214, 220, 222, 0.68)
MARBLE_SHADE = paint(134, 156, 156, 0.7)
SLATE = paint(112, 118, 126)              # dark stone, and its two other tones
SLATE_WARM = paint(100, 96, 110)
SLATE_DARK = paint(58, 64, 72)
WOOD = paint(162, 156, 114)
JADE = paint(78, 116, 80)                 # what is Japanese
JADE_DARK = paint(52, 82, 58)
JADE_NIGHT = paint(20, 32, 24, 0.9)
JADE_PALE = paint(146, 164, 132)
IVORY = paint(224, 220, 190, 0.74)
ROOF_GREEN = paint(52, 106, 66)
LACQUER = paint(188, 12, 10)
LACQUER_DARK = paint(124, 4, 4)
CLAY = paint(244, 116, 54)                # the pots
CLAY_INSIDE = paint(150, 62, 28)
TOTEM = paint(194, 182, 118)
TOTEM_DARK = paint(66, 58, 32)
TOTEM_STONE = paint(108, 110, 104)
OCHRE = paint(178, 166, 60)
GLASS = paint(122, 128, 126, 0.8)
AMBER = paint(244, 176, 20)
CONCRETE = paint(140, 140, 142)
SLATE_JADE = paint(78, 112, 108)          # the pagoda's roofs
TEAM = paint(0, 112, 232)                 # whose it is
