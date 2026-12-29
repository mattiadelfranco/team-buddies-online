// lists_routines.h - the lists the things of a battle are kept in, who watches whom, what all things have.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// OURS_LISTS: the lists the things of a battle are kept in, who watches whom, what all things have, the toys,
// and the models they are drawn as;
// its routines (recomp/lists.inc, game/battle/*/lists_*.cpp):
namespace lists {
REC_API void forget_rows(CPU* c);
REC_API void store_begin(CPU* c);
REC_API void store_trim(CPU* c);
REC_API void lay_out(CPU* c);
REC_API u32 take_place(CPU* c);
REC_API void give_back_place(CPU* c);
REC_API void chain_begin(CPU* c);
REC_API void chain_put_first(CPU* c);
REC_API void chain_take_out(CPU* c);
REC_API u32 watcher_begin(CPU* c);
REC_API void watcher_end(CPU* c);
REC_API void watcher_join_anew(CPU* c);
REC_API void watch(CPU* c);
REC_API void unwatch(CPU* c);
REC_API u32 watcher_has_number(CPU* c);
REC_API u32 watch_make_ready(CPU* c);
REC_API void watcher_join(CPU* c);
REC_API void watcher_leave(CPU* c);
REC_API void watcher_give_back_number(CPU* c);
REC_API void unwatch_all(CPU* c);
REC_API void unwatched_by_all(CPU* c);
REC_API void tell_watchers(CPU* c);
REC_API void watch_in_chains(CPU* c);
REC_API void unwatch_wholly(CPU* c);
REC_API void chain_drop_one(CPU* c);
REC_API void chain_drop(CPU* c);
REC_API void watch_begin_program(CPU* c);
REC_API void set_touched(CPU* c);
REC_API u32 thing_begin(CPU* c);
REC_API void thing_end(CPU* c);
REC_API void thing_leaves(CPU* c);
REC_API void toys_read(CPU* c);
REC_API u32 toy_numbered(CPU* c);
REC_API void toys_choose_icons(CPU* c);
REC_API void toys_share_icons(CPU* c);
REC_API void toys_read_names(CPU* c);
REC_API void toy_tell_name(CPU* c);
REC_API u32 toy_find(CPU* c);
REC_API u32 models_read(CPU* c);
REC_API u32 model_copy(CPU* c);
REC_API u32 model_add(CPU* c);
REC_API u32 model_find(CPU* c);
REC_API u32 model_named(CPU* c);
REC_API u32 model_number_named(CPU* c);
REC_API void models_make_row(CPU* c);
REC_API void models_fill_row(CPU* c);
REC_API void model_change_colours(CPU* c);
REC_API void mesh_change_colours(CPU* c);
REC_API void figures_make_ready(CPU* c);
REC_API u32 figure_new(CPU* c);
REC_API void figure_end(CPU* c);
REC_API void figure_set_model(CPU* c);
REC_API void figures_begin_program(CPU* c);
REC_API u32 poses_keep(CPU* c);
REC_API void bones_take_pose(CPU* c);
REC_API void pose_of_bone(CPU* c);
REC_API void bones_make_ready(CPU* c);
REC_API u32 bones_new(CPU* c);
REC_API void bones_end(CPU* c);
REC_API void bones_begin_program(CPU* c);
// lists_program.cpp
REC_API void sectors_begin_program(CPU* c);
REC_API void rounds_begin_program(CPU* c);
REC_API void teams_begin_program(CPU* c);
REC_API void units_begin_program(CPU* c);
REC_API void crates_begin_program(CPU* c);
REC_API void pads_begin_program(CPU* c);
REC_API void special_crates_begin_program(CPU* c);
REC_API void conditions_begin_program(CPU* c);
REC_API void sensors_begin_program(CPU* c);
REC_API void rules_begin_program(CPU* c);
REC_API void endings_begin_program(CPU* c);
}
