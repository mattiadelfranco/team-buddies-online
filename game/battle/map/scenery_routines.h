// scenery_routines.h - houses, trees and the teams' bases.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

namespace scenery_ours {
REC_API u32 make(CPU* c);
REC_API void end(CPU* c);
REC_API u32 tell_kind(CPU* c);
REC_API u32 tell_sort(CPU* c);
REC_API void leave(CPU* c);
REC_API u32 tell_points(CPU* c);
REC_API void forget(CPU* c);
REC_API void is_ordered_about(CPU* c);
REC_API void begin_level(CPU* c);
REC_API void read_types(CPU* c);
REC_API void set_type(CPU* c);
REC_API void measure(CPU* c);
REC_API void ruin_bases(CPU* c);
REC_API void set_up_goals(CPU* c);
REC_API void choose_gifts(CPU* c);
REC_API void moves(CPU* c);
REC_API void moves_no_more(CPU* c);
REC_API void step_all(CPU* c);
REC_API u32 step_one(CPU* c);
REC_API void swing_one(CPU* c);
REC_API u32 spring_one(CPU* c);
REC_API void is_hit(CPU* c);
REC_API void breaks(CPU* c);
REC_API void lets_crates_out(CPU* c);
REC_API void charger_gone(CPU* c);
REC_API void chargers_warned(CPU* c);
REC_API void becomes_hangar(CPU* c);
REC_API void mount_turrets(CPU* c);
REC_API void leave_hole(CPU* c);
REC_API void hangar_steps(CPU* c);
REC_API void holes_step(CPU* c);
REC_API void bring_beside(CPU* c);
REC_API u32 find_with(CPU* c);
REC_API void comes_in(CPU* c);
REC_API void goes_out(CPU* c);
REC_API u32 count_with(CPU* c);
REC_API u32 first_met(CPU* c);
REC_API void push_off(CPU* c);
}

const u32 SPLINTER_COLOURS = 16;       // scenery_colours.cpp: what the splinters of a broken thing of the scenery are coloured with
void splinter_colours(u32 thing, u16* colours);
REC_API void splinter_colours_at(u32 thing, u32 at);
