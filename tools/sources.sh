#!/bin/sh
# sources.sh - the C++ sources of one of the two programs, a line each, as paths from the repository's folder. The builds
# and tools/check.sh take them from here; build.bat does the same by itself.
#   tools/sources.sh game|launcher sdl|windows|android
# A folder called windows is for Windows alone, one called sdl for the SDL3 programs: of Linux, macOS and phones. In it, a file
# called NAME_linux.cpp is for computers alone; a folder called phone is for phones alone. shared/ is in both programs.
set -eu
USAGE="usage: sources.sh game|launcher sdl|windows|android"
PROGRAM=${1:?$USAGE}
case ${2:?$USAGE} in
sdl) OTHER=windows NOT=phone/ ;;
windows) OTHER=sdl NOT=phone/ ;;
android) OTHER=windows NOT=sdl/*_linux.cpp ;;
*) echo "$USAGE" >&2; exit 2 ;;
esac
cd "$(dirname "$0")/.."
# launcher/boot holds programs of their own
find "$PROGRAM" shared -name '*.cpp' ! -path "*/$OTHER/*" ! -path "*/$NOT*" ! -path 'launcher/boot/*' | LC_ALL=C sort
