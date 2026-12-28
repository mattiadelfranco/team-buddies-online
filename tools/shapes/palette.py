"""The colours of the port's own models. They are ours: nothing here is read from the disc's pictures."""
from shapes.solid import Look

LOW = 0.52  # what is left of a colour on the side away from the sun, as on the turrets


def paint(r, g, b, low=LOW, ink=True, paint=0):
    return Look((r, g, b), low, ink, paint)


def flat(look):
    """The same colour with no line around it, for what lies on something"""
    return look._replace(ink=False)


HULL = paint(170, 174, 38, paint=1)       # the vehicles' olive
TRIM = paint(128, 134, 34, paint=2)       # darker, for frames and bands
PANEL = paint(86, 98, 46, paint=3)        # their second colour
STEEL = paint(140, 146, 156)
CHROME = paint(206, 210, 212)
IRON = paint(74, 78, 88)
RUBBER = paint(52, 53, 60)       # what tracks are made of
TYRE = paint(98, 103, 116)
LAMP = paint(244, 240, 222, 0.92)
PALE = paint(214, 212, 200)
DARK = paint(26, 27, 31, 0.9)    # openings
TAIL_LAMP = paint(204, 62, 44, 0.8)
