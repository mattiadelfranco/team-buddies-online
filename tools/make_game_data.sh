#!/bin/sh
# make_game_data.sh - what a build of one's own reads: levels/, sounds/, animations/ and models/ beside it, and, when the disc is there,
# <folder>/game_data/, the voices that the launcher has made of it for a player (converter/). build.sh, build_mac.sh and build_clangcl.sh call it.
#   tools/make_game_data.sh <the game's folder> <disc image .cue>
# CXX: the compiler for this machine.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:?usage: make_game_data.sh <the game\'s folder> <disc .cue>}
DISC=${2:?usage: make_game_data.sh <the game\'s folder> <disc .cue>}
mkdir -p "$OUT/levels" "$OUT/sounds" "$OUT/animations" "$OUT/models"
cp "$ROOT"/levels/*.txt "$OUT/levels/"
cp "$ROOT"/sounds/*.txt "$ROOT"/sounds/*.wav "$ROOT"/sounds/*.mp3 "$OUT/sounds/"
cp "$ROOT"/animations/*.txt "$OUT/animations/"
cp "$ROOT"/models/*.txt "$OUT/models/"
[ -f "$DISC" ] || { echo "note: no disc image \"$DISC\": $OUT/game_data is left as it is, and the Buddies have no voices without it"; exit 0; }
echo "=== making the voices' files from \"$DISC\""
PROGRAM=$(mktemp -d)
trap 'rm -rf "$PROGRAM"' EXIT
${CXX:-c++} -std=c++17 -O2 "$ROOT/converter/"*.cpp -o "$PROGRAM/convert_disc"
"$PROGRAM/convert_disc" "$DISC" "$OUT"
