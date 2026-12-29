#!/bin/sh
# package_maker.sh - puts together maker/, the folder that comes in every package and makes the game from the player's own
# disc without any download or installed compiler (recomp/make_game.cpp). It holds nothing from the game.
#   tools/package_maker.sh <the package's folder> <folder with make_game, recomp, convert_disc and, for Windows, the games' .lib>
# LLVM (a folder with the clang to ship) and LLD (default LLVM): on Windows and Linux their files are copied as they are,
# with the libraries of theirs that they need (TOOL_LIBS: more files to copy into maker/lib/).
# STORY: the archive with Story Mode's game for the same system, made by tools/package_story.sh on the branch stable-0.19. It stays
# whole, maker/story.tar.xz (Windows: .zip): the launchers up to 0.19.0 install no package with a folder they don't know.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
DEST=${1:?usage: package_maker.sh <package folder> <build folder>}/maker
BUILD=${2:?usage: package_maker.sh <package folder> <build folder>}
LLVM=${LLVM:?set LLVM to the folder of the clang to ship}
LLD=${LLD:-$LLVM}
STORY=${STORY:?set STORY to the archive of the story game (tools/package_story.sh on the branch stable-0.19)}
rm -rf "$DEST"
mkdir -p "$DEST/bin" "$DEST/src/include"
if [ -f "$BUILD/make_game.exe" ]; then EXE=.exe LINKER=lld-link.exe
elif [ "$(uname -s)" = Darwin ]; then EXE="" LINKER=ld64.lld
else EXE="" LINKER=ld.lld
fi
cp "$BUILD/make_game$EXE" "$BUILD/recomp$EXE" "$DEST/"
cp "$BUILD/convert_disc$EXE" "$DEST/bin/" # there the launchers up to 0.19.0 make it a program when they install the package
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
python3 "$ROOT/tools/one_header.py" game/recompiled/routines.h > "$DEST/src/routines.h"
cp "$ROOT/recomp/module/module.cpp" "$ROOT/extra_seeds_pal.txt" "$DEST/src/"
cp "$ROOT/recomp/module/include/"* "$DEST/src/include/"
cp "$ROOT/recomp/module/libSystem.tbd" "$DEST/src/"
[ -z "$EXE" ] || cp "$BUILD/"TeamBuddies*.lib "$DEST/src/"
[ -z "$EXE" ] && ARCHIVE=story.tar.xz || ARCHIVE=story.zip
case $STORY in *".${ARCHIVE#*.}") cp "$STORY" "$DEST/$ARCHIVE" ;; *) echo "$STORY is not a .${ARCHIVE#*.}: another system's?"; exit 1 ;; esac
git hash-object --no-filters "$DEST/$ARCHIVE" > "$DEST/story.id" # another archive: the launcher makes the story's game again
# what the library depends on: the launcher makes the game again when it changes
(cd "$ROOT" && cat recomp/recomp.cpp recomp/make_game.cpp recomp/*.inc "$DEST/src/routines.h" recomp/module/module.cpp \
    extra_seeds_pal.txt && git hash-object --no-filters "$DEST/bin/clang$EXE") | git hash-object --stdin > "$DEST/id.txt"
echo "$DEST  $(du -sh "$DEST" | cut -f1)  id $(cat "$DEST/id.txt")"
