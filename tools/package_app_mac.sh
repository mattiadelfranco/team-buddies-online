#!/bin/sh
# package_app_mac.sh - the macOS release as one app to open: launcher/boot/boot_mac.c with the files of package_mac.sh's archive
# inside, signed ad hoc (not notarized) and zipped.
#   tools/package_app_mac.sh <version>     (on a Mac, after package_mac.sh; DIST = dist/)
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
VERSION=${1:?usage: package_app_mac.sh <version>}
DIST=${DIST:-$ROOT/dist}
TAR=$DIST/TeamBuddies-$VERSION-macos-arm64.tar.xz
NAME=Team-Buddies-Online-Mac.zip
echo "$VERSION" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+$' || { echo "bad version (boot_mac.c compares three numbers): $VERSION"; exit 1; }
[ -f "$TAR" ] || { echo "missing $TAR - run tools/package_mac.sh first"; exit 1; }

STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT
APP="$STAGE/Team Buddies.app"
FILES=$APP/Contents/Resources/game/files
mkdir -p "$APP/Contents/MacOS" "$FILES" "$STAGE/app.iconset"
clang -std=c11 -O2 -Wall -Wextra -Werror -arch arm64 -mmacosx-version-min=26.0 -framework CoreFoundation \
    -o "$APP/Contents/MacOS/Team Buddies" "$ROOT/launcher/boot/boot_mac.c"
tar -xf "$TAR" -C "$FILES" --strip-components 1
grep -Eq "^## $VERSION( |\$)" "$FILES/CHANGELOG.md" || { echo "the archive's CHANGELOG.md does not name $VERSION: boot_mac.c goes by it"; exit 1; }
sed "s|{VERSION}|$VERSION|g" "$ROOT/launcher/boot/Info.plist" > "$APP/Contents/Info.plist"
for s in 16 32 128 256 512; do
    sips -s format png -z $s $s "$ROOT/runtime/app.ico" --out "$STAGE/app.iconset/icon_${s}x$s.png" > /dev/null
    d=$((s * 2))
    sips -s format png -z $d $d "$ROOT/runtime/app.ico" --out "$STAGE/app.iconset/icon_${s}x$s@2x.png" > /dev/null
done
iconutil -c icns "$STAGE/app.iconset" -o "$APP/Contents/Resources/app.icns"
codesign --force --sign - "$APP"
codesign --verify --strict --deep "$APP"
mkdir -p "$DIST"
rm -f "$DIST/$NAME"
ditto -c -k --keepParent "$APP" "$DIST/$NAME"
sh "$ROOT/tools/add_sum.sh" "$DIST" "$NAME"
