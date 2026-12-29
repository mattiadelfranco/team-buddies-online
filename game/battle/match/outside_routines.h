// outside_routines.h - what a battle asks of the rest of the port, or tells it: online play.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

REC_API bool netplay_active();
REC_API u32 netplay_frame();
