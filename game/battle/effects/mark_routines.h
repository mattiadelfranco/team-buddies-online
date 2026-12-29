// mark_routines.h - the marks that go with a thing, puffs, stars and glows.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// OURS_SCENERY: houses, trees and the teams' bases, and the marks that go with a thing, puffs, stars and glows
// its routines (recomp/scenery.inc, game/battle/map/scenery_*.cpp, game/battle/effects/marks.cpp):
namespace marks {
REC_API u32 begin_puff(CPU* c);
REC_API void end_mark(CPU* c);
REC_API u32 step_puff(CPU* c);
REC_API void end_star(CPU* c);
REC_API u32 begin_star(CPU* c);
REC_API u32 step_star(CPU* c);
REC_API u32 begin_star_round_head(CPU* c);
REC_API u32 step_star_round_head(CPU* c);
REC_API u32 begin_seat_mark(CPU* c);
REC_API u32 step_seat_mark(CPU* c);
REC_API u32 begin_over_head(CPU* c);
REC_API void end_over_head(CPU* c);
REC_API u32 step_over_head(CPU* c);
REC_API u32 step_rising_mark(CPU* c);
REC_API u32 make_glow(CPU* c);
REC_API u32 step_glow(CPU* c);
REC_API void step_nothing(CPU* c);
}
