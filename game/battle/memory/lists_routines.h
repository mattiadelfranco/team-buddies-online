// lists_routines.h - the lists the things of a battle are kept in, who watches whom, what all things have.
#pragma once
#include "game/recompiled/rec.h"

// The lists the things of a battle are kept in, who watches whom, what all things have, the toys,
// and the models they are drawn as;
// its routines (game/battle/*/lists_*.cpp):
namespace lists {
void forget_rows(CPU* c);
void store_begin(CPU* c);
void store_trim(CPU* c);
void lay_out(CPU* c);
u32 take_place(CPU* c);
void give_back_place(CPU* c);
void chain_begin(CPU* c);
void chain_put_first(CPU* c);
void chain_take_out(CPU* c);
u32 watcher_begin(CPU* c);
void watcher_end(CPU* c);
void watcher_join_anew(CPU* c);
void watch(CPU* c);
void unwatch(CPU* c);
u32 watcher_has_number(CPU* c);
u32 watch_make_ready(CPU* c);
void watcher_join(CPU* c);
void watcher_leave(CPU* c);
void watcher_give_back_number(CPU* c);
void unwatch_all(CPU* c);
void unwatched_by_all(CPU* c);
void tell_watchers(CPU* c);
void watch_in_chains(CPU* c);
void unwatch_wholly(CPU* c);
void chain_drop_one(CPU* c);
void chain_drop(CPU* c);
void watch_begin_program(CPU* c);
void set_touched(CPU* c);
u32 thing_begin(CPU* c);
void thing_end(CPU* c);
void thing_leaves(CPU* c);
void toys_read(CPU* c);
u32 toy_numbered(CPU* c);
void toys_choose_icons(CPU* c);
void toys_share_icons(CPU* c);
u32 toy_find(CPU* c);
u32 models_read(CPU* c);
u32 model_add(CPU* c);
u32 model_find(CPU* c);
u32 model_named(CPU* c);
u32 model_number_named(CPU* c);
void models_make_row(CPU* c);
void models_fill_row(CPU* c);
void figures_make_ready(CPU* c);
u32 figure_new(CPU* c);
void figure_end(CPU* c);
void figure_set_model(CPU* c);
void figures_begin_program(CPU* c);
u32 poses_keep(CPU* c);
void bones_take_pose(CPU* c);
void pose_of_bone(CPU* c);
void bones_make_ready(CPU* c);
u32 bones_new(CPU* c);
void bones_end(CPU* c);
void bones_begin_program(CPU* c);
// lists_program.cpp
void sectors_begin_program(CPU* c);
void rounds_begin_program(CPU* c);
void teams_begin_program(CPU* c);
void units_begin_program(CPU* c);
void crates_begin_program(CPU* c);
void pads_begin_program(CPU* c);
void special_crates_begin_program(CPU* c);
void conditions_begin_program(CPU* c);
void sensors_begin_program(CPU* c);
void rules_begin_program(CPU* c);
void endings_begin_program(CPU* c);
}
