"""The city's towers of glass: rows of shiny panes on four equal sides, a yellow doorway on each, skylights on the roof."""
from shapes.building_parts import arch, bar, dark, on_walls, painted, stone
from shapes.palette import (HOLE, INK, SKY_DARK, SKY_LIGHT, SKY_MIDDLE, TOWER_GLASS, TOWER_GREY, TOWER_LIGHT, TOWER_OCHRE, TOWER_PALE, TOWER_RIM, TOWER_WHITE,
                            TOWER_YELLOW, flat)
from shapes.solid import MIDDLE, part, rect, slab

LEANING = ((0, 1, 0.025), (-1, 0, 0), (0, 0.025, -1))  # how the meshes lie
WIDE, FIRST = 512, 245                                 # a pane's width, how high the lowest ones begin
LINTEL = 432                                           # how high a doorway is


def pane(u, low, high):
    """One of the panes that is WIDE from u on: a pale edge above, a stroke of light in two tones across it"""
    a, b = u + 6, u + WIDE - 6
    v, w = low + 5, high - 5
    stroke = lambda look, start, wide, out: painted(look,
                                                    [(a + start, v + 12), (a + start + wide, v + 12), (a + start + wide + 118, w - 20),
                                                     (a + start + 118, w - 20)], out)
    return [painted(TOWER_RIM, rect(a, b, v, w), 4), painted(TOWER_GLASS, rect(a + 12, b - 9, v + 12, w - 20), 7),
            painted(TOWER_LIGHT, rect(a + 5, b - 5, w - 12, w - 4), 8), stroke(TOWER_RIM, 116, 128, 10), stroke(TOWER_LIGHT, 164, 50, 13)]


def doorway(u):
    """A yellow doorway, WIDE from u on: two posts under a grey lintel, a dark arch, a step"""
    middle = u + WIDE / 2
    pieces = [painted(INK, rect(u, u + WIDE, 0, LINTEL + 84), 8), bar(TOWER_YELLOW, (u + 74, u + WIDE - 74), (0, LINTEL - 6), (0, 22), 6),
              painted(TOWER_OCHRE, arch(middle, 148, 0, 254), 26), painted(HOLE, arch(middle, 130, 0, 254), 29),
              *(painted(look, rect(middle - 104 + 14 * k, middle + 104 - 14 * k, 66 + 26 * k, 88 + 26 * k), 32)
                for k, look in enumerate((TOWER_RIM, SKY_DARK))), bar(TOWER_GREY, (u + 6, u + WIDE - 6), (LINTEL, LINTEL + 72), (0, 40), 18),
              painted(TOWER_WHITE, rect(u + 28, u + WIDE - 28, LINTEL + 44, LINTEL + 56), 43),
              bar(TOWER_GREY, (middle - 172, middle + 172), (0, 62), (0, 50), 14), painted(TOWER_WHITE, rect(middle - 152, middle + 152, 36, 48), 53)]
    for a in (u + 6, u + WIDE - 70):
        pieces += [bar(TOWER_YELLOW, (a, a + 64), (0, LINTEL - 6), (0, 34), 10), painted(TOWER_PALE, rect(a + 14, a + 24, 24, LINTEL - 30), 37)]
    return pieces


def skylight(x, z, top):
    """A window that lies on the roof, light over one of its corners; x, z: its middle"""
    square = lambda half: rect(x - half, x + half, z - half, z + half)
    a, b, c, d = square(190)
    lying = lambda look, outline, out, corner=0: slab(flat(look), "y", outline, top - 4, top + out, 0, corner)
    along = lambda p, q, share: tuple(m + (n - m) * share for m, n in zip(p, q))
    return [lying(INK, square(224), 6, 40), slab(flat(TOWER_WHITE), "y", square(214), top - 10, top + 12, 6, 34, 2), lying(INK, square(202), 18, 22),
            lying(SKY_DARK, square(190), 24, 14), lying(SKY_MIDDLE, [along(a, b, 0.3), b, c, d, along(a, d, 0.3)], 30),
            lying(SKY_LIGHT, [along(b, a, 0.1), b, c, d, along(d, a, 0.1)], 36)]


def tower(mesh, across, height, door):
    """across: how many panes wide it is; door: the place of the doorway among them, from the left as one looks at that side"""
    half = across * WIDE / 2
    eaves = height - 250                              # where the panes end
    rows = round((eaves - FIRST) / 258)
    tall = (eaves - FIRST) / rows
    side = [painted(TOWER_GLASS, rect(-half, half, 176, FIRST), 3)]
    for column in range(across):
        u = column * WIDE - half
        if column == door:
            side += doorway(u)
        else:
            side += [bar(TOWER_YELLOW, (a + 6, a + WIDE / 2 - 6), (4, 170), (0, 24), 9) for a in (u, u + WIDE / 2)]
            side += [painted(TOWER_PALE, rect(a + 26, a + WIDE / 2 - 26, 142, 152), 27) for a in (u, u + WIDE / 2)]
        side += [q for row in range(1 if column == door else 0, rows) for q in pane(u, FIRST + tall * row, FIRST + tall * (row + 1))]
    band = lambda look, low, high, out, r: stone(look, (-half - out, half + out), (low, high), (-half - out, half + out), r)
    crown = [band(TOWER_GREY, eaves + 8, eaves + 74, 18, 18), band(flat(TOWER_WHITE), eaves + 44, eaves + 56, 21, 3),
             band(TOWER_GREY, eaves + 84, eaves + 150, 18, 18), band(flat(TOWER_WHITE), eaves + 120, eaves + 132, 21, 3),
             band(TOWER_YELLOW, eaves + 160, height, 24, 16), band(flat(TOWER_OCHRE), eaves + 164, eaves + 178, 26, 3)]
    middles = [(k + 0.5) * WIDE - half for k in range(across)]
    walls = on_walls(half, side)
    return {"whole": part(mesh, MIDDLE,
                          [dark((-half, half), (0, height - 40), (-half, half)), *walls, *crown,
                           *(q for x in middles for z in middles for q in skylight(x, z, height))], turn=LEANING)}


MODELS = {
    "tower 2x3": lambda: tower(0x64CC731D, 2, 1534, 1),
    "tower 2x4": lambda: tower(0xF70216B7, 2, 2002, 1),
    "tower 3x3": lambda: tower(0x50665005, 3, 1534, 1),
    "tower 3x4": lambda: tower(0x23DD06B3, 3, 2002, 1),
}
