// input_routines.h - the mouse that aims, and the Buddy a player goes on to.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// battle_mouse.cpp: the mouse aims: a view's camera set; a unit with its pad read, before its pose and at the end of its
// update; the target the game found for it; the way it walks from where it looks
REC_API void mouse_aim_view(u32 player);
REC_API void mouse_aim_unit(u32 u);
REC_API u32 mouse_aim_pose(u32 u);
REC_API void mouse_aim_unit_end(CPU* c);
REC_API u32 mouse_aim_target(u32 u, u32 target);
REC_API u32 mouse_aim_step(u32 u, u32 turn);
// buddy_pick.cpp: a unit with its pad read; the buddy a player goes on to, instead of `next`
REC_API void buddy_pick_unit(u32 u);
REC_API u32 buddy_pick_next(u32 player, u32 next);
// battle_pads.cpp, as a pause ends (OURS_TURN): which pads the battle is played with
REC_API void battle_pads_begin(CPU* c);
