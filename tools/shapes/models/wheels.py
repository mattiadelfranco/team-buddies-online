"""What drives on wheels or on snow. The motorbike and the jeep have a few small things that the originals do not have."""
from shapes.palette import BRASS, BRIGHT_RED, BRIGHT_YELLOW, BUS_RED, DARK, ENAMEL, GLASS, HULL, LAMP, PALE, PANEL, RUBBER, STEEL, TAIL_LAMP, TYRE, flat
from shapes.signs import lettering, on_side, window
from shapes.solid import MIDDLE, block, both, part, rect, rod, slab, turned_on
from shapes.vehicle_parts import opening, wheel

# How a mesh of the disc's lies in its vehicle, where it is not the usual way (`turn` of solid.part)
BACKWARDS = ((0, 1, 0), (0, 0, -1), (1, 0, 0))
ASKEW = ((0, 1, 0), (0.025, 0, -1), (1, 0, 0.025))       # backwards, and a little to one side
LEANING = ((0.025, 1, 0), (0, 0, -1), (1, -0.025, 0))    # backwards, and a little over
OTHER_SIDE = ((0.025, 1, 0), (0, 0, 1), (-1, 0.025, 0))


def handlebar(y, z, stem):
    """stem: where the bar's post begins, (y, z)"""
    return [rod(HULL, (-90, y, z), (90, y, z), 17), *both(rod(PANEL, (82, y, z), (140, y, z), 24, 8)),
            rod(STEEL, (0, *stem), (0, y, z), 15)]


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
    return {"body": part(0x2DD28878, MIDDLE, body),
            "front wheel": part(0xC8EE2B8C, (0, 146, 469), wheel((0, 146, 469), 146, 58)),
            "rear wheel": part(0xA33DE8B6, (0, 126, -7), wheel((0, 126, -7), 126, 62)),
            "handlebar": part(0x8FF03E30, (0, 495, 347), handlebar(497, 347, (420, 340)))}


def tub():
    """The jeep's body, which the snowmobile has too: two openings between two low sides, a short nose with two lamps"""
    return [
        slab(HULL, "x", [(-124, 240), (110, 240), (110, 168), (376, 168), (376, 294), (-124, 294)], -188, 188, 12, 14),
        *both(block(HULL, (166, 192), (238, 358), (-129, 410), 12)),
        slab(HULL, "x", [(364, 254), (364, 294), (394, 358), (500, 358), (546, 334), (546, 254)], -191, 191, 20, 24),
        block(HULL, (-94, 94), (170, 290), (330, 572), 16),
        opening((0, 294, 20), 114), opening((0, 294, 254), 105),
        *both(turned_on(flat(DARK), "z", (48, 228, 0), [(560, 32), (574, 32)]), turned_on(flat(LAMP), "z", (48, 228, 0), [(566, 24), (579, 24)], 5)),
    ]


def jeep():
    body = tub() + [
        # a little more than the original: a bumper, two tail lamps
        block(STEEL, (-90, 90), (170, 194), (562, 590), 10),
        *both(block(TAIL_LAMP, (118, 154), (254, 280), (-132, -116), 7)),
    ]
    return {"body": part(0xFF61C553, MIDDLE, body),
            "front wheels": part(0x942C9B98, (168, 137, 484), wheel((168, 137, 484), 137, 66)),
            "rear wheels": part(0x4F394153, (153, 127, -1), wheel((153, 127, -1), 127, 60))}


def bicycle():
    frame = [(166, 256), (257, 256), (296, 343), (376, 242), (152, 135), (96, 184)]
    seat = [(-38, 288), (176, 264), (156, 172), (84, 196)]
    body = [slab(HULL, "x", frame, -48, 48, 13, 16), slab(PANEL, "x", seat, -54, 54, 13, 16)]
    # the pedals
    body += both(block(HULL, (62, 152), (76, 104), (87, 160), 9), block(PANEL, (60, 154), (74, 106), (152, 220), 10))
    return {"body": part(0xEA061616, MIDDLE, body),
            "handlebar": part(0xBB91BE71, (1, 364, 251), handlebar(364, 251, (300, 270))),
            "wheels": part(0x5BBDD09A, (1, 95, 327), wheel((1, 95, 327), 95, 48))}


def laser_bike():
    """Its rear wheel and its handlebar are the motorbike's"""
    frame = [(-84, 249), (-1, 371), (248, 313), (317, 440), (452, 286), (420, 216), (290, 216), (258, 132), (140, 132), (72, 249)]
    pod = [(277, 216), (407, 216), (452, 286), (354, 390)]
    barrel = [turned_on(DARK, "z", (122, 352, 0), [(374, 58), (412, 58)], 6),
              turned_on(TYRE, "z", (122, 352, 0), [(374, 50), (609, 50)], 8),
              turned_on(flat(DARK), "z", (122, 352, 0), [(600, 34), (610.5, 34)])]
    body = [slab(HULL, "x", frame, -60, 60, 14, 20), rod(HULL, (-138, 102, 192), (138, 102, 192), 22, 6),
            *both(slab(PANEL, "x", pod, 52, 183, 14, 18), *barrel)]
    return {"body": part(0x0DD3AF0B, MIDDLE, body),
            "front wheel": part(0x5878779E, (0, 149, 469), wheel((0, 149, 469), 149, 62))}


def ski(x):
    """A ski whose middle is at x: a thick board with an arrow on it, its dark tip bent up"""
    board = slab(HULL, "x", rect(319, 640, 0, 88), x - 76, x + 76, 14)
    tip = slab(PANEL, "x", [(632, 0), (700, 0), (800, 58), (830, 133), (772, 124), (700, 88), (632, 88)], x - 76, x + 76, 30, 40)
    band = block(DARK, (x - 78, x + 78), (-1, 91), (622, 640), 6)
    marks = []
    for look, more, high in ((DARK, 9, 89.5), (ENAMEL, 0, 91)):       # the arrow, and the same a little bigger under it for its edge
        shaft, head = 26 + more, 54 + 1.6 * more
        arrow = [(x - shaft, 350 - more), (x + shaft, 350 - more), (x + shaft, 470 - more), (x + head, 470 - more),
                 (x, 566 + 1.6 * more), (x - head, 470 - more), (x - shaft, 470 - more)]
        marks.append(slab(flat(look), "y", arrow, 80, high))
    return [board, tip, band, *marks]


def snowmobile():
    """Its rear wheels are the jeep's"""
    crown = [(-60, -110), (60, -110), (158, -34), (158, 118), (70, 210), (-70, 210), (-158, 118), (-158, -34)]
    turret = [slab(HULL, "y", crown, 291, 406, 20, 44), opening((0, 406, 45), 118),
              turned_on(STEEL, "z", (0, 352, 0), [(190, 27), (349, 27)], 5), turned_on(flat(DARK), "z", (0, 352, 0), [(342, 17), (350.5, 17)])]
    return {"body": part(0xA7A9EB4E, MIDDLE, tub()),
            "left ski": part(0x9DCBB9AA, (-174, 0, 510), ski(-170), turn=OTHER_SIDE),
            "right ski": part(0x2A454A9E, (168, 0, 510), ski(169)),
            "turret": part(0x5922BDC0, (0, 301, 30), turret, turn=OTHER_SIDE)}


def white_cart(top):
    """The flat white body of the golf cart and the moon buggy, with the step on its front"""
    return [block(ENAMEL, (-213, 213), (84, top), (-146, 440), 22), block(ENAMEL, (-107, 107), (top - 66, top + 1), (400, 505), 14)]


def cart_wheel(x, y, z, r, half):
    return wheel((x, y, z), r, half, hub=0.3, ring=0.43)


def golf_cart():
    roof = [(-146, 236), (-32, 553), (108, 553), (165, 492), (142, 478), (92, 516), (0, 516), (-100, 236)]
    lining = [(-112, 236), (-6, 528), (96, 528), (122, 500), (112, 484), (24, 484), (-70, 236)]
    body = [*white_cart(252), opening((0, 252, 239), 126), slab(BRIGHT_YELLOW, "x", roof, -213, 213, 10, 14), slab(ENAMEL, "x", lining, -204, 204, 8, 10)]
    out = {"body": part(0xE7AF7639, MIDDLE, body, turn=ASKEW)}
    for name, mesh, x, z in (("front left", 0x2976A6EA, -291, 323), ("front right", 0xB322C7EC, 291, 323),
                             ("rear right", 0x7263D393, 291, 0), ("rear left", 0xD209B56C, -291, 0)):
        out[name + " wheel"] = part(mesh, (x, 162, z), cart_wheel(x, 162, z, 156, 82), turn=ASKEW)
    return out


def moon_buggy():
    fin = [(-119, 240), (-119, 446), (-96, 446), (96, 240)]
    body = [*white_cart(258), slab(ENAMEL, "x", fin, -40, 40, 12, 14)]
    # the dish, made around z and then tilted up: a thin bowl and the spike in its middle
    bowl = turned_on(BRIGHT_RED, "z", MIDDLE, [(-84, 52), (0, 184), (6, 170), (-66, 44)], 6)
    spike = turned_on(BRIGHT_RED, "z", MIDDLE, [(-72, 40), (140, 9)], 6, 18)
    dish = [p.turned("x", 43).moved(0, 520, -46) for p in (bowl, spike)]
    out = {"body": part(0xE7665260, MIDDLE, body, turn=ASKEW), "dish": part(0x8963CDC9, (0, 475, -114), dish, turn=LEANING)}
    for name, mesh, x, z, turn in (("front left", 0x6B1D01D5, -294, 327, ((0.025, 1, 0), (0.025, -0.001, -1), (0.999, -0.025, 0.025))),
                                   ("front right", 0x9F5BC56C, 294, 328, ASKEW), ("rear right", 0x681C2DEE, 296, 0, ASKEW), ("rear left", 0x7CACB832, -296, 0, ASKEW)):
        out[name + " wheel"] = part(mesh, (x, 165, z), cart_wheel(x, 165, z, 158, 82), turn=turn)
    return out


def bulldozer():
    hood = [block(BRIGHT_YELLOW, (-182, 182), (62, 512), (80, 665), 24), block(BRIGHT_YELLOW, (-192, 192), (62, 271), (-230, 110), 24), opening((0, 271, -85), 116)]

    def over_edge(look, z, inner, low, out):
        """A stripe that goes over the hood's right edge and down its side; its lower end is round"""
        side, top = 182 + out, 512 + out
        bent = [(inner, 500), (inner, top), (side, top), (side, low + 40), (170, low + 40), (170, 500)]
        return [slab(flat(look), "z", bent, *z, 0, 24), slab(flat(look), "x", rect(*z, low, low + 120), 170, side, 0, 24)]
    for k in range(3):
        z = 256 + 107 * k
        hood += both(*over_edge(DARK, (z, z + 107), 86, 92, 2), *over_edge(ENAMEL, (z + 12, z + 95), 100, 106, 5))
    for look, half, back, low, out in ((DARK, 92, 392, 64, 2), (GLASS, 68, 416, 64, 5)):      # the windscreen, from the top down the front
        bent = [(back, 500), (back, 512 + out), (665 + out, 512 + out), (665 + out, low + 10), (650, low + 10), (650, 500)]
        hood.append(slab(flat(look), "x", bent, -half, half, 0, 24))
    out = {"body": part(0xA096DD28, MIDDLE, hood)}
    for name, mesh, x, y, z, r, half in (("front left", 0xDBAD0187, -272, 140, 627, 138, 74), ("front right", 0x0238CE24, 273, 140, 627, 138, 74),
                                         ("rear left", 0xD0B3F600, -298, 233, 8, 232, 102), ("rear right", 0x2C3758AD, 299, 233, 9, 232, 102)):
        out[name + " wheel"] = part(mesh, (x, y, z), cart_wheel(x, y, z, r, half), turn=BACKWARDS)
    return out


def bus():
    """A double-decker, 104 to buddie. Its rear left corner is open: a step to get on by."""
    below = [(-300, -62), (-46, -62), (-46, -395), (300, -395), (300, 640), (-300, 640)]
    nose = [(600, 65), (948, 65), (948, 208), (916, 250), (600, 262)]
    body = [block(BUS_RED, (-312, 312), (577, 960), (-403, 951), 24),
            slab(BUS_RED, "y", below, 65, 600, 14, 16),
            block(BUS_RED, (-306, 0), (65, 190), (-403, -40), 16),
            slab(BUS_RED, "x", nose, -306, 306, 16, 22)]
    for side, start in (("right", -403), ("left", -951)):
        name = [block(flat(PALE), (start + 12, start + 1342), (577, 698), (-10, 4), 0), *lettering("buddie", (start + 30, start + 1324), (588, 688), 28)]
        first, second = ((-383, 262), (298, 931)) if side == "right" else ((-931, -298), (-262, 383))
        body += on_side(side, 312, [*name, *window(first, (708, 938), 2), *window(second, (708, 938), 2)])
    number = [block(flat(DARK), (-222, 222), (586, 694), (-10, 3), 0), block(flat(PALE), (-208, 208), (598, 682), (-8, 5), 0),
              *lettering("104", (-190, 190), (604, 676), 20, (5, 9))]
    for side, far in (("front", 951), ("back", 403)):
        body += on_side(side, far, [*number, *window((-288, 288), (708, 938), 2)])
    body += on_side("right", 300, [*window((-383, 262), (240, 562), 2), *window((318, 622), (240, 562))])
    body += on_side("left", 300, window((-622, 40), (240, 562), 2)) + on_side("left", 46, window((80, 385), (206, 562), 2))
    body += on_side("front", 640, window((-270, 270), (272, 562), 1, 2))
    body += on_side("back", 395, window((-26, 284), (200, 562), 2)) + on_side("back", 62, window((-284, -62), (206, 562), 1, 2))
    face = [block(flat(DARK), (-66, 66), (82, 196), (-10, 4), 0)]
    for x in (-222, 222):
        face += [turned_on(flat(DARK), "z", (x, 136, 0), [(-8, 72), (4, 72)]), turned_on(flat(LAMP), "z", (x, 136, 0), [(-8, 60), (9, 60)], 6)]
    for x in (-108, 108):
        face += [block(flat(BRASS), (x - 20, x + 20), (y, y + 12), (-6, 5), 0) for y in (100, 126, 152)]
    body += on_side("front", 948, face)
    wheels = wheel((-331, 120, 0), 120, 62, hub=0.48, ring=0.6, rubber=RUBBER)
    return {"body": part(0x0DC6CC45, MIDDLE, body, turn=ASKEW), "wheels": part(0x616534C7, (-331, 120, 0), wheels, turn=ASKEW)}


MODELS = {"motorbike": motorbike, "jeep": jeep, "bicycle": bicycle, "laser bike": laser_bike, "snowmobile": snowmobile, "golf cart": golf_cart,
          "moon buggy": moon_buggy, "bulldozer": bulldozer, "bus": bus}
