// body_routines.h - how things move, are hurt, warm up and flash, invisible units, tunnels.
#pragma once
#include "game/recompiled/rec.h"

// How things move, are hurt, warm up and flash, invisible units, tunnels
namespace bodies {
// bodies_life.cpp
void heal(CPU* c);
void change_whole_life(CPU* c);
u32 lose_life(CPU* c);
u32 share_of_life(CPU* c);
u32 percent_of_life(CPU* c);
void use_ammunition(CPU* c);
void add_ammunition(CPU* c);
void begin_flash(CPU* c);
void point_out(CPU* c);
u32 step_flash(CPU* c);
void launch_over(CPU* c);
void note_ending(CPU* c);
void forget_touched(CPU* c);
u32 always(CPU* c);
void drop_bell(CPU* c);
void end_armed_thing(CPU* c);
// bodies_warmth.cpp
void warmth_step(CPU* c);
void take_heat(CPU* c);
// bodies_move.cpp
void body_step(CPU* c);
u32 length_of_step(CPU* c);
u32 is_beside(CPU* c);
void run_over(CPU* c);
// bodies_weapon.cpp
u32 drop_weapon(CPU* c);
void take_weapon(CPU* c);
void fire(CPU* c);
// bodies_unseen.cpp
void show_again(CPU* c);
u32 fade_away(CPU* c);
u32 is_hidden_from(CPU* c);
// bodies_tunnels.cpp
void tunnel_step(CPU* c);
void hole_step(CPU* c);
u32 enter_tunnel_here(CPU* c);
void whole_step(CPU* c);
}
