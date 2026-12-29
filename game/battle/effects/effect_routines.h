// effect_routines.h - smoke, sparks, flashes, craters, bolts.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// OURS_EFFECTS: what is seen of a battle beside its things: smoke, sparks, flashes, craters, bolts (recomp/effects.inc)
namespace effects {
// effects_lists.cpp
REC_API void prepare(CPU* c);
REC_API u32 lay_out_lists(CPU* c);
REC_API u32 take_memory(CPU* c);
REC_API void lay_out_sources(CPU* c);
REC_API u32 new_effect(CPU* c);
REC_API u32 new_source(CPU* c);
REC_API u32 new_small_effect(CPU* c);
REC_API void free_effect(CPU* c);
REC_API void free_small_effect(CPU* c);
REC_API void end_small_effect(CPU* c);
REC_API void step_all(CPU* c);
REC_API void stop_steam_sounds(CPU* c);
REC_API void begin_steam_sounds(CPU* c);
// effects_steam.cpp
REC_API void step_source(CPU* c);
REC_API u32 read_source(CPU* c);
REC_API void begin_steam_sound(CPU* c);
REC_API void stop_steam_sound(CPU* c);
// effects_kinds.cpp
REC_API u32 make_puff(CPU* c);
REC_API u32 step_puff(CPU* c);
REC_API void end_puff(CPU* c);
REC_API u32 make_flash(CPU* c);
REC_API u32 step_flash(CPU* c);
REC_API void end_flash(CPU* c);
REC_API u32 make_feather(CPU* c);
REC_API u32 step_feather(CPU* c);
REC_API void end_feather(CPU* c);
REC_API u32 make_spark(CPU* c);
REC_API u32 step_spark(CPU* c);
REC_API void end_spark(CPU* c);
REC_API void end_cloud(CPU* c);
// effects_clouds.cpp
REC_API u32 make_cloud(CPU* c);
REC_API u32 step_cloud(CPU* c);
// effects_small.cpp
REC_API u32 make_mark(CPU* c);
REC_API u32 make_burst(CPU* c);
REC_API u32 step_burst(CPU* c);
REC_API u32 make_edge_glow(CPU* c);
REC_API u32 make_glow(CPU* c);
REC_API u32 step_glow(CPU* c);
REC_API u32 make_piece(CPU* c);
REC_API u32 step_piece(CPU* c);
REC_API u32 make_bolt(CPU* c);
REC_API u32 step_bolt(CPU* c);
// effects_show.cpp
REC_API void show(CPU* c);
REC_API void show_hit(CPU* c);
REC_API void show_launch(CPU* c);
REC_API void show_end(CPU* c);
REC_API void show_smoke(CPU* c);
}
