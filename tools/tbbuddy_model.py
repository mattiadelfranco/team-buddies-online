#!/usr/bin/env python3
"""Makes a Buddy skin's own model for the body, a hand or a foot ("models" in docs/TBBUDDY_FORMAT.md) from a 3D model.

  tbbuddy_model.py MODEL.glb NAME.tbht PART [--height UNITS | --scale UNITS] [--no-outline]
  tbbuddy_model.py MODEL.obj PICTURE.png NAME.tbht PART [--height UNITS | --scale UNITS] [--no-outline]

PART: body, hand or foot. The model looks at whoever made it (+z, Blender's -y), as a Buddy that stands and faces us; a hand has its
fingers up. A body stands on the ground with the middle of its box between the feet, a foot stands where the port's own does, and
the middle of a hand's box is that of the port's.
--height: how high it is; left out, as high as the port's own (OWN). --scale: how large one of the model's own units is, where several
parts are to keep their sizes to each other. A Buddy is 417 high.
hd_model_files.py says what of a model is read. Magenta in its picture is the team's colour, as in a skin's.
"""
import os, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hd_model_files
import hd_scene_model
import hd_textured_obj

# the port's own drawings: how high, and where the middle of their box is, but for its height where they stand on the ground
OWN = {"body": (417, (0, None, 0)), "hand": (120, (0, 0, 0)), "foot": (138, (0, None, 33))}
MOST_TRIANGLES, FARTHEST = 20000, 1000  # game/hd/buddies/buddy_skin.cpp


def laid(triangles, part, height=None, scale=None):
    """The triangles as a pack has them. height and scale: one at most."""
    own_height, middle = OWN[part]
    places = [corner[0] for t in triangles for corner in t]
    lowest = [min(p[k] for p in places) for k in range(3)]
    highest = [max(p[k] for p in places) for k in range(3)]
    if scale is None:
        if highest[1] <= lowest[1]:
            raise ValueError("the model is flat: give --scale")
        scale = (height or own_height) / (highest[1] - lowest[1])
    standing = middle[1] is None
    from_ = [(low + high) / 2 for low, high in zip(lowest, highest)]
    if standing:
        from_[1] = lowest[1]
    place = lambda p: tuple((p[k] - from_[k]) * scale + (middle[k] or 0) for k in range(3))
    out = [tuple((place(p), texture, n) for p, texture, n in t) for t in triangles]
    if max(abs(v) for t in out for corner in t for v in corner[0]) > FARTHEST:
        raise ValueError("the model reaches farther than %d" % FARTHEST)
    return out


def main(argv):
    names, sizes, outline = [], {"--height": None, "--scale": None}, True
    words = iter(argv[1:])
    for word in words:
        if word == "--no-outline":
            outline = False
        elif word in sizes:
            sizes[word] = float(next(words, ""))
        else:
            names.append(word)
    height, scale = sizes["--height"], sizes["--scale"]
    if len(names) not in (3, 4) or names[-1] not in OWN or (height is not None and scale is not None):
        print(__doc__)
        return 2
    if any(size is not None and not size > 0 for size in (height, scale)):
        raise ValueError("the size must be more than 0")
    triangles, png = hd_model_files.read_model(names[0], names[1] if len(names) == 4 else None)
    if len(triangles) > MOST_TRIANGLES:
        raise ValueError("the model has %d triangles, more than the %d a Buddy's may have" % (len(triangles), MOST_TRIANGLES))
    in_place = laid(hd_textured_obj.with_normals(triangles), names[-1], height, scale)
    made = hd_textured_obj.record(in_place, hd_scene_model.picture_of(png), outline)
    with open(names[-2], "wb") as f:
        f.write(made)
    print("wrote %s (%d triangles, %d bytes; a pack is 1 MB at most, 256 KB to be seen online)" % (names[-2], len(triangles), len(made)))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv))
    except (ValueError, KeyError, IndexError, OSError) as e:
        print("error:", e)
        sys.exit(1)
