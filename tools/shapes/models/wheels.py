"""What drives on wheels or on snow. The motorbike and the jeep have a few small things that the originals do not have."""
from shapes.palette import DARK, HULL, LAMP, PANEL, STEEL, TAIL_LAMP, flat
from shapes.solid import MIDDLE, block, both, part, rod, slab, turned_on
from shapes.vehicle_parts import opening, wheel


def motorbike():
    frame = [(88, 236), (148, 128), (258, 128), (330, 306), (490, 336), (326, 454), (252, 316), (88, 262)]
    tail = [(-90, 246), (90, 240), (96, 264), (-34, 330)]
    seat = [(-40, 326), (4, 386), (254, 326), (82, 250)]
    body = [
        slab(HULL, "x", frame, -58, 58, 14, 18),
        slab(HULL, "x", tail, -58, 58, 12, 14),
        slab(PANEL, "x", seat, -68, 68, 18, 24),
        # the foot rests
        rod(HULL, (-100, 110, 200), (100, 110, 200), 17), *both(rod(PANEL, (94, 110, 200), (140, 110, 200), 23, 7)),
        # a little more than the original: the two struts of the front wheel, a tail lamp
        *both(rod(STEEL, (34, 380, 392), (34, 290, 446), 11)),
        block(TAIL_LAMP, (-26, 26), (262, 288), (-88, -70), 7),
    ]
    lamp = [turned_on(flat(DARK), "z", MIDDLE, [(-10, 46), (3, 46)]), turned_on(flat(LAMP), "z", MIDDLE, [(0, 35), (8, 35)], 5)]
    body += [p.each(lambda q: (q[0], q[1] * 1.35, q[2]), lambda n: n).turned("x", 55).moved(0, 394, 408) for p in lamp]  # along the nose
    bar = [rod(HULL, (-90, 497, 347), (90, 497, 347), 17), *both(rod(PANEL, (82, 497, 347), (140, 497, 347), 24, 8)),
           rod(STEEL, (0, 420, 340), (0, 497, 347), 15)]
    return {"body": part(0x2DD28878, MIDDLE, body),
            "front wheel": part(0xC8EE2B8C, (0, 146, 469), wheel((0, 146, 469), 146, 58)),
            "rear wheel": part(0xA33DE8B6, (0, 126, -7), wheel((0, 126, -7), 126, 62)),
            "handlebar": part(0x8FF03E30, (0, 495, 347), bar)}


def jeep():
    body = [
        slab(HULL, "x", [(-124, 240), (110, 240), (110, 168), (376, 168), (376, 294), (-124, 294)], -188, 188, 12, 14),
        *both(block(HULL, (166, 192), (238, 358), (-129, 410), 12)),
        slab(HULL, "x", [(364, 254), (364, 294), (394, 358), (500, 358), (546, 334), (546, 254)], -191, 191, 20, 24),
        block(HULL, (-94, 94), (170, 290), (330, 572), 16),
        opening((0, 294, 20), 114), opening((0, 294, 254), 105),
        # the two lamps; a little more than the original: a bumper, two tail lamps
        *both(turned_on(flat(DARK), "z", (48, 228, 0), [(560, 32), (574, 32)]), turned_on(flat(LAMP), "z", (48, 228, 0), [(566, 24), (579, 24)], 5)),
        block(STEEL, (-90, 90), (170, 194), (562, 590), 10),
        *both(block(TAIL_LAMP, (118, 154), (254, 280), (-132, -116), 7)),
    ]
    return {"body": part(0xFF61C553, MIDDLE, body),
            "front wheels": part(0x942C9B98, (168, 137, 484), wheel((168, 137, 484), 137, 66)),
            "rear wheels": part(0x4F394153, (153, 127, -1), wheel((153, 127, -1), 127, 60))}


MODELS = {"motorbike": motorbike, "jeep": jeep}
