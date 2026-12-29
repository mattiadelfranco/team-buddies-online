#!/bin/sh
# make_game_data.sh - the game's data files (converter/) for a build of one's own, <folder>/game_data/: what the launcher has
# made for a player when it prepares the game; and beside it levels/, how the game's maps are laid out and their rules,
# and sounds/, our own sounds. build.sh, build_mac.sh, build_clangcl.sh and build_module.sh call it.
#   tools/make_game_data.sh <the game's folder> <disc image .cue>
# CXX: the compiler for this machine.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:?usage: make_game_data.sh <the game\'s folder> <disc .cue>}
DISC=${2:?usage: make_game_data.sh <the game\'s folder> <disc .cue>}
mkdir -p "$OUT/levels" "$OUT/sounds"
cp "$ROOT"/levels/*.txt "$OUT/levels/"
cp "$ROOT"/sounds/*.txt "$ROOT"/sounds/*.wav "$ROOT"/sounds/*.mp3 "$OUT/sounds/"
mkdir -p "$OUT/animations" "$OUT/models"
cp "$ROOT"/animations/*.txt "$OUT/animations/"
cp "$ROOT"/models/*.txt "$OUT/models/"
[ -f "$DISC" ] || { echo "note: no disc image \"$DISC\": $OUT/game_data is left as it is"; exit 0; }
echo "=== making the game's data files from \"$DISC\""
PROGRAM=$(mktemp -d)
trap 'rm -rf "$PROGRAM"' EXIT
${CXX:-c++} -std=c++17 -O2 "$ROOT/converter/"*.cpp -o "$PROGRAM/convert_disc"
"$PROGRAM/convert_disc" "$DISC" "$OUT"
