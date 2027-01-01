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
NIGHT = paint(40, 40, 62, paint=1)         # the hull of the second stealth bomber,
METAL = paint(74, 98, 116, paint=3)       # its bands and the light on it,
DIM_METAL = paint(54, 66, 90, paint=1)
BRIGHT_METAL = paint(136, 180, 188)        # and where that is brightest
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
WALKER_GREY = paint(156, 156, 150)
SKY = paint(130, 178, 204)
BOSS_METAL = paint(112, 112, 124)
ORANGE = paint(226, 158, 22)
GREEN = paint(22, 142, 42)
SOFT_BLACK = paint(40, 40, 46, 0.7)   # a black thing, where DARK is a hole in one
SHOT_PAINT = paint(84, 22, 132)._replace(team=True)   # missiles and bombs: the colour of who fires them (scene_shots.cpp)
SHOT_METAL = paint(196, 198, 204, 0.5)
GREY_FIN = paint(112, 114, 122)
BLAZE = paint(236, 150, 24, 0.9)          # around the fire at a missile's back
LEAD = paint(152, 152, 154)           # bare metal on what flies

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
PENGUIN = paint(10, 58, 84, 0.62)
BEAK = paint(238, 178, 20, 0.66)
BREAST = paint(250, 214, 16), paint(246, 136, 12), paint(232, 52, 14)  # the penguin's, from the top down
PUFFIN = paint(62, 61, 66, 0.62)
STRIPES = paint(48, 176, 84, 0.7), paint(40, 132, 206, 0.7), paint(244, 214, 40, 0.7), paint(236, 124, 28, 0.7)  # its beak's, from the head out
SEAL = paint(146, 168, 184, 0.64)
SEAL_LINE = paint(70, 84, 96)

# ---- characters
HOOD = paint(30, 116, 226, 0.62)._replace(team=True)  # the baddie's, in its team's colour
COAT = paint(74, 74, 78, 0.62)
BOOT = paint(66, 66, 72, 0.62)
SHEET_WHITE = paint(206, 226, 234, 0.68)
GLOVE = paint(240, 240, 238, 0.68)
BUCKLE = paint(238, 200, 22, 0.66)         # the characters' brass
HOOLEY = paint(86, 34, 196, 0.62)
HOOLEY_FOOT = paint(214, 70, 200, 0.62)
GENERAL = paint(62, 62, 66, 0.62)
HELMET = paint(24, 24, 27)
MECH = paint(166, 176, 34, 0.62)
MECH_LOW = paint(104, 110, 30, 0.62)
MECH_GLASS = paint(80, 104, 64)

# ---- the scenery
LINE = paint(20, 20, 22, 1, ink=False)     # a line drawn on something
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
PAPER_WHITE = paint(236, 238, 240, 0.7)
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
TROUGH_PLANK = paint(146, 66, 10)                # the trough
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

# what grows, and what lies on it
LEAVES = paint(56, 178, 66, 0.66)         # the park's trees and those with fruit
LEAVES_PALE = paint(124, 218, 106, 0.72)  # the light top of the park's trees
FIR = paint(32, 130, 26, 0.62)
SNOW = paint(244, 246, 250, 0.68)
CACTUS = paint(34, 190, 44, 0.62)
PALM_EDGE = paint(38, 122, 24, 0.62)
PALM_LEAF = paint(140, 204, 24, 0.68)
WILLOW = paint(72, 160, 94, 0.62)
WILLOW_DEEP = paint(20, 50, 32, 0.7)
BLOSSOM = paint(170, 34, 70, 0.66)
BLOSSOM_DEEP = paint(34, 14, 20, 0.8)
TRUNK = paint(168, 98, 38, 0.55)
PALM_WOOD = paint(166, 112, 46, 0.55)
LOG = paint(96, 62, 30, 0.58)
CUT_WOOD = paint(126, 86, 42, 0.8)        # where a trunk is cut through
CHARRED = paint(58, 46, 38, 0.6)
APPLE = paint(214, 54, 32, 0.6)
LEMON = paint(248, 214, 20, 0.68)
PETAL = paint(84, 158, 240, 0.7)
FLOWER_HEART = paint(250, 176, 24, 0.8)

# rocks, snow and what grows on the moon
ROCK = paint(158, 96, 28, 0.55)
GREY_ROCK = paint(128, 134, 142, 0.66)
INK = paint(14, 16, 14, 0.95)          # the lines that the disc's drawings have
EYE = paint(16, 16, 20, 0.9)
EYE_GLINT = paint(206, 206, 222, 0.95)
CARROT = paint(252, 102, 14, 0.6)
SOIL = paint(212, 198, 100, 0.66)
SPADE = paint(196, 196, 202, 0.7)
SPADE_WOOD = paint(112, 72, 44, 0.62)
SPADE_GRIP = paint(138, 110, 60, 0.7)
FUNGI = {"blue": (paint(40, 104, 196, 0.55), paint(128, 162, 226, 0.8), paint(6, 8, 40, 0.9)),  # each: the skin, the rim of its holes, the holes
         "yellow": (paint(150, 146, 14, 0.55), paint(216, 208, 40, 0.8), paint(24, 24, 6, 0.9)),
         "red": (paint(186, 14, 12, 0.5), paint(240, 40, 34, 0.8), paint(24, 2, 2, 0.9)),
         "green": (paint(14, 136, 66, 0.55), paint(44, 206, 112, 0.8), paint(4, 28, 14, 0.9))}

# buildings
WINDOW_GLASS = paint(22, 24, 32, 0.9)
HOLE = paint(14, 14, 18, 0.9)
GLINT = paint(112, 122, 146, 0.9)
GREEN_WALL = paint(76, 128, 104, 0.62)
PINK_STONE = paint(214, 166, 158, 0.66)
BLUE_ROOF = paint(122, 140, 186, 0.66)
PALE_ROOF = paint(158, 172, 206, 0.66)
GREEN_ROOF = paint(48, 82, 70, 0.62)
BLUE_TRIM = paint(148, 164, 196, 0.66)
GREY_WALL = paint(104, 104, 106, 0.6)
GREY_ROOF = paint(104, 104, 104, 0.62)
MINT_STONE = paint(166, 190, 176, 0.66)
STRAW_ROOF = paint(212, 212, 172, 0.66)
STRAW_TRIM = paint(170, 170, 128, 0.66)
BLUE_WALL = paint(86, 116, 160, 0.62)
TAN_ROOF = paint(226, 198, 118, 0.68)
GOLD_TRIM = paint(204, 172, 84, 0.66)
PALE_STONE = paint(200, 194, 184, 0.68)
GREY_DOOR = paint(196, 196, 196, 0.7)
RED_WALL = paint(230, 54, 26, 0.6)
YELLOW_ROOF = paint(230, 230, 56, 0.68)
YELLOW_TRIM = paint(228, 222, 44, 0.66)
SEA_WALL = paint(2, 92, 122, 0.6)
OCHRE_ROOF = paint(172, 144, 22, 0.62)
CREAM_STONE = paint(206, 196, 148, 0.68)
FARM_ROOF = paint(230, 162, 16, 0.64)
FARM_WALL = paint(226, 204, 142, 0.66)
FARM_STONE = paint(150, 162, 172, 0.64)
FARM_GLASS = paint(20, 46, 34, 0.85)
PLANK = paint(196, 166, 114, 0.64)
DOG_ROOF = paint(196, 130, 12, 0.62)
DOG_ROOF_DARK = paint(96, 56, 8, 0.7)
PAPER = paint(240, 240, 240, 0.8)
CAP = paint(196, 164, 26, 0.62)
FARM_TOP = paint(214, 146, 12, 0.64)
FARM_RIB = paint(168, 104, 8, 0.7)
FARM_PANE = paint(74, 34, 12, 0.8)
MILL_WALL = paint(206, 202, 172, 0.64)
MILL_CREAM = paint(186, 186, 166, 0.68)
MILL_GREEN = paint(70, 116, 100, 0.7)
MILL_LIGHT = paint(236, 236, 230, 0.7)
MILL_YELLOW = paint(208, 202, 22, 0.7)
MILL_BROWN = paint(168, 100, 22, 0.7)
TENT_BLUE = paint(8, 108, 224, 0.62)
TENT_DARK = paint(4, 50, 108, 0.7)
TENT_RED = paint(206, 8, 8, 0.66)
TENT_TRIM = paint(122, 4, 10, 0.7)
YELLOW_SIGN = paint(224, 216, 16, 0.64)
HANGAR_FLOOR = paint(70, 72, 80, 0.8)
TIN = paint(166, 164, 168, 0.62)
TIN_DARK = paint(104, 102, 108, 0.7)
TIN_LIGHT = paint(230, 230, 230, 0.62)
MECH_YELLOW = paint(210, 204, 14, 0.6)
MECH_DOOR = paint(108, 106, 128, 0.64)

# the last ones: the biplane's crew, glass towers, machines, the house of cake
JACKET = paint(28, 92, 32)                # the crew of the biplane
JACKET_DARK = paint(12, 44, 18)
SCARF = paint(226, 206, 20, 0.66)
SCARF_EDGE = paint(142, 66, 14)
HAT_BLACK = paint(24, 24, 28, 0.8)
HAT_SHEEN = paint(66, 68, 80, 0.8)
TOWER_GLASS = paint(44, 60, 92, 0.66)     # the towers' panes, their rims and the light on them
TOWER_RIM = paint(84, 92, 168, 0.66)
TOWER_LIGHT = paint(196, 196, 214, 0.7)
TOWER_YELLOW = paint(226, 208, 18, 0.64)
TOWER_OCHRE = paint(150, 104, 10, 0.66)
TOWER_PALE = paint(246, 236, 130, 0.7)
TOWER_GREY = paint(176, 176, 194, 0.64)
TOWER_WHITE = paint(232, 232, 240, 0.7)
SKY_DARK = paint(70, 84, 142, 0.8)        # their skylights
SKY_MIDDLE = paint(112, 118, 186, 0.8)
SKY_LIGHT = paint(182, 182, 214, 0.8)
MACHINE_GREEN = paint(92, 172, 136)       # the machines
MACHINE_GREEN_DARK = paint(48, 104, 84)
MACHINE_GREEN_LIGHT = paint(168, 222, 194)
MACHINE_POST = paint(94, 110, 156)
MACHINE_NIGHT = paint(46, 64, 94)
MACHINE_RUNG = paint(134, 156, 206)
MACHINE_WHITE = paint(232, 232, 230, 0.62)
HAZARD = paint(230, 214, 20, 0.7)
RIM_BLUE = paint(118, 138, 188)
RIM_LIGHT = paint(146, 166, 214)
SPONGE = paint(228, 208, 138, 0.6)        # the house of cake
SPONGE_DARK = paint(166, 108, 62, 0.6)
SPONGE_SPOT = paint(160, 106, 58, 0.62)
ICING = paint(222, 220, 166, 0.68)
ICING_EDGE = paint(212, 208, 62, 0.66)
CARAMEL = paint(226, 178, 30, 0.66)
CARAMEL_WARM = paint(234, 206, 58, 0.67)
CARAMEL_LIGHT = paint(240, 232, 102, 0.68)
CHERRY = paint(218, 30, 10, 0.55)
CHERRY_LIGHT = paint(250, 178, 180, 0.8)
HANGAR_BLUE = paint(70, 132, 220, 0.6)
MITTEN = paint(212, 14, 10, 0.6)
SHIRT = paint(224, 224, 224, 0.62)        # the frozen scientist: the colours of his picture (SCIENT)
LAB_COAT = paint(196, 196, 196, 0.62)
LAB_SEAM = paint(110, 110, 110, 0.62)
LAB_BOOT = paint(0, 110, 224, 0.62)
HAIR = paint(66, 66, 66, 0.62)
TIE = paint(224, 0, 0, 0.62)
BADGE = paint(224, 224, 0, 0.62)
BUTTON = paint(146, 72, 0, 0.62)

# the square of the story, where the worlds' doors are
TEMPLE = paint(214, 206, 180, 0.66)
TEMPLE_GROOVE = paint(160, 152, 128, 0.68)
TEMPLE_HOLE = paint(112, 116, 98, 0.8)
CURB = paint(172, 172, 182, 0.64)
CURB_LIGHT = paint(214, 214, 224, 0.68)
BRICK = paint(186, 44, 6, 0.6)
BRICK_DARK = paint(118, 14, 2, 0.7)
BRICK_LIGHT = paint(236, 112, 16, 0.7)
MORTAR = paint(224, 214, 170, 0.68)
TANGERINE = paint(240, 128, 14, 0.6)
TANGERINE_LIGHT = paint(252, 184, 62, 0.75)
ICE = paint(112, 156, 220, 0.68)
ICE_LIGHT = paint(182, 218, 238, 0.72)
ICE_DEEP = paint(72, 98, 188, 0.68)
SALMON = paint(212, 26, 14, 0.64)
SALMON_LIGHT = paint(232, 146, 120, 0.7)
HEDGE = paint(24, 158, 56, 0.6)
HEDGE_LIGHT = paint(64, 202, 92, 0.66)
HEDGE_DARK = paint(6, 92, 24, 0.66)
MOON_STEEL = paint(176, 184, 180, 0.64)
MOON_GROOVE = paint(84, 94, 96, 0.7)
MOON_ORANGE = paint(236, 92, 14, 0.62)
MOON_RUST = paint(136, 22, 0, 0.7)
IDOL = paint(224, 214, 96, 0.64)
IDOL_DARK = paint(146, 112, 28, 0.7)
IDOL_GREEN = paint(22, 176, 34, 0.62)
TUSK = paint(232, 182, 24, 0.64)
BARK = paint(158, 112, 58, 0.6)
BARK_DARK = paint(92, 52, 30, 0.64)
BARK_LIGHT = paint(202, 158, 88, 0.68)
ROPE = paint(232, 178, 32, 0.66)
ROPE_DARK = paint(156, 96, 8, 0.7)
DOOR_STEEL = paint(92, 140, 164, 0.62)
DOOR_STEEL_DARK = paint(26, 78, 98, 0.7)
DOOR_STEEL_LIGHT = paint(162, 200, 214, 0.7)
DOOR_ROCK = paint(166, 122, 82, 0.62)
DOOR_ROCK_DARK = paint(106, 68, 40, 0.7)
DOOR_ROCK_LIGHT = paint(214, 178, 140, 0.7)
DOOR_YELLOW = paint(214, 176, 36, 0.66)
DOOR_BLUE = paint(44, 128, 188, 0.62)
DOOR_BLUE_DARK = paint(10, 74, 130, 0.7)
PINE = paint(212, 142, 62, 0.62)
PINE_LIGHT = paint(248, 224, 158, 0.72)
PINE_DARK = paint(158, 82, 26, 0.7)
TRUNK_DARK = paint(62, 38, 16, 0.6)

# the arms the disc has no shape of
ARROW_WOOD = paint(196, 126, 54, 0.66)
SNOWBALL = paint(236, 246, 254, 0.74)
SNOWBALL_SHADE = paint(178, 214, 240, 0.8)
SNOWBALL_SHINE = paint(255, 255, 255, 0.95)
PAINT_PINK = paint(228, 58, 178, 0.66)
PAINT_PINK_LIGHT = paint(252, 172, 226, 0.9)
PAINT_GREEN = paint(58, 176, 44, 0.7)
GUN_BLUE = paint(54, 122, 214, 0.62)
MINE_SHELL = paint(66, 74, 60, 0.62)
MINE_LAMP_OFF = paint(96, 22, 18, 0.8)
MINE_LAMP_ON = paint(255, 70, 40, 0.98)
