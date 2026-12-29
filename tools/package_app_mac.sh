#!/bin/sh
# package_app_mac.sh - the macOS release as one app to open: launcher/boot/boot_mac.c with the files of package_mac.sh's archive
# inside, signed ad hoc (not notarized) and zipped.
#   tools/package_app_mac.sh <version>     (on a Mac, after package_mac.sh; DIST = dist/)
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
VERSION=${1:?usage: package_app_mac.sh <version>}
DIST=${DIST:-$ROOT/dist}
TAR=$DIST/TeamBuddies-$VERSION-macos-arm64.tar.xz
# a beta has a name of its own: it is kept beside the definitive release's
case $VERSION in *-beta*) TITLE="Team Buddies Beta" NAME=Team-Buddies-Online-Beta-Mac.zip ;; *) TITLE="Team Buddies" NAME=Team-Buddies-Online-Mac.zip ;; esac
case $VERSION in *-beta*) ID=it.tbonline.teambuddies.beta ;; *) ID=it.tbonline.teambuddies ;; esac
echo "$VERSION" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+(-beta[1-9][0-9]*)?$' || { echo "bad version: $VERSION"; exit 1; }
[ -f "$TAR" ] || { echo "missing $TAR - run tools/package_mac.sh first"; exit 1; }

STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT
APP="$STAGE/$TITLE.app"
FILES=$APP/Contents/Resources/game/files
mkdir -p "$APP/Contents/MacOS" "$FILES" "$STAGE/app.iconset"
clang -std=c11 -O2 -Wall -Wextra -Werror -arch arm64 -mmacosx-version-min=26.0 -framework CoreFoundation \
    -o "$APP/Contents/MacOS/Team Buddies" "$ROOT/launcher/boot/boot_mac.c"
tar -xf "$TAR" -C "$FILES" --strip-components 1
grep -Eq "^## $VERSION( |\$)" "$FILES/CHANGELOG.md" || { echo "the archive's CHANGELOG.md does not name $VERSION: boot_mac.c goes by it"; exit 1; }
sed -e "s|{VERSION}|$VERSION|g" -e "s|{NUMBERS}|${VERSION%-beta*}|g" -e "s|{TITLE}|$TITLE|g" -e "s|{ID}|$ID|g" "$ROOT/launcher/boot/Info.plist" > "$APP/Contents/Info.plist"
for s in 16 32 128 256 512; do
    sips -s format png -z $s $s "$ROOT/shared/app.ico" --out "$STAGE/app.iconset/icon_${s}x$s.png" > /dev/null
    d=$((s * 2))
    sips -s format png -z $d $d "$ROOT/shared/app.ico" --out "$STAGE/app.iconset/icon_${s}x$s@2x.png" > /dev/null
done
iconutil -c icns "$STAGE/app.iconset" -o "$APP/Contents/Resources/app.icns"
codesign --force --sign - "$APP"
codesign --verify --strict --deep "$APP"
mkdir -p "$DIST"
rm -f "$DIST/$NAME"
ditto -c -k --keepParent "$APP" "$DIST/$NAME"
sh "$ROOT/tools/add_sum.sh" "$DIST" "$NAME"
