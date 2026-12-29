#!/usr/bin/env python3
"""one_header.py - a header with all the repository's headers it includes, in one file.

usage: one_header.py HEADER > OUT       (HEADER from the repository's root, such as game/recompiled/routines.h)

The players' kit (tools/package_maker.sh) gets routines.h this way: what the game's code library is compiled with is one
file there, as the launchers up to 0.19.0 install no package with a folder they don't know.
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def one_header(path, root=ROOT, done=None):
    """The lines of `path` with each of its own headers in the place of its first #include, and nothing in that of the others."""
    done = set() if done is None else done
    done.add(path)
    lines = []
    with open(os.path.join(root, path), encoding="utf-8") as f:
        for line in f.read().split("\n"):
            include = re.match(r'\s*#include "([^"]+)"', line)
            if not include:
                if line != "#pragma once":
                    lines.append(line)
            elif include[1] not in done:
                lines += one_header(include[1], root, done)
    return lines


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    sys.stdout.reconfigure(encoding="utf-8", newline="\n")
    print("#pragma once\n" + "\n".join(one_header(sys.argv[1])))
