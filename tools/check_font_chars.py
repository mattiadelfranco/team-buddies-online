#!/usr/bin/env python3
# check_font_chars.py - every character the launcher's own texts have is in the fonts it is built with
# (launcher/fonts/). A character no font has is drawn as "?" or as an empty box, on some systems only: a sign
# like the controller's Cross is a shape drawn by the code, not a character.
#   python3 tools/check_font_chars.py
# Read: the wide string literals of launcher/ (the words in every language too). The icons are numbers, not strings
# (ic:: in launcher/ui/ui.h), and are not read here.
import glob
import os
import re
import struct
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
TEXT_FONTS = ["Signika-Regular.ttf", "Signika-SemiBold.ttf", "LilitaOne-Regular.ttf", "Roboto-Regular.ttf"]
# drawn from Material Symbols by the launcher's text itself (shape_text in launcher/sdl/ui_soft.cpp)
ARROWS = {0x2190, 0x2191, 0x2192, 0x2193}


def characters(path):
    """The code points a TrueType file has (its cmap, formats 4 and 12)."""
    with open(path, "rb") as f:
        d = f.read()
    found = set()
    for i in range(struct.unpack(">H", d[4:6])[0]):
        tag, _, table, _ = struct.unpack(">4sLLL", d[12 + 16 * i:28 + 16 * i])
        if tag != b"cmap":
            continue
        for j in range(struct.unpack(">H", d[table + 2:table + 4])[0]):
            s = table + struct.unpack(">L", d[table + 8 + 8 * j:table + 12 + 8 * j])[0]
            form = struct.unpack(">H", d[s:s + 2])[0]
            if form == 4:
                twice = struct.unpack(">H", d[s + 6:s + 8])[0]
                ends = struct.unpack(">%dH" % (twice // 2), d[s + 14:s + 14 + twice])
                starts = struct.unpack(">%dH" % (twice // 2), d[s + 16 + twice:s + 16 + 2 * twice])
                for a, b in zip(starts, ends):
                    found.update(range(a, b + 1))
            elif form == 12:
                for g in range(struct.unpack(">L", d[s + 12:s + 16])[0]):
                    a, b = struct.unpack(">LL", d[s + 16 + 12 * g:s + 24 + 12 * g])
                    found.update(range(a, b + 1))
    found.discard(0xFFFF)
    return found


STRING = re.compile(r'L"((?:[^"\\\n]|\\.)*)"')  # the wide ones are what is drawn
ESCAPE = re.compile(r"\\u([0-9A-Fa-f]{4})|\\x([0-9A-Fa-f]{2,4})")


def used(text):
    """The characters above ASCII in the wide string literals of a source, with the line of each."""
    out = []
    for n, line in enumerate(text.split("\n"), 1):
        if line.lstrip().startswith(("//", "#include")):
            continue
        for m in STRING.finditer(line):
            body = m.group(1)
            codes = [int(a or b, 16) for a, b in ESCAPE.findall(body)] + [ord(c) for c in body]
            out += [(c, n) for c in codes if c > 0x7E and not 0xE000 <= c <= 0xF8FF]
    return out


def missing(sources, have):
    bad = []
    for path, text in sources:
        for code, line in used(text):
            if code not in have and code not in ARROWS:
                bad.append("%s:%d: U+%04X is in no font of the launcher: draw it as a shape, or add it to tools/make_launcher_fonts.py" % (path, line, code))
    return bad


def main():
    have = set()
    for name in TEXT_FONTS:
        have |= characters(os.path.join(ROOT, "launcher", "fonts", name))
    sources = []
    for kind in ("*.cpp", "*.h", "*.inc"):
        for path in sorted(glob.glob(os.path.join(ROOT, "launcher", "**", kind), recursive=True)):
            if os.sep + "shaders" + os.sep in path or path.endswith("art_files.inc"):
                continue
            with open(path, encoding="utf-8", errors="replace") as f:
                sources.append((os.path.relpath(path, ROOT), f.read()))
    bad = missing(sources, have)
    for line in bad:
        print("FAIL: " + line)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
