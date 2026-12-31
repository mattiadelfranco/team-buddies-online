// effect_routines.h - smoke, sparks, flashes, craters, bolts.
#pragma once
#include "game/recompiled/rec.h"

// What is seen of a battle beside its things: smoke, sparks, flashes, craters, bolts
namespace effects {
// effects_lists.cpp
void prepare(CPU* c);
u32 lay_out_lists(CPU* c);
u32 take_memory(CPU* c);
void lay_out_sources(CPU* c);
u32 new_effect(CPU* c);
u32 new_source(CPU* c);
u32 new_small_effect(CPU* c);
void free_effect(CPU* c);
void free_small_effect(CPU* c);
void end_small_effect(CPU* c);
void step_all(CPU* c);
void stop_steam_sounds(CPU* c);
void begin_steam_sounds(CPU* c);
// effects_steam.cpp
void step_source(CPU* c);
u32 read_source(CPU* c);
void begin_steam_sound(CPU* c);
void stop_steam_sound(CPU* c);
// effects_kinds.cpp
u32 make_puff(CPU* c);
u32 step_puff(CPU* c);
void end_puff(CPU* c);
u32 make_flash(CPU* c);
u32 step_flash(CPU* c);
void end_flash(CPU* c);
u32 make_feather(CPU* c);
u32 step_feather(CPU* c);
void end_feather(CPU* c);
u32 make_spark(CPU* c);
u32 step_spark(CPU* c);
void end_spark(CPU* c);
void end_cloud(CPU* c);
// effects_clouds.cpp
u32 make_cloud(CPU* c);
u32 step_cloud(CPU* c);
// effects_small.cpp
u32 make_mark(CPU* c);
u32 make_burst(CPU* c);
u32 step_burst(CPU* c);
u32 make_edge_glow(CPU* c);
u32 make_glow(CPU* c);
u32 step_glow(CPU* c);
u32 make_piece(CPU* c);
u32 step_piece(CPU* c);
u32 make_bolt(CPU* c);
u32 step_bolt(CPU* c);
// effects_show.cpp
void show(CPU* c);
void show_hit(CPU* c);
void show_launch(CPU* c);
void show_end(CPU* c);
void show_smoke(CPU* c);
}
