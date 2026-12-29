// input_routines.h - the mouse that aims, and the Buddy a player goes on to.
#pragma once
#include "game/recompiled/rec.h"

// battle_mouse.cpp: the mouse aims: a view's camera set; a unit with its pad read, before its pose and at the end of its
// update; the target the game found for it; the way it walks from where it looks
void mouse_aim_view(u32 the_view);
void mouse_aim_unit(u32 u);
u32 mouse_aim_pose(u32 u);
void mouse_aim_unit_end(CPU* c);
u32 mouse_aim_target(u32 u, u32 target);
u32 mouse_aim_step(u32 u, u32 turn);
// buddy_pick.cpp: a unit with its pad read; the buddy a player goes on to, instead of `next`
void buddy_pick_unit(u32 u);
u32 buddy_pick_next(u32 player, u32 next);
