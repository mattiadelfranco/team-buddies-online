#!/bin/sh
# package_app_linux.sh - the Linux release as one file to open: the files of package_linux.sh's archive in an AppImage,
# whose AppRun (tools/appimage) puts them in the player's data folder and starts the launcher.
#   tools/package_app_linux.sh <version>     (after package_linux.sh; DIST = dist/; needs mksquashfs with zstd, python3)
# RUNTIME = AppImage's runtime for x86-64, downloaded when not set (pinned by its SHA-256). It needs no FUSE library.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
VERSION=${1:?usage: package_app_linux.sh <version>}
DIST=${DIST:-$ROOT/dist}
ARCHIVE=TeamBuddies-$VERSION-linux-x86_64
echo "$VERSION" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+(-beta[1-9][0-9]*)?$' || { echo "bad version: $VERSION"; exit 1; }
# a beta has a name of its own: it is kept beside the definitive release's
case $VERSION in *-beta*) TITLE="Team Buddies Beta" NAME=Team-Buddies-Online-Beta-Linux.AppImage ;; *) TITLE="Team Buddies" NAME=Team-Buddies-Online-Linux.AppImage ;; esac
RUNTIME_URL=https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64
RUNTIME_SHA=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d
[ -f "$DIST/$ARCHIVE.tar.xz" ] || { echo "missing $DIST/$ARCHIVE.tar.xz - run tools/package_linux.sh first"; exit 1; }

STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT
if [ -z "${RUNTIME:-}" ]; then RUNTIME=$STAGE/runtime; curl -fsSL -o "$RUNTIME" "$RUNTIME_URL"; fi
echo "$RUNTIME_SHA  $RUNTIME" | sha256sum -c --quiet || { echo "$RUNTIME is not the pinned AppImage runtime"; exit 1; }

D=$STAGE/app
mkdir "$D"
tar -C "$STAGE" -xJf "$DIST/$ARCHIVE.tar.xz"
mv "$STAGE/$ARCHIVE" "$D/files"
tr -d '\r' < "$D/files/CHANGELOG.md" | grep -Eq "^## $VERSION( |\$)" || { echo "the archive's CHANGELOG.md does not name $VERSION: AppRun goes by it"; exit 1; }
cp "$ROOT/tools/appimage/AppRun" "$D/"
sed "s|{TITLE}|$TITLE|" "$ROOT/tools/appimage/TeamBuddies.desktop" > "$D/TeamBuddies.desktop"
chmod 755 "$D/AppRun"
python3 - "$ROOT/shared/app.ico" "$D/TeamBuddies.png" <<'PY' # the icon's largest picture, a PNG
import struct, sys
ico = open(sys.argv[1], 'rb').read()
images = [struct.unpack_from('<BBBBHHII', ico, 6 + 16 * i) for i in range(struct.unpack_from('<H', ico, 4)[0])]
size, at = max(images, key=lambda e: e[0] or 256)[6:]
open(sys.argv[2], 'wb').write(ico[at:at + size])
PY
ln -s TeamBuddies.png "$D/.DirIcon"

mksquashfs "$D" "$STAGE/image" -root-owned -noappend -comp zstd -Xcompression-level 19 -b 1M -no-progress > "$STAGE/log" || { cat "$STAGE/log"; exit 1; }
cat "$RUNTIME" "$STAGE/image" > "$DIST/$NAME.partial"
chmod 755 "$DIST/$NAME.partial"
mv "$DIST/$NAME.partial" "$DIST/$NAME"
sh "$ROOT/tools/add_sum.sh" "$DIST" "$NAME"
