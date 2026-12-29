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
ENAMEL = paint(242, 240, 232, 0.72)    # white paint
BRIGHT_YELLOW = paint(234, 218, 32)
BRIGHT_RED = paint(222, 28, 20)
BUS_RED = paint(214, 58, 18)
GLASS = paint(76, 158, 212, 0.72)     # a windscreen
BRASS = paint(214, 196, 100, 0.72)    # window frames

# ---- animals
WHITE = paint(250, 250, 246, 0.9)
JAW = paint(214, 214, 210, 0.74)          # the pale jaw of those that smile
LIP = paint(160, 160, 158, 0.74)          # the shade on it
DOG = paint(238, 230, 36, 0.62)
DOG_LINE = paint(120, 84, 16)
CAT = paint(224, 112, 26, 0.62)
CAT_LINE = paint(118, 52, 12)
CREAM = paint(238, 226, 190, 0.66)        # the cat's one white paw
BLACK_FUR = paint(40, 39, 42, 0.62)
PIG = paint(232, 116, 118, 0.66)
PIG_LINE = paint(158, 66, 70)
SHEEP = paint(236, 234, 204, 0.68)
SHEEP_LINE = paint(150, 148, 126)
LION = paint(202, 146, 26, 0.62)
LION_FOOT = paint(236, 232, 26, 0.62)
LION_LINE = paint(116, 66, 16)
MANE_DARK = paint(40, 32, 26, 0.62)
MANE_BROWN = paint(128, 78, 24, 0.64)
MANE_GOLD = paint(196, 176, 34, 0.68)
HORN = paint(62, 62, 56, 0.6)
BULL = paint(102, 124, 158, 0.64)
HORSE = paint(208, 208, 204, 0.66)
HORSE_LINE = paint(92, 92, 92)
WOLF = paint(118, 100, 84, 0.64)
WOLF_MASK = paint(80, 54, 40)
WOLF_EAR = paint(104, 64, 42, 0.64)
WOLF_LINE = paint(50, 34, 24)
WOLF_EYE = paint(226, 178, 24, 0.9)
CAMEL = paint(196, 130, 86, 0.64)
CAMEL_DARK = paint(100, 68, 48, 0.64)
CAMEL_LINE = paint(128, 82, 52)
BAG = paint(176, 120, 78, 0.66)
STRAP = paint(62, 46, 36)
LIZARD = paint(120, 190, 28, 0.62)
LIZARD_FOOT = paint(38, 124, 18, 0.62)
LIZARD_LINE = paint(16, 58, 14)
LIZARD_BAND = paint(66, 116, 20)
WOOD = paint(96, 72, 44, 0.62)
HOOP = paint(196, 178, 60, 0.7)
RED = paint(206, 22, 22, 0.8)
ELEPHANT = paint(158, 158, 158, 0.64)
IVORY = paint(234, 224, 210, 0.74)
WHITE_BEAR = paint(226, 216, 222, 0.68)
WHITE_BEAR_BELLY = paint(132, 120, 110)
GRIZZLY = paint(150, 110, 24, 0.62)
GRIZZLY_BELLY = paint(188, 170, 122)
MONKEY = paint(152, 88, 26, 0.62)
MONKEY_FACE = paint(226, 226, 222)
MONKEY_MUZZLE = paint(160, 112, 74)
MONKEY_BELLY = paint(206, 204, 34)
MONKEY_SEAT = paint(30, 140, 204)
HOOF = paint(44, 43, 46, 0.62)
HOOF_LIGHT = paint(222, 220, 214, 0.8)

# ---- the scenery
INK = paint(20, 20, 22, 1, ink=False)     # a line drawn on something
SAND = paint(226, 210, 132)               # the Egyptian stones
SAND_SHADE = paint(142, 122, 68)
SAND_WORN = paint(166, 146, 86)          # what is cut in them, worn away
SAND_LIGHT = paint(238, 230, 188)
MARBLE = paint(214, 220, 222, 0.68)
MARBLE_SHADE = paint(134, 156, 156, 0.7)
SLATE = paint(112, 118, 126)              # dark stone, and its two other tones
SLATE_WARM = paint(100, 96, 110)
SLATE_DARK = paint(58, 64, 72)
WOOD_PALE = paint(162, 156, 114)
JADE = paint(78, 116, 80)                 # what is Japanese
JADE_DARK = paint(52, 82, 58)
JADE_NIGHT = paint(20, 32, 24, 0.9)
JADE_PALE = paint(146, 164, 132)
STONE_WHITE = paint(224, 220, 190, 0.74)
ROOF_GREEN = paint(52, 106, 66)
LACQUER = paint(188, 12, 10)
LACQUER_DARK = paint(124, 4, 4)
CLAY = paint(244, 116, 54)                # the pots
CLAY_INSIDE = paint(150, 62, 28)
TOTEM = paint(194, 182, 118)
TOTEM_DARK = paint(66, 58, 32)
TOTEM_STONE = paint(108, 110, 104)
OCHRE = paint(178, 166, 60)
GLASS_DULL = paint(122, 128, 126, 0.8)
AMBER = paint(244, 176, 20)
CONCRETE = paint(140, 140, 142)
SLATE_JADE = paint(78, 112, 108)          # the pagoda's roofs

# ---- furniture and small things
POST_WHITE = paint(214, 214, 208, 0.66)
PAPER = paint(236, 238, 240, 0.7)
GREY = paint(100, 100, 102)
COAL = paint(38, 38, 40, 0.75)
IRON_SHEET = paint(62, 62, 66)            # the cage's sides
BLACK = paint(14, 14, 16, 1)
SIGN_RED = paint(206, 26, 20)
SIGN_BLUE = paint(16, 20, 190)
GOLD = paint(224, 168, 34)
LIGHTNING = paint(236, 214, 16, 0.8)
MACHINE_BLUE = paint(114, 134, 186)
GLASS_BLUE = paint(178, 204, 220, 0.74)
BIN_BLUE = paint(92, 130, 160)
NIGHT_BLUE = paint(8, 44, 84)
TIMBER = paint(184, 112, 72)              # benches
TIMBER_DARK = paint(108, 56, 50)
TIMBER_PALE = paint(222, 190, 122)
POST_BROWN = paint(122, 62, 28)
PLANK = paint(146, 66, 10)                # the trough
PLANK_DARK = paint(40, 18, 4)
PLANK_LIGHT = paint(178, 90, 24)
CARROTS = paint(240, 122, 20)
LEAF = paint(66, 142, 32)
BONE = paint(198, 182, 156)               # the evil signpost
SKULL = paint(160, 148, 128)
SKULL_SHADE = paint(104, 92, 78)
CLAMP = paint(244, 236, 16)
FISH = paint(0, 128, 180)
BOOT_BLUE = paint(48, 40, 214)
SLATE_NIGHT = paint(72, 72, 84, 0.5)      # the magnetic boots

# ---- whose it is
TEAM = paint(28, 108, 200, 0.62)._replace(team=True)  # what is of a team's colour: blue where there is no team
TEAM_DARK = TEAM._replace(rgb=(18, 69, 128), team=2)  # the darker one of the two
