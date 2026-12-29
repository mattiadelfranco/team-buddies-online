// mark_routines.h - the marks that go with a thing, puffs, stars and glows.
#pragma once
#include "game/recompiled/rec.h"

// Houses, trees and the teams' bases, and the marks that go with a thing, puffs, stars and glows
// its routines (game/battle/map/scenery_*.cpp, game/battle/effects/marks.cpp):
namespace marks {
u32 begin_puff(CPU* c);
void end_mark(CPU* c);
u32 step_puff(CPU* c);
void end_star(CPU* c);
u32 begin_star(CPU* c);
u32 step_star(CPU* c);
u32 begin_star_round_head(CPU* c);
u32 step_star_round_head(CPU* c);
u32 begin_seat_mark(CPU* c);
u32 step_seat_mark(CPU* c);
u32 begin_over_head(CPU* c);
void end_over_head(CPU* c);
u32 step_over_head(CPU* c);
u32 make_glow(CPU* c);
u32 step_glow(CPU* c);
void step_nothing(CPU* c);
}
