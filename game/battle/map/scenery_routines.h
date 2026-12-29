// scenery_routines.h - houses, trees and the teams' bases.
#pragma once
#include "game/recompiled/rec.h"

namespace scenery_ours {
u32 make(CPU* c);
void end(CPU* c);
u32 tell_kind(CPU* c);
u32 tell_sort(CPU* c);
void leave(CPU* c);
u32 tell_warmth_kept(CPU* c);
void forget(CPU* c);
void is_ordered_about(CPU* c);
void begin_level(CPU* c);
void read_types(CPU* c);
void set_type(CPU* c);
void measure(CPU* c);
void ruin_bases(CPU* c);
void set_up_goals(CPU* c);
void choose_gifts(CPU* c);
void moves(CPU* c);
void moves_no_more(CPU* c);
void step_all(CPU* c);
u32 step_one(CPU* c);
void swing_one(CPU* c);
u32 spring_one(CPU* c);
void is_hit(CPU* c);
void breaks(CPU* c);
void lets_crates_out(CPU* c);
void charger_gone(CPU* c);
void chargers_warned(CPU* c);
void becomes_hangar(CPU* c);
void mount_turrets(CPU* c);
void leave_hole(CPU* c);
void hangar_steps(CPU* c);
void holes_step(CPU* c);
void bring_beside(CPU* c);
u32 find_with(CPU* c);
void comes_in(CPU* c);
void goes_out(CPU* c);
u32 count_with(CPU* c);
u32 first_met(CPU* c);
void push_off(CPU* c);
}

void splinter_colours_at(u32 thing, u32 at);   // scenery_colours.cpp
