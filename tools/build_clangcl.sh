#!/bin/sh
# build_clangcl.sh - cross-builds the Windows game and launcher on Linux with LLVM's clang-cl and lld-link, against
# the MSVC CRT and the Windows SDK as xwin lays them out (`xwin --accept-license splat --output <dir>`). It compiles
# the same sources with the same switches as build.bat. Releases are built with MSVC (build.bat); this build is for
# contributors without Windows and as a second compiler's check of the code.
#   tools/build_clangcl.sh            build everything, and the game's data files from the disc image when it is there
#   tools/build_clangcl.sh launcher   build only the launcher
#   tools/build_clangcl.sh engine     build only the game's program as the players have it (build.sh), and maker/'s programs
# LLVM (an official LLVM release: bin/clang-cl, lld-link, llvm-rc), XWIN (xwin's output), OUT (default build-clangcl),
# DISC, GAME and JOBS work as in build.bat and build.sh. The disc's converter for this machine is built with CXX (default c++).
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
LLVM=${LLVM:-$HOME/toolchains/LLVM-23.1.3-Linux-X64}
XWIN=${XWIN:-$HOME/toolchains/xwin}
OUT=${OUT:-$ROOT/build-clangcl}
GAME=${GAME:-TeamBuddiesEU}
DISC=${DISC:-"$ROOT/../Team Buddies.cue"}
CXX=${CXX:-c++}
JOBS=${JOBS:-$(getconf _NPROCESSORS_ONLN)}
OBJ=$OUT/obj-$GAME
SDL=$ROOT/third_party/SDL3

for t in clang-cl lld-link llvm-rc; do
    [ -x "$LLVM/bin/$t" ] || { echo "$LLVM/bin/$t not found: set LLVM to an LLVM release folder"; exit 1; }
done
[ -d "$XWIN/crt/include" ] && [ -d "$XWIN/sdk/lib/um/x86_64" ] ||
    { echo "no MSVC CRT / Windows SDK in $XWIN: set XWIN to the output of xwin splat"; exit 1; }

# build.bat's switches. Also: wrapping signed arithmetic, as the rules of a battle expect (build.sh: -fwrapv);
# no FMA contraction, as with MSVC's /fp:precise. clang-cl already reads memory through other types as MSVC does.
CL_FLAGS="/nologo /std:c++17 /EHsc /O2 /Z7 /bigobj /utf-8 /W3 /wd4100 /wd4244 /wd4267 /wd4996 /DNDEBUG
--target=x86_64-pc-windows-msvc /clang:-fwrapv /clang:-ffp-contract=off"
# clang warnings that MSVC reports only at /W4 (C4102 unreferenced label, C4189 unused local, C4505 unused function)
# or not at all, as build.sh leaves them out for gcc
CL_QUIET="-Wno-unused-label -Wno-unused-variable -Wno-unused-function -Wno-unused-but-set-global -Wno-vexing-parse"
export LLVM XWIN ROOT SDL CL_FLAGS CL_QUIET

mkdir -p "$OUT" "$OBJ"

# compile <folder> <files...>: one object each, in parallel; stops at the first error
compile() {
    DEST=$1
    shift
    export DEST
    printf '%s\0' "$@" | xargs -0 -n 1 -P "$JOBS" sh -c \
        'f="$1"; o="$DEST/$(basename "${f%.cpp}").obj"
         "$LLVM/bin/clang-cl" $CL_FLAGS $CL_QUIET \
             "/imsvc$XWIN/crt/include" "/imsvc$XWIN/sdk/include/ucrt" "/imsvc$XWIN/sdk/include/um" \
             "/imsvc$XWIN/sdk/include/shared" "/imsvc$XWIN/sdk/include/winrt" \
             -I"$ROOT" -I"$SDL/include" -c "/Fo$o" -- "$f" || exit 255' _
}

# link <switches and inputs...>; /ignore:4099: xwin leaves out the CRT's .pdb files, so its code has no debug info
link() {
    "$LLVM/bin/lld-link" /nologo /DEBUG "/PDBALTPATH:%_PDB%" /ignore:4099 "/libpath:$XWIN/crt/lib/x86_64" \
        "/libpath:$XWIN/sdk/lib/um/x86_64" "/libpath:$XWIN/sdk/lib/ucrt/x86_64" "$@"
}

# rc <out.res> <file.rc>: llvm-rc takes the file names in it literally, so a copy with / for \\ is compiled, from
# the .rc's folder so that its relative paths resolve
rc() {
    sed 's#\\\\#/#g' "$2" > "${1%.res}.rc"
    (cd "$(dirname "$2")" && "$LLVM/bin/llvm-rc" /nologo /I "$XWIN/sdk/include/um" /I "$XWIN/sdk/include/shared" \
        /fo "$1" -- "${1%.res}.rc")
}

# the precompiled Direct3D 12 shaders must be made from the HLSL at hand (as build.bat checks)
shaders() {
    for s in gpu present; do
        u=$(echo "$s" | tr a-z A-Z)
        hs=$(python3 -c 'import hashlib, sys; print(hashlib.sha256(open(sys.argv[1], encoding="utf-8").read().encode()).hexdigest())' \
            "$ROOT/game/renderer/shaders/$s.hlsl")
        if ! grep -q "^#define ${u}_D3D12_SHA256 \"$hs\"" "$ROOT/game/renderer/shaders/shaders_d3d12.inc"; then
            echo "error: game/renderer/shaders/shaders_d3d12.inc is missing or was not made from game/renderer/shaders/$s.hlsl"
            echo "       run tools/build_shaders.py (it needs fxc.exe from the Windows SDK), then build again"
            exit 1
        fi
    done
}

MODE=${1:-all}
case $MODE in all|launcher|engine) ;; *) echo "usage: build_clangcl.sh [all|launcher|engine]"; exit 1;;
esac
if [ "$MODE" = engine ]; then
    OBJ=$OUT/engine-$GAME
    CL_FLAGS="$CL_FLAGS /DTB_PLAYERS"
    mkdir -p "$OBJ"
fi

if [ "$MODE" != launcher ]; then
    shaders
    echo "=== compiling the game"
    rm -f "$OBJ/"*.obj
    set --
    # with the SDL GPU renderer of Linux and macOS, which draws with Direct3D 12 here, or else Vulkan
    for f in $(sh "$ROOT/tools/sources.sh" game windows); do set -- "$@" "$ROOT/$f"; done
    compile "$OBJ" "$@"
    rc "$OUT/game.res" "$ROOT/game/platform/windows/game.rc"
    echo "=== linking"
    # /PDBALTPATH: the exe names only its .pdb file, not the folder it was built in
    link "/OUT:$OUT/$GAME.exe" /STACK:33554432 /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup /MANIFEST:EMBED \
        "/MANIFESTINPUT:$ROOT/game/platform/windows/game.manifest" "$OBJ/"*.obj "$OUT/game.res" \
        "$SDL/lib/x64/SDL3.lib"
    cp "$SDL/lib/x64/SDL3.dll" "$OUT/"
    if [ "$MODE" = engine ]; then # what makes the game ready on the player's PC (tools/package_maker.sh)
        mkdir -p "$OUT/maker-obj"
        compile "$OUT/maker-obj" "$ROOT/converter/make_game/make_game.cpp"
        link "/OUT:$OUT/make_game.exe" /SUBSYSTEM:CONSOLE "$OUT/maker-obj/make_game.obj"
        mkdir -p "$OUT/converter-obj"
        compile "$OUT/converter-obj" "$ROOT/converter/"*.cpp
        link "/OUT:$OUT/convert_disc.exe" /SUBSYSTEM:CONSOLE "$OUT/converter-obj/"*.obj
    fi
    [ "$MODE" = engine ] || CXX=$CXX sh "$ROOT/tools/make_game_data.sh" "$OUT" "$DISC"
    echo "=== done: $OUT/$GAME.exe"
fi

[ "$MODE" != engine ] || exit 0
# as in build.bat, every other mode ends with the launcher
echo "=== building launcher"
mkdir -p "$OUT/launcher"
rm -f "$OUT/launcher/"*.obj
set --
for f in $(sh "$ROOT/tools/sources.sh" launcher windows); do set -- "$@" "$ROOT/$f"; done
compile "$OUT/launcher" "$@"
rc "$OUT/launcher/launcher.res" "$ROOT/launcher/windows/launcher.rc"
link "/OUT:$OUT/TeamBuddiesLauncher.exe" /SUBSYSTEM:WINDOWS /MANIFEST:EMBED "$OUT/launcher/"*.obj \
    "$OUT/launcher/launcher.res" "$SDL/lib/x64/SDL3.lib" user32.lib gdi32.lib
cp "$SDL/lib/x64/SDL3.dll" "$OUT/"
echo "=== done: $OUT/TeamBuddiesLauncher.exe"
