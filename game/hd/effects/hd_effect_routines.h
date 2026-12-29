// hd_effect_routines.h - where the game draws an effect, for the HD look.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// hd_effect.cpp (the same trial): a thing on the ground, a sprite at a place, the sight, a wave, a puff, a crate that has landed
REC_API void hd_fx_sprite(CPU* c);
REC_API void hd_fx_sprite_end(CPU* c);
REC_API void hd_fx_shade(CPU* c);
REC_API void hd_fx_shade_end(CPU* c);
REC_API void hd_fx_ring(CPU* c);
REC_API void hd_fx_ring_end(CPU* c);
REC_API void hd_fx_sight(CPU* c);
REC_API void hd_fx_sight_end(CPU* c);
REC_API void hd_fx_chosen(u32 corners);
REC_API void hd_fx_chosen_end(CPU*);
REC_API void hd_fx_effect(u32 effect);   // the game draws one of its effects (effects.h), which the port draws from the battle's memory
REC_API void hd_fx_small_effect(u32 effect);
REC_API void hd_fx_effect_end(CPU* c);
REC_API void hd_fx_leave_out_thing(); // the crates a pad waits for, which the port draws from the battle's memory
REC_API void hd_fx_next_crates_end(CPU* c);
