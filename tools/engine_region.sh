#!/bin/sh
# engine_region.sh - rec_region.h for a build of the game's program without the recompiled code (build_mac.sh, build.sh and
# build_clangcl.sh engine): which disc's addresses the runtime uses. With the code the recompiler writes that file.
#   tools/engine_region.sh <game: TeamBuddies, TeamBuddiesEU or TeamBuddiesEU2>
set -eu
case "${1:-}" in
TeamBuddies) printf '#pragma once\n#define TB_REGION_PAL 0\n' ;;
TeamBuddiesEU) printf '#pragma once\n#define TB_REGION_PAL 1\n#define TB_REGION_TABLE "region_pal.inc"\n' ;;
TeamBuddiesEU2) printf '#pragma once\n#define TB_REGION_PAL 1\n#define TB_REGION_TABLE "region_sces01923.inc"\n' ;;
*) echo "unknown game: ${1:-}" >&2; exit 1 ;;
esac
