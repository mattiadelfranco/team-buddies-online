#!/bin/sh
# package_story.sh - the story's game for a newer release: this version's program and what makes its code from the
# player's disc, in one archive. From the release after 0.19 on, the launcher starts battles in a newer game and Story Mode
# in this one, which keeps the story as it is here (the branch stable-0.19). The newer release's package scripts take
# the archive as it is (STORY=<archive>) and its maker/make_game unpacks it into the folder story/.
#   tools/package_story.sh <source url>     (OUT = the folder of the "engine" build; DIST = dist/)
# The build folder says for which system: TeamBuddiesEU.exe is Windows, else the system this runs on.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
SOURCE=${1:?usage: package_story.sh <source url>}
OUT=${OUT:?set OUT to the folder of the engine build}
DIST=${DIST:-$ROOT/dist}
echo "$SOURCE" | grep -Eq '^https://[^[:space:]|&]+$' || { echo "bad source url (GPL: where the source is): $SOURCE"; exit 1; }
if [ -f "$OUT/TeamBuddiesEU.exe" ]; then GAME=TeamBuddiesEU.exe LIBS=SDL3.dll NAME=story-win.zip
elif [ "$(uname -s)" = Darwin ]; then GAME=TeamBuddiesEU LIBS="libSDL3.0.dylib libMoltenVK.dylib" NAME=story-macos-arm64.tar.xz
else GAME=TeamBuddiesEU LIBS=libSDL3.so.0 NAME=story-linux-x86_64.tar.xz
fi

# the program must be there, newer than its sources and without the game's code
for f in $GAME $LIBS; do [ -f "$OUT/$f" ] || { echo "missing $OUT/$f - build the engine first (docs/BUILDING.md)"; exit 1; }; done
newer=$(find "$ROOT/runtime" "$ROOT/recomp" -type f -newer "$OUT/$GAME" | head -n 1)
[ -z "$newer" ] || { echo "$newer is newer than $GAME - build it again"; exit 1; }
grep -aq "The game is not ready yet" "$OUT/$GAME" || { echo "$GAME holds the game's code - build it with the engine mode"; exit 1; }

# an explicit list of files, so nothing from the disc and nothing of a player's is ever in it
STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT
D=$STAGE/story
mkdir -p "$D/hd"
for f in $GAME $LIBS; do cp -L "$OUT/$f" "$D/"; done
for f in "$ROOT"/hd/*; do case "$f" in *.md) ;; *) cp "$f" "$D/hd/" ;; esac; done
cp "$ROOT/LICENSE" "$D/"
echo "The story's game of Team Buddies, version $(sed -n 's/^## \([0-9][0-9.]*\).*/\1/p' "$ROOT/CHANGELOG.md" | head -n 1). Source code: $SOURCE" > "$D/SOURCE.txt"
sh "$ROOT/tools/package_maker.sh" "$D" "$OUT" story
find "$D" -type f -exec chmod 644 {} +
chmod 755 "$D/$GAME" "$D/maker/recomp"*

# archived into a temp file, then moved into place: a failed run leaves no half-written archive
mkdir -p "$DIST"
rm -f "$DIST/partial-$NAME"
case $NAME in
*.zip) (cd "$D" && find . -type f | sed 's|^\./||' | sort | zip -q -X "$DIST/partial-$NAME" -@) ;;
*macos*) COPYFILE_DISABLE=1 tar --options 'xz:compression-level=6' -C "$D" --uid 0 --gid 0 --numeric-owner --no-xattrs --no-acls \
    --no-mac-metadata -cJf "$DIST/partial-$NAME" . ;;
*) XZ_OPT="-T0 -6" tar -C "$D" --sort=name --owner=0 --group=0 --numeric-owner -cJf "$DIST/partial-$NAME" . ;;
esac
mv "$DIST/partial-$NAME" "$DIST/$NAME"
echo "$DIST/$NAME  $(du -h "$DIST/$NAME" | cut -f1)"
