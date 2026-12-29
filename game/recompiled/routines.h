// routines.h - the port's routines that the recompiled code, which is the console's libraries, calls (recomp/region_pal.inc). Only
// that code (rec_funcs.h, written by recomp/recomp.cpp) includes this one: a source of the port's takes the files it uses.
// The players' kit gets it all in one file (tools/one_header.py).
#pragma once
#include "game/recompiled/rec.h"

#include "game/battle/memory/storage_routines.h"
#include "game/battle/teams/six_routines.h"
#include "game/data/custom_level_routines.h"
#include "game/data/file_routines.h"
