#!/bin/sh
# package_maker.sh - puts together maker/, the folder that comes in every package and makes the game from the player's own
# disc without any download or installed compiler (recomp/make_game.cpp). It holds nothing from the game.
#   tools/package_maker.sh <the package's folder> <folder with make_game, recomp and, for Windows, the games' .lib>
#   tools/package_maker.sh <folder> <build folder> story    only the recompiler and maker/src: for package_story.sh, whose
#                                                           package goes into a release that has the compiler already
# LLVM (a folder with the clang to ship) and LLD (default LLVM): on Windows and Linux their files are copied as they are,
# with the libraries of theirs that they need (TOOL_LIBS: more files to copy into maker/lib/).
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
DEST=${1:?usage: package_maker.sh <package folder> <build folder>}/maker
BUILD=${2:?usage: package_maker.sh <package folder> <build folder>}
FOR=${3:-release}
rm -rf "$DEST"
mkdir -p "$DEST/src/include"
if [ -f "$BUILD/make_game.exe" ]; then EXE=.exe LINKER=lld-link.exe
elif [ "$(uname -s)" = Darwin ]; then EXE="" LINKER=ld64.lld
else EXE="" LINKER=ld.lld
fi
cp "$BUILD/recomp$EXE" "$DEST/"
# the compiler and make_game, which runs it
compiler() {
    LLVM=${LLVM:?set LLVM to the folder of the clang to ship}
    LLD=${LLD:-$LLVM}
    mkdir -p "$DEST/bin"
    cp "$BUILD/make_game$EXE" "$DEST/"
    cp -L "$LLVM/bin/clang$EXE" "$DEST/bin/clang$EXE"
    cp -L "$LLD/bin/$LINKER" "$DEST/bin/$LINKER"
    [ "$LINKER" != ld.lld ] || strip "$DEST/bin/clang" "$DEST/bin/ld.lld" # LLVM's own are a third symbols
    if [ -n "${TOOL_LIBS:-}" ]; then
        mkdir -p "$DEST/lib"
        for f in $TOOL_LIBS; do cp -L "$f" "$DEST/lib/"; done
    fi
    if [ "$LINKER" = ld64.lld ]; then # Homebrew's names are absolute paths or @rpath: all of them to maker/lib/, then signed again
        chmod -R u+w "$DEST/bin"
        [ ! -d "$DEST/lib" ] || chmod -R u+w "$DEST/lib"
        for f in "$DEST/bin/"* "$DEST/lib/"*; do
            [ -f "$f" ] || continue
            for l in $(otool -L "$f" | awk 'NR > 1 && $1 !~ "^/(usr/lib|System)/" {print $1}'); do
                install_name_tool -change "$l" "@loader_path/../lib/${l##*/}" "$f" 2> /dev/null
            done
            case $f in "$DEST/lib/"*) install_name_tool -id "@loader_path/../lib/${f##*/}" "$f" 2> /dev/null;; esac
            codesign --force --sign - "$f" 2> /dev/null
        done
    fi
}
[ "$FOR" = story ] || compiler
cp "$ROOT/runtime/rec.h" "$ROOT/runtime/module/module.cpp" "$ROOT/extra_seeds_pal.txt" "$DEST/src/"
cp "$ROOT/runtime/module/include/"* "$DEST/src/include/"
cp "$ROOT/runtime/module/libSystem.tbd" "$DEST/src/"
[ -z "$EXE" ] || cp "$BUILD/"TeamBuddies*.lib "$DEST/src/"
# what the library depends on: the launcher makes the game again when it changes
(cd "$ROOT" && cat recomp/recomp.cpp recomp/make_game.cpp recomp/*.inc runtime/rec.h runtime/module/module.cpp \
    extra_seeds_pal.txt && if [ "$FOR" != story ]; then git hash-object --no-filters "$DEST/bin/clang$EXE"; fi) | git hash-object --stdin > "$DEST/id.txt"
echo "$DEST  $(du -sh "$DEST" | cut -f1)  id $(cat "$DEST/id.txt")"
