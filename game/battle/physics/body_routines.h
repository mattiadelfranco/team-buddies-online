// body_routines.h - how things move, are hurt, warm up and flash, invisible units, tunnels.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// OURS_BODIES: how things move, are hurt, warm up and flash, invisible units, tunnels (recomp/bodies.inc)
namespace bodies {
// bodies_life.cpp
REC_API void heal(CPU* c);
REC_API void change_whole_life(CPU* c);
REC_API u32 lose_life(CPU* c);
REC_API u32 share_of_life(CPU* c);
REC_API u32 percent_of_life(CPU* c);
REC_API void use_ammunition(CPU* c);
REC_API void add_ammunition(CPU* c);
REC_API void begin_flash(CPU* c);
REC_API void point_out(CPU* c);
REC_API u32 step_flash(CPU* c);
REC_API void launch_over(CPU* c);
REC_API void note_ending(CPU* c);
REC_API void forget_touched(CPU* c);
REC_API u32 always(CPU* c);
REC_API void drop_bell(CPU* c);
REC_API void end_armed_thing(CPU* c);
// bodies_warmth.cpp
REC_API void warmth_step(CPU* c);
REC_API void take_heat(CPU* c);
// bodies_move.cpp
REC_API void body_step(CPU* c);
REC_API u32 length_of_step(CPU* c);
REC_API u32 is_beside(CPU* c);
REC_API void run_over(CPU* c);
// bodies_weapon.cpp
REC_API u32 drop_weapon(CPU* c);
REC_API void take_weapon(CPU* c);
REC_API void fire(CPU* c);
// bodies_unseen.cpp
REC_API void show_again(CPU* c);
REC_API u32 fade_away(CPU* c);
REC_API u32 is_hidden_from(CPU* c);
// bodies_tunnels.cpp
REC_API void tunnel_step(CPU* c);
REC_API void hole_step(CPU* c);
REC_API u32 enter_tunnel_here(CPU* c);
REC_API void whole_step(CPU* c);
}
