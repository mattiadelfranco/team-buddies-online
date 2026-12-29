#!/bin/sh
# package_mac.sh - the portable macOS (Apple silicon) archive, as package_linux.sh makes the Linux one: an explicit list of
# files (the game's program, maker/, the launcher and their two libraries from the build folder, the docs, the licences), so settings,
# logs, saves and anything from the disc never end up in it; dist/SHA256SUMS.txt gets its line.
#   tools/package_mac.sh <version> <source url>     (OUT = the build folder, default build-macos; DIST = dist/)
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${OUT:-$ROOT/build-macos}
VERSION=${1:?usage: package_mac.sh <version> <source url>}
SOURCE=${2:?usage: package_mac.sh <version> <source url>}
echo "$VERSION" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+([-+][0-9A-Za-z.]+)?$' || { echo "bad version: $VERSION"; exit 1; }
echo "$SOURCE" | grep -Eq '^https://[^[:space:]|&]+$' || { echo "bad source url (GPL: where the source is): $SOURCE"; exit 1; }
NAME=TeamBuddies-$VERSION-macos-arm64
DIST=${DIST:-$ROOT/dist}

LIBS="libSDL3.0.dylib libMoltenVK.dylib"
# the binaries must exist and be newer than every source of theirs. The launcher makes
# the game's data from the player's disc with maker/ (tools/package_maker.sh, which takes LLVM, LLD, TOOL_LIBS and STORY)
GAMES="TeamBuddiesEU"
for f in $GAMES TeamBuddiesLauncher $LIBS; do
    [ -f "$OUT/$f" ] || { echo "missing $OUT/$f - build_mac.sh engine makes the game, build_mac.sh launcher the launcher"; exit 1; }; done
for g in $GAMES; do
    newer=$(find "$ROOT/game" "$ROOT/shared" -type f -newer "$OUT/$g" | head -n 1)
    [ -z "$newer" ] || { echo "$newer is newer than $g - build it again"; exit 1; }
    # the game that tests run on stops where a rule does not hold (rely_on, game/console/psx.h)
    ! grep -aq "This does not hold" "$OUT/$g" || { echo "$g is the one for tests - build it with the engine mode"; exit 1; }
done
newer=$(find "$ROOT/launcher" "$ROOT/shared" "$ROOT/CHANGELOG.md" -type f -newer "$OUT/TeamBuddiesLauncher" | head -n 1)
[ -z "$newer" ] || { echo "$newer is newer than the launcher - run build_mac.sh launcher first"; exit 1; }
# the programs must be arm64, linked to the bundled libraries only (nothing from /opt/homebrew) and signed
for f in $GAMES TeamBuddiesLauncher; do
    lipo -archs "$OUT/$f" | grep -qx arm64 || { echo "$f is not arm64"; exit 1; }
done
for f in $GAMES TeamBuddiesLauncher $LIBS; do
    if otool -L "$OUT/$f" | tail -n +2 | awk '{print $1}' | grep -Ev '^(/usr/lib/|/System/Library/|@rpath/)' | grep -q .; then
        echo "$f links a library from outside the system and the package:"; otool -L "$OUT/$f"; exit 1; fi
    codesign --verify --strict "$OUT/$f" || { echo "$f is not signed: run build_mac.sh"; exit 1; }
done
# and run on the macOS the README names (MACOSX_DEPLOYMENT_TARGET, default 26.0): the minimum each one asks
# for (LC_BUILD_VERSION minos, or LC_VERSION_MIN_MACOSX in older libraries) must not be newer
MIN=${MACOSX_DEPLOYMENT_TARGET:-26.0}
num() { echo "$1" | awk -F. '{printf "%d\n", $1 * 10000 + $2 * 100 + $3}'; }
check_minimum() { # <file> <its name>
    minos=$(otool -l "$1" | awk '$2 == "LC_BUILD_VERSION" {b = 1} $2 == "LC_VERSION_MIN_MACOSX" {v = 1}
        b && $1 == "minos" {print $2; exit} v && $1 == "version" {print $2; exit}')
    [ -n "$minos" ] || { echo "$2 names no minimum macOS"; exit 1; }
    [ "$(num "$minos")" -le "$(num "$MIN")" ] || {
        echo "$2 needs macOS $minos, newer than $MIN: rebuild it for $MIN"; exit 1; }
}
for f in $GAMES TeamBuddiesLauncher $LIBS; do check_minimum "$OUT/$f" "$f"; done
grep -Eq "^## $VERSION( |\$)" "$ROOT/CHANGELOG.md" || echo "warning: CHANGELOG.md has no '## $VERSION' section"

# stage
STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT
D=$STAGE/$NAME
mkdir -p "$D/licenses"
for g in $GAMES; do cp "$OUT/$g" "$D/"; done
# the launchers up to 0.17.0 install only a package with a program of this name, once the USA disc's game: now the launcher
cp "$OUT/TeamBuddiesLauncher" "$D/TeamBuddies"
cp "$OUT/TeamBuddiesLauncher" "$OUT/libSDL3.0.dylib" "$OUT/libMoltenVK.dylib" "$ROOT/CHANGELOG.md" "$ROOT/LICENSE" "$ROOT/docs/PLAYING.md" "$D/"
cp "$ROOT/licenses/"* "$D/licenses/"
sed -e "s|{VERSION}|$VERSION|g" -e "s|{SOURCE}|$SOURCE|g" "$ROOT/tools/release/README-mac.txt" | tr -d '\r' > "$D/README.txt"
sh "$ROOT/tools/package_maker.sh" "$D" "$OUT"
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
find "$D" -type f -exec chmod 644 {} +
(cd "$D" && chmod 755 $GAMES TeamBuddies TeamBuddiesLauncher maker/make_game maker/bin/*) # maker/bin/ holds only programs

# exactly these files, nothing else
{ printf '%s\n' $GAMES TeamBuddies TeamBuddiesLauncher libSDL3.0.dylib libMoltenVK.dylib CHANGELOG.md LICENSE PLAYING.md README.txt $MAKER; ls "$ROOT/licenses" | sed 's|^|licenses/|'; } | sort > "$STAGE/expected"
(cd "$D" && find . -type f | sed 's|^\./||' | sort) > "$STAGE/actual"
cmp -s "$STAGE/expected" "$STAGE/actual" || { echo "unexpected package contents:"; diff "$STAGE/expected" "$STAGE/actual"; exit 1; }
# the copies must still carry their signatures (a copy keeps the bytes, so this also catches a stale build)
for f in $GAMES TeamBuddies TeamBuddiesLauncher $LIBS; do codesign --verify --strict "$D/$f"; done
# and nothing in maker/ may need a library from outside it and the system
for f in $(cd "$D" && find maker -maxdepth 1 -perm -100 -type f; cd "$D" && find maker/bin maker/lib -type f); do
    if otool -L "$D/$f" | tail -n +2 | awk '{print $1}' | grep -Ev '^(/usr/lib/|/System/Library/|@rpath/|@loader_path/)' | grep -q .; then
        echo "$f links a library from outside the system and the package:"; otool -L "$D/$f"; exit 1; fi
    codesign --verify --strict "$D/$f"
    check_minimum "$D/$f" "$f"
done

# archive into a temp file, then swap it in (a failed run never leaves a half-written archive)
mkdir -p "$DIST"
# no extended attributes, ACLs or Mac metadata (com.apple.provenance and the like would land in pax headers, which
# GNU tar warns about on every file); COPYFILE_DISABLE alone only stops the ._ files
COPYFILE_DISABLE=1 tar --options 'xz:compression-level=3,xz:threads=0' -C "$STAGE" --uid 0 --gid 0 --numeric-owner --no-xattrs --no-acls --no-mac-metadata \
    -cJf "$DIST/$NAME.tar.xz.partial" "$NAME"
if tar -cf - "@$DIST/$NAME.tar.xz.partial" | LC_ALL=C grep -aq 'LIBARCHIVE\.xattr\|SCHILY\.xattr\|SCHILY\.acl'; then
    echo "the archive still carries extended attributes"; rm -f "$DIST/$NAME.tar.xz.partial"; exit 1; fi
mv "$DIST/$NAME.tar.xz.partial" "$DIST/$NAME.tar.xz"

# SHA256SUMS.txt: this archive's line replaced, the other packages' kept
hash=$(shasum -a 256 "$DIST/$NAME.tar.xz" | cut -d' ' -f1)
{ if [ -f "$DIST/SHA256SUMS.txt" ]; then grep -v "  $NAME.tar.xz\$" "$DIST/SHA256SUMS.txt" || true; fi
  echo "$hash  $NAME.tar.xz"; } > "$DIST/SHA256SUMS.txt.tmp"
mv "$DIST/SHA256SUMS.txt.tmp" "$DIST/SHA256SUMS.txt"
# a signature of the old SHA256SUMS.txt would make the launchers refuse the release: sign it again
rm -f "$DIST/SHA256SUMS.txt.sig"
echo "$DIST/$NAME.tar.xz  $(du -h "$DIST/$NAME.tar.xz" | cut -f1)"
echo "$DIST/SHA256SUMS.txt  $hash"
echo "SHA256SUMS.txt changed: sign it (tools/sign_release.sh, or tools\\sign_release.ps1 on Windows) before uploading"
