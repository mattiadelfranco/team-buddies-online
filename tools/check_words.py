#!/usr/bin/env python3
"""The launcher's words (launcher/ui/words.h): each one in T(), TF() or N_() has its Italian and its Spanish in
launcher/ui/words.inc, with the same {0}, {1}..., the same line breaks and the same spaces at its ends; and words.inc has none that
the code no longer uses. The game's notices (game/hud/notice_words.inc) have both too, with as many {}, and so do
the names and messages of the battles. Standard library only: python3 tools/check_words.py"""
import re
import sys
from pathlib import Path

LAUNCHER = Path(__file__).resolve().parent.parent / "launcher"
GAME = LAUNCHER.parent / "game"
OF_BATTLES = "hud/battle_words.cpp", "menus/map_names.cpp"
ONE = r'L"(?:[^"\\\n]|\\.)*"'
LITERAL = ONE + r"(?:\s*" + ONE + ")*"  # C++ joins neighbours
USE = re.compile(r"\b(?:T|TF|N_)\(\s*(" + LITERAL + ")")
ROW = re.compile(r"^(W|SAID)\((" + ONE + "), (" + ONE + "), (" + ONE + r")\)$")
PHONE = re.compile(r"^PHONE\((" + ONE + "), (" + ONE + "), (" + ONE + "), (" + ONE + r")\)$")


def text(literal):
    return "".join(re.findall(r'L"((?:[^"\\]|\\.)*)"', literal))


def shape(s):
    """What a translation keeps: its {0}s, its line breaks, its spaces at the ends."""
    return sorted(set(re.findall(r"\{\d\}", s))), s.count("\\n"), len(s) - len(s.lstrip(" ")), len(s) - len(s.rstrip(" "))


def main():
    bad, rows, used = [], {}, {}
    for n, line in enumerate((LAUNCHER / "ui/words.inc").read_text(encoding="utf-8").splitlines(), 1):
        if not line or line.startswith("//"):
            continue
        if phone := PHONE.match(line):  # said otherwise on a phone: of a word above
            code, *says = map(text, phone.groups())
            if code not in rows or any(not say.strip() or shape(say) != shape(code) for say in says):
                bad.append(f"words.inc:{n}: not a word of the lines above, or not with its {{0}}, \\n and spaces at the ends: {code}")
            continue
        row = ROW.match(line)
        if not row:
            bad.append(f"words.inc:{n}: not W(L\"...\", L\"...\", L\"...\") on one line")
            continue
        english, *others = (text(row[k]) for k in (2, 3, 4))
        if english in rows:
            bad.append(f"words.inc:{n}: twice: {english}")
        rows[english] = (n, row[1])
        for other in others:
            if not other.strip() or shape(other) != shape(english):
                bad.append(f"words.inc:{n}: not the same {{0}}, \\n or spaces at the ends: {other}")
    for path in sorted(LAUNCHER.rglob("*.cpp")):
        source = path.read_text(encoding="utf-8")
        for use in USE.finditer(source):
            where = f"{path.relative_to(LAUNCHER)}:{source.count(chr(10), 0, use.start()) + 1}"
            used.setdefault(text(use[1]), where)
    battle_types = (LAUNCHER.parent / "shared/tbmap.h").read_text(encoding="utf-8").split("BATTLE_TYPES[] = {")[1].split("};")[0]
    for title in re.findall(r'\{"([^"]+)"', battle_types):  # said() shows them
        used.setdefault(title, "../shared/tbmap.h")
    names = re.findall(r'"([^"]*)"', (GAME / "battle/items/toy_names.h").read_text(encoding="utf-8").split("NAMES[] = {")[1])
    for name in filter(None, names):  # said() shows them, as online.cpp take_names writes them
        used.setdefault(re.sub(r"(?<=[^ ])[A-Z]", lambda capital: capital[0].lower(), name), "../game/battle/items/toy_names.h")
    bad += [f"{where}: no translation in words.inc: {english}" for english, where in used.items() if english not in rows]
    bad += [f"words.inc:{n}: no longer in the code: {english}" for english, (n, kind) in rows.items()
            if kind == "W" and english not in used]
    noticed = set()
    for n, line in enumerate((GAME / "hud/notice_words.inc").read_text(encoding="utf-8").splitlines(), 1):
        words = re.fullmatch(r'\{"((?:[^"\\]|\\.)+)", "((?:[^"\\]|\\.)+)", "((?:[^"\\]|\\.)+)"\},', line)
        if not line.startswith("//") and (not words or len({w.count("{}") for w in words.groups()}) > 1):
            bad.append(f"notice_words.inc:{n}: not {{English, Italian, Spanish}} with as many {{}} in each")
        elif words:
            noticed.add(words[1])
    for path in OF_BATTLES:  # the words that the game finds by a number
        for table in re.findall(r"\[\] = \{\n(.*?)\n\};", (GAME / path).read_text(encoding="utf-8"), re.S):
            bad += [f"{path}: no translation in notice_words.inc: {english}" for english in re.findall(r'"((?:[^"\\]|\\.)+)"', table)
                    if english not in noticed]
    for line in bad:
        print(line)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
