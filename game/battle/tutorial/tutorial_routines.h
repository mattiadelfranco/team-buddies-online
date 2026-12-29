// tutorial_routines.h - the lessons, as their script tells them.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// OURS_TUTORIAL: the lessons, as their script tells them (recomp/tutorial.inc, game/battle/tutorial/tutorial_*.cpp)
namespace tutorial {
REC_API void begin_lesson(CPU* c);
REC_API u32 ask(CPU* c);
REC_API void step(CPU* c);
REC_API void use_pads(CPU* c);
}
