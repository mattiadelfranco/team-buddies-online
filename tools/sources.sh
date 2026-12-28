#!/bin/sh
# sources.sh - the C++ sources of one of the two programs, a line each, as paths from the repository's folder. The builds
# and tools/check.sh take them from here; build.bat does the same by itself.
#   tools/sources.sh game|launcher sdl|windows
# A folder called windows is for Windows alone, one called sdl for the SDL3 programs of Linux and macOS alone. shared/ is
# in both programs.
set -eu
PROGRAM=${1:?usage: sources.sh game|launcher sdl|windows}
case ${2:?usage: sources.sh game|launcher sdl|windows} in
sdl) OTHER=windows ;;
windows) OTHER=sdl ;;
*) echo "usage: sources.sh game|launcher sdl|windows" >&2; exit 2 ;;
esac
cd "$(dirname "$0")/.."
# launcher/boot holds programs of their own
find "$PROGRAM" shared -name '*.cpp' ! -path "*/$OTHER/*" ! -path 'launcher/boot/*' | LC_ALL=C sort
