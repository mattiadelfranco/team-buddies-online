#!/bin/sh
# package_app_win.sh - the Windows release as one program to open: launcher/boot/boot_win.cpp with package_win.sh's zip inside.
#   tools/package_app_win.sh <version>     (after package_win.sh; LLVM and XWIN as in build_clangcl.sh, SIGN_... as in
#                                          sign_windows.sh; DIST = dist/)
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
VERSION=${1:?usage: package_app_win.sh <version>}
DIST=${DIST:-$ROOT/dist}
LLVM=${LLVM:-$HOME/toolchains/LLVM-23.1.3-Linux-X64}
XWIN=${XWIN:-$HOME/toolchains/xwin}
ZIP=$DIST/TeamBuddies-$VERSION-win.zip
# a beta has a name of its own: it is kept beside the definitive release's
case $VERSION in *-beta*) TITLE="Team Buddies Beta" NAME=Team-Buddies-Online-Beta-Windows.exe ;; *) TITLE="Team Buddies" NAME=Team-Buddies-Online-Windows.exe ;; esac
echo "$VERSION" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+(-beta[1-9][0-9]*)?$' || { echo "bad version: $VERSION"; exit 1; }
[ -f "$ZIP" ] || { echo "missing $ZIP - run tools/package_win.sh first"; exit 1; }
NUMBERS=$(echo "${VERSION%-beta*}" | tr . ,)

STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT
cp "$ZIP" "$STAGE/files.zip"
cp "$ROOT/shared/app.ico" "$ROOT/launcher/boot/boot_win.cpp" "$ROOT/launcher/boot/install.h" "$ROOT/launcher/boot/version.h" "$STAGE/"
sed -e "s|{VERSION}|$VERSION|g" -e "s|{NUMBERS}|$NUMBERS|g" -e "s|{TITLE}|$TITLE|g" "$ROOT/launcher/boot/boot_win.rc" > "$STAGE/boot.rc"
(
    cd "$STAGE"
    "$LLVM/bin/llvm-rc" /nologo /fo boot.res -- boot.rc
    "$LLVM/bin/clang-cl" /nologo /std:c++17 /EHsc /O2 /MT /W3 /utf-8 -Wno-deprecated-declarations "/DTB_VERSION=\"$VERSION\"" \
        --target=x86_64-pc-windows-msvc "/imsvc$XWIN/crt/include" "/imsvc$XWIN/sdk/include/ucrt" "/imsvc$XWIN/sdk/include/um" \
        "/imsvc$XWIN/sdk/include/shared" boot_win.cpp boot.res "/Fe$NAME" -fuse-ld=lld /link /subsystem:windows \
        "/libpath:$XWIN/crt/lib/x86_64" "/libpath:$XWIN/sdk/lib/ucrt/x86_64" "/libpath:$XWIN/sdk/lib/um/x86_64" \
        user32.lib shell32.lib ole32.lib
)
sh "$ROOT/tools/sign_windows.sh" "$STAGE/$NAME" # before its hash is taken
mv "$STAGE/$NAME" "$DIST/$NAME"
sh "$ROOT/tools/add_sum.sh" "$DIST" "$NAME"
