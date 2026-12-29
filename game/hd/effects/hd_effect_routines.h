// hd_effect_routines.h - where the game draws an effect, for the HD look.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// hd_effect.cpp: what of the game's drawing is left out, because the port draws it from the battle's memory
REC_API void hd_fx_mark();            // the game marks something over a view...
REC_API void hd_fx_mark_end(CPU* c);  // ...until here
REC_API void hd_fx_effect(u32 effect);  // it draws one of its effects (effects.h)...
REC_API void hd_fx_effect_end(CPU* c); // ...until here
REC_API void hd_fx_leave_out_thing(); // it draws a thing, or the crates a pad waits for...
REC_API void hd_fx_next_crates_end(CPU* c); // ...until here
