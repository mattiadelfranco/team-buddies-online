#!/bin/sh
# build_module.sh - makes the game's code library (<game>.code) from the disc: the recompiler's C++ compiled with LLVM's
# clang and lld alone, without Xcode, a system SDK or any system header. The program that loads it is built once for
# everybody with "build_mac.sh engine" or "build.sh engine" (runtime/game_module.cpp).
#   tools/build_module.sh <disc .cue> <the program's folder> <game: TeamBuddies, TeamBuddiesEU or TeamBuddiesEU2>
# LLVM (a folder with bin/clang and lld's bin/ld.lld, bin/ld64.lld), RECOMP (a built recompiler; default: built here
# with the system's c++), GEN and JOBS can be set.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
CUE=${1:?usage: build_module.sh <disc .cue> <folder> <game>}
DEST=${2:?usage: build_module.sh <disc .cue> <folder> <game>}
GAME=${3:?usage: build_module.sh <disc .cue> <folder> <game>}
case "$GAME" in
TeamBuddies) SEEDS=$ROOT/extra_seeds.txt ;;
TeamBuddiesEU | TeamBuddiesEU2) SEEDS=$ROOT/extra_seeds_pal.txt ;;
*) echo "unknown game: $GAME"; exit 2 ;;
esac
LLVM=${LLVM:-/usr/lib/llvm-18}
JOBS=${JOBS:-$(getconf _NPROCESSORS_ONLN)}
WORK=$DEST/module-$GAME
GEN=${GEN:-$WORK/generated}
rm -rf "$WORK/obj"
mkdir -p "$WORK/obj" "$GEN"

if [ -z "${RECOMP:-}" ]; then
    RECOMP=$WORK/recomp
    c++ -std=c++17 -O2 -w -I"$ROOT/runtime" "$ROOT/recomp/recomp.cpp" -o "$RECOMP"
fi
echo "=== reading the game's code from the disc"
rm -f "$GEN/"*.cpp
"$RECOMP" "$CUE" "$GEN" "$SEEDS"

case "$(uname -s)-$(uname -m)" in
Darwin-arm64) TARGET=arm64-apple-macos26.0 PIC="" ;;
Linux-x86_64) TARGET=x86_64-unknown-linux-gnu PIC="-fPIC -fno-semantic-interposition" ;;
*) echo "no target for $(uname -s) $(uname -m)"; exit 2 ;;
esac
# the switches of the full builds that change what the code does; the unwind tables carry the runtime's SoftReset
# exception through the game's functions
FLAGS="--target=$TARGET $PIC -std=c++17 -O2 -w -fwrapv -fno-strict-aliasing -ffp-contract=off -ffreestanding -nostdinc
-fexceptions -funwind-tables -fno-stack-protector"
echo "=== compiling it"
export LLVM FLAGS ROOT GEN WORK
printf '%s\0' "$GEN/"*.cpp "$ROOT/runtime/module/module.cpp" | xargs -0 -n 1 -P "$JOBS" sh -c \
    '"$LLVM/bin/clang" $FLAGS -I"$ROOT/runtime/module/include" -I"$ROOT/runtime" -I"$GEN" -c "$1" \
        -o "$WORK/obj/$(basename "${1%.cpp}").o" || exit 255' _

echo "=== linking"
case $TARGET in
*-apple-*) "${LLD:-$LLVM}/bin/ld64.lld" -arch arm64 -platform_version macos 26.0 26.0 -dylib -undefined dynamic_lookup \
    -adhoc_codesign -install_name "$GAME.code" -o "$DEST/$GAME.code" "$WORK/obj/"*.o ;;
*) "${LLD:-$LLVM}/bin/ld.lld" -shared -Bsymbolic --eh-frame-hdr --build-id=none -soname "$GAME.code" -o "$DEST/$GAME.code" "$WORK/obj/"*.o ;;
esac
echo "=== done: $DEST/$GAME.code"
