#!/bin/sh
# check.sh - the repository's checks, the same in the Git hooks and in CI; none of them needs the disc image.
#   tools/check.sh fast   seconds: nothing from the game in the commit, shell and Python syntax, shader includes
#                         made from the HLSL at hand, the agent contract files (present, AGENTS.md under 4 KiB,
#                         the paths they name exist), the launcher's words in every language (tools/check_words.py)
#                         (the pre-commit hook)
#   tools/check.sh full   fast, then every C++ source the Linux and macOS builds compile (recompiler, server, runtime,
#                         launcher), syntax only and with warnings as errors
#                         (the pre-push hook and CI), and the boundaries of tools/arch_policy.json (tools/check_arch.py,
#                         with its tests)
# fast looks at the staged files in a commit (CHECK_FILES=staged, the hook's default) or at every tracked file
# (CHECK_FILES=all, the default otherwise). CXX (default c++) and JOBS can be set. What only Windows compiles
# (tools/sources.sh) is left out, as in build.sh: CI compiles it on Windows.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"
MODE=${1:-}
case "$MODE" in fast | full) ;; *) echo "usage: tools/check.sh fast|full"; exit 2 ;; esac
CXX=${CXX:-c++}
PYTHON=${PYTHON:-python3}
if [ -z "${JOBS:-}" ]; then JOBS=$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 2); fi
FAILED=0
fail() { echo "FAIL: $*"; FAILED=1; }

# --- fast ---------------------------------------------------------------------------------------------------------
echo "=== nothing from the game"
if [ "${CHECK_FILES:-all}" = staged ]; then
    FILES=$(git diff --cached --name-only --diff-filter=ACMR)
else
    FILES=$(git ls-files)
fi
# the .gitignore's disc images, recompiler output, extracted disc files and memory cards, also when forced past it
BAD=$(printf '%s\n' "$FILES" | grep -iE '\.(cue|bin|iso|img|ccd|sub|mdf|mds|chd|ecm|pbp|mcd)$|^(generated|generated-[^/]*|disc|build|build-[^/]*)/|(^|/)(rec_region\.h|misses\.txt)$' || true)
[ -z "$BAD" ] || fail "files from the disc or the build:
$BAD"
# anything over 5 MB outside third_party/ and the songs (the largest tracked file elsewhere is 1.5 MB)
BIG=$(printf '%s\n' "$FILES" | while IFS= read -r f; do
    [ -f "$f" ] || continue
    case "$f" in third_party/* | sounds/*.mp3) continue ;; esac
    [ "$(wc -c < "$f")" -le 5242880 ] || echo "$f"
done)
[ -z "$BIG" ] || fail "files over 5 MB outside third_party/:
$BIG"

echo "=== shell scripts"
for f in build.sh build_mac.sh tools/*.sh .githooks/*; do
    [ -f "$f" ] || continue
    sh -n "$f" || fail "sh -n $f"
done

echo "=== Python scripts"
for f in tools/*.py; do
    "$PYTHON" -c 'import ast, sys; ast.parse(open(sys.argv[1], encoding="utf-8").read(), sys.argv[1])' "$f" \
        || fail "python syntax $f"
done

echo "=== shader includes match the HLSL"
# the hash is the one tools/build_shaders.py writes (the text with \n line ends)
"$PYTHON" - <<'EOF' || fail "shader includes out of date: run tools/build_shaders.py"
import hashlib, re, sys
ok = True
for name in ("gpu", "present"):
    sha = hashlib.sha256(open("game/renderer/shaders/%s.hlsl" % name, encoding="utf-8").read().encode("utf-8")).hexdigest()
    path = "game/renderer/shaders/shaders_d3d12.inc"
    m = re.search(r'#define %s_D3D12_SHA256 "([0-9a-f]+)"' % name.upper(), open(path, encoding="utf-8").read())
    if not m or m.group(1) != sha:
        print("%s was not made from game/renderer/shaders/%s.hlsl" % (path, name))
        ok = False
sys.exit(0 if ok else 1)
EOF

echo "=== agent contract (AGENTS.md, CONTEXT.md, CLAUDE.md)"
for f in AGENTS.md CONTEXT.md CLAUDE.md; do [ -f "$f" ] || fail "$f is missing"; done
if [ -f AGENTS.md ] && [ "$(wc -c < AGENTS.md)" -gt 4096 ]; then
    fail "AGENTS.md is $(wc -c < AGENTS.md | tr -d ' ') bytes, over 4096: move area rules to docs/"
fi
grep -qx '@AGENTS.md' CLAUDE.md 2>/dev/null && grep -qx '@CONTEXT.md' CLAUDE.md || fail "CLAUDE.md must import @AGENTS.md and @CONTEXT.md"
# every repository path the two files name in `backticks` must exist (folders end in /, no wildcards checked)
"$PYTHON" - <<'PY' || fail "AGENTS.md / CONTEXT.md name paths that do not exist"
import os, re, sys
ok = True
for doc in ("AGENTS.md", "CONTEXT.md"):
    if not os.path.isfile(doc):
        continue
    for m in re.finditer(r"`([A-Za-z0-9_.][A-Za-z0-9_./-]*/[A-Za-z0-9_./-]*)`", open(doc, encoding="utf-8").read()):
        path = m.group(1)
        if path.startswith("generated") or "*" in path or path.startswith("./"):
            continue
        if not os.path.exists(path):
            print("%s names %s, which does not exist" % (doc, path))
            ok = False
sys.exit(0 if ok else 1)
PY

echo "=== the launcher's words, in every language"
"$PYTHON" -B tools/check_words.py || fail "launcher/ui/words.inc"

if [ "$MODE" = fast ]; then
    [ "$FAILED" = 0 ] && echo "=== fast: ok" || echo "=== fast: FAILED"
    exit "$FAILED"
fi

# --- full ---------------------------------------------------------------------------------------------------------
# the warning flags of build.sh (Linux) or build_mac.sh (macOS), as errors
if [ "$(uname -s)" = Darwin ]; then
    WARN="-Wall -Wno-unknown-pragmas -Wno-unused-function -Wno-unused-variable -Wno-unused-but-set-variable \
-Wno-unused-label -Wno-sign-compare -Wno-vexing-parse -Wno-deprecated-declarations"
else
    WARN="-Wall -Wno-unknown-pragmas -Wno-unused-function -Wno-unused-variable -Wno-unused-but-set-variable \
-Wno-unused-label -Wno-sign-compare -Wno-format-truncation -Wno-vexing-parse"
fi
case "$("$CXX" --version 2>/dev/null)" in *clang*) WARN="$WARN -Wno-unknown-warning-option" ;; esac
CFLAGS="-std=c++17 -fsyntax-only -fwrapv -fno-strict-aliasing -DNDEBUG $WARN -Werror"
echo "=== compiler: $("$CXX" --version | head -n 1)"

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

# check <name> <flags> <files...>: every file in parallel; lists the ones that fail
check() {
    NAME=$1 EXTRA=$2
    shift 2
    echo "=== $NAME ($# files)"
    export CXX CFLAGS EXTRA
    printf '%s\0' "$@" | xargs -0 -n 1 -P "$JOBS" sh -c '$CXX $CFLAGS $EXTRA "$1" || { echo "FAIL: $1"; exit 1; }' _ \
        || fail "$NAME"
}

check recomp "" recomp/recomp.cpp recomp/make_game.cpp
check converter "" converter/*.cpp
check server "" server/tbmatch.cpp

echo "=== every source of the game has a name of its own"
# the builds put the objects of all the folders in one
TWICE=$(sh tools/sources.sh game sdl | sed 's|.*/||' | sort | uniq -d)
[ -z "$TWICE" ] || fail "two sources with one name: $TWICE"
check game "-Ithird_party/SDL3/include -I." $(sh tools/sources.sh game sdl)

echo "=== what the game's code calls is declared where it is written"
# Windows offers a routine (CPU*) to the game's code only when its file includes the declaration, which has REC_API
UNDECLARED=$(sh tools/sources.sh game sdl | tr ' ' '\n' | xargs grep -l '(CPU\*' | xargs -n 1 -P "$JOBS" sh -c \
    '$CXX $CFLAGS -Wno-error -Wmissing-declarations -Wmissing-prototypes -Ithird_party/SDL3/include -I. "$1" 2>&1' _ \
    | grep -A 1 'no previous' | grep '(CPU' || true)
[ -z "$UNDECLARED" ] || fail "include the family's NAME_routines.h:
$UNDECLARED"

mkdir "$TMP/module"
printf '#pragma once\n#include "routines.h"\n' > "$TMP/module/rec_funcs.h"
check "the game without the recompiled code" "-DTB_ENGINE -Ithird_party/SDL3/include -I. -Igame/recompiled -I$TMP/module" \
    game/recompiled/game_module.cpp game/console/cpu.cpp game/app/main.cpp game/online/netplay.cpp
# with what the players' kit has: no folder of the repository's but recomp/module
mkdir "$TMP/kit"
cp "$TMP/module/rec_funcs.h" "$TMP/kit/"
"$PYTHON" -B tools/one_header.py game/recompiled/routines.h > "$TMP/kit/routines.h" || fail "tools/one_header.py"
check "the game's code library" "-ffreestanding -nostdinc -Irecomp/module/include -I$TMP/kit" recomp/module/module.cpp

check launcher "-Ithird_party/SDL3/include -I. -Ithird_party/stb -DTB_FONT_DIR=\"fonts\" -DTB_CHANGELOG=\"CHANGELOG.md\"" \
    $(sh tools/sources.sh launcher sdl)

echo "=== architecture boundaries (tools/arch_policy.json)"
"$PYTHON" -B -m unittest discover -s tools/tests -q 2>&1 | tail -n 1 | grep -qx OK \
    || { "$PYTHON" -B -m unittest discover -s tools/tests; fail "tools/tests"; }
"$PYTHON" -B tools/check_arch.py || fail "architecture boundaries"

[ "$FAILED" = 0 ] && echo "=== full: ok" || echo "=== full: FAILED"
exit "$FAILED"
