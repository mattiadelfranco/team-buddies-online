#!/bin/sh
# package_win.sh - the portable Windows release zip for GitHub, made on Linux or macOS from the build folder of
# tools/build_clangcl.sh, as package_linux.sh makes the Linux archive: an explicit list of files, so settings, logs, saves and
# anything from the disc never end up in it; dist/SHA256SUMS.txt gets its line.
#   tools/package_win.sh <version> <source url>     (OUT = the build folder, default build-clangcl; DIST = dist/;
#                                                     signed for Windows with the variables of tools/sign_windows.sh)
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${OUT:-$ROOT/build-clangcl}
VERSION=${1:?usage: package_win.sh <version> <source url>}
SOURCE=${2:?usage: package_win.sh <version> <source url>}
echo "$VERSION" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+(-beta[1-9][0-9]*)?$' || { echo "bad version: $VERSION"; exit 1; }
echo "$SOURCE" | grep -Eq '^https://[^[:space:]|&]+$' || { echo "bad source url (GPL: where the source is): $SOURCE"; exit 1; }
NAME=TeamBuddies-$VERSION-win
DIST=${DIST:-$ROOT/dist}

# the binaries must exist and be newer than every source of theirs. The launcher makes
# the game's data from the player's disc with maker/ (tools/package_maker.sh, which takes LLVM, LLD, TOOL_LIBS and STORY)
GAMES="TeamBuddiesEU.exe"
for f in $GAMES TeamBuddiesLauncher.exe SDL3.dll; do
    [ -f "$OUT/$f" ] || { echo "missing $OUT/$f - tools/build_clangcl.sh engine makes the game, tools/build_clangcl.sh launcher the launcher"; exit 1; }; done
for g in $GAMES; do
    newer=$(find "$ROOT/game" "$ROOT/shared" -type f -newer "$OUT/$g" | head -n 1)
    [ -z "$newer" ] || { echo "$newer is newer than $g - build it again"; exit 1; }
    # the game that tests run on stops where a rule does not hold (rely_on, game/console/psx.h)
    ! grep -aq "This does not hold" "$OUT/$g" || { echo "$g is the one for tests - build it with the engine mode"; exit 1; }
done
newer=$(find "$ROOT/launcher" "$ROOT/shared" "$ROOT/CHANGELOG.md" -type f -newer "$OUT/TeamBuddiesLauncher.exe" | head -n 1)
[ -z "$newer" ] || { echo "$newer is newer than the launcher - run tools/build_clangcl.sh launcher first"; exit 1; }
grep -Eq "^## $VERSION( |\$)" "$ROOT/CHANGELOG.md" || echo "warning: CHANGELOG.md has no '## $VERSION' section"

# stage
STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT
D=$STAGE/$NAME
mkdir -p "$D/licenses" "$STAGE/programs"
# our programs, signed for Windows before anything copies or hashes them (the build folder's stay as they are)
for f in $GAMES TeamBuddiesLauncher.exe make_game.exe convert_disc.exe; do cp "$OUT/$f" "$STAGE/programs/"; done
sh "$ROOT/tools/sign_windows.sh" "$STAGE/programs/"*.exe
for g in $GAMES; do cp "$STAGE/programs/$g" "$D/"; done
# the launchers up to 0.17.0 install only a package with a program of this name, once the USA disc's game: now the launcher
cp "$STAGE/programs/TeamBuddiesLauncher.exe" "$D/TeamBuddies.exe"
cp "$STAGE/programs/TeamBuddiesLauncher.exe" "$OUT/SDL3.dll" "$ROOT/CHANGELOG.md" "$ROOT/LICENSE" "$ROOT/docs/PLAYING.md" "$D/"
cp "$ROOT/licenses/"* "$D/licenses/"
sed -e "s|{VERSION}|$VERSION|g" -e "s|{SOURCE}|$SOURCE|g" "$ROOT/tools/release/README.txt" | tr -d '\r' | awk '{printf "%s\r\n", $0}' > "$D/README.txt"
sh "$ROOT/tools/package_maker.sh" "$D" "$STAGE/programs"
# the HD look's own pictures and drawings (the setting hd_graphics; the repository's hd/), all made by this project. In
# maker/ like the TeamBuddies copy above is the launcher: the launchers up to 0.17.0 install no package with a folder
# hd/. Newer ones take hd/<name> too: a later release can move them there. They are not in maker/id.txt.
for f in "$ROOT"/hd/*; do case "$f" in *.md) ;; *) cp "$f" "$D/maker/" ;; esac; done
cp "$ROOT"/levels/*.txt "$D/maker/"            # the game's maps and their rules, there for the same reason
for f in "$ROOT"/values/*.txt; do cp "$f" "$D/maker/values_$(basename "$f")"; done   # the battles' numbers (values/), as hd/
cp "$ROOT"/sounds/*.txt "$ROOT"/sounds/*.wav "$ROOT"/sounds/*.mp3 "$D/maker/"   # and our own sounds
for f in "$ROOT"/animations/*.txt; do cp "$f" "$D/maker/animation_$(basename "$f")"; done   # and how units and weapons move
for f in "$ROOT"/models/*.txt; do cp "$f" "$D/maker/model_$(basename "$f")"; done   # and what things measure
MAKER=$(cd "$D" && find maker -type f)
# exactly these files, nothing else
{ printf '%s\n' $GAMES TeamBuddies.exe TeamBuddiesLauncher.exe SDL3.dll CHANGELOG.md LICENSE PLAYING.md README.txt $MAKER; ls "$ROOT/licenses" | sed 's|^|licenses/|'; } | sort > "$STAGE/expected"
(cd "$D" && find . -type f | sed 's|^\./||' | sort) > "$STAGE/actual"
cmp -s "$STAGE/expected" "$STAGE/actual" || { echo "unexpected package contents:"; diff "$STAGE/expected" "$STAGE/actual"; exit 1; }

# archive into a temp file, then swap it in (a failed run never leaves a half-written archive)
mkdir -p "$DIST"
rm -f "$DIST/$NAME.partial.zip"
# no folder of its own inside: README.txt says to unzip it into one, and the launcher's updater expects it so
(cd "$D" && find . -type f | sed 's|^\./||' | sort | zip -q -X "$DIST/$NAME.partial.zip" -@)
mv "$DIST/$NAME.partial.zip" "$DIST/$NAME.zip"
# SHA256SUMS.txt: this archive's line replaced, the other packages' kept
hash=$( (sha256sum "$DIST/$NAME.zip" 2>/dev/null || shasum -a 256 "$DIST/$NAME.zip") | cut -d' ' -f1)
{ if [ -f "$DIST/SHA256SUMS.txt" ]; then grep -v "  $NAME.zip\$" "$DIST/SHA256SUMS.txt" || true; fi
  echo "$hash  $NAME.zip"; } > "$DIST/SHA256SUMS.txt.tmp"
mv "$DIST/SHA256SUMS.txt.tmp" "$DIST/SHA256SUMS.txt"
# a signature of the old SHA256SUMS.txt would make the launchers refuse the release: sign it again
rm -f "$DIST/SHA256SUMS.txt.sig"
echo "$DIST/$NAME.zip  $(du -h "$DIST/$NAME.zip" | cut -f1)"
echo "$DIST/SHA256SUMS.txt  $hash"
echo "SHA256SUMS.txt changed: sign it (tools/sign_release.sh, or tools\\sign_release.ps1 on Windows) before uploading"
