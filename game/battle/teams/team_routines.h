// team_routines.h - a team's members, score and what the screen says of them.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// OURS_TEAMS: a team's members, score and what the screen says of them
// its routines (team_*.cpp, recomp/teams.inc):
REC_API void team_place_level_units(CPU* c);
REC_API void team_begin_battle(CPU* c);
REC_API void team_add_first_unit(CPU* c);
REC_API void team_take_pads(CPU* c);
REC_API void team_all_against_all(CPU* c);
REC_API void team_carry_out_order(CPU* c);
REC_API void team_begin(CPU* c);
REC_API void team_take_pad(CPU* c);
REC_API void team_set_pad(CPU* c);
REC_API void team_add_points(CPU* c);
REC_API u32 team_first();                             // -> the record of the first team (team_table.h)
REC_API u32 team_colour_in_game(u32 place);           // (where a colour is, or would be, in the game's table) -> it (shared/team_colours.h)
REC_API u32 team_make(CPU* c);
REC_API void team_make_all(CPU* c);
REC_API void team_give_unit(CPU* c);
REC_API u32 team_add_member(CPU* c);
REC_API u32 team_remove_member(CPU* c);
REC_API u32 team_add_enemy(CPU* c);
REC_API u32 team_remove_enemy(CPU* c);
REC_API u32 team_add_ally(CPU* c);
REC_API u32 team_first_member(CPU* c);
REC_API u32 team_next_member(CPU* c);
REC_API u32 team_member_place(CPU* c);
REC_API u32 team_unit_is_enemy(CPU* c);
REC_API u32 team_vehicle_is_enemy(CPU* c);
REC_API u32 team_base_is_enemy(CPU* c);
REC_API u32 team_unit_is_ally(CPU* c);
REC_API u32 team_vehicle_is_ally(CPU* c);
REC_API u32 team_base_is_ally(CPU* c);
REC_API u32 team_has_unit(CPU* c);
REC_API u32 team_has_vehicle(CPU* c);
REC_API u32 team_has_base(CPU* c);
REC_API void team_set_free_build(CPU* c);
REC_API u32 team_member_of_computer(CPU* c);
REC_API u32 team_member_of_player(CPU* c);
REC_API u32 team_member_in_view(CPU* c);
REC_API u32 team_member_bound_for(CPU* c);
REC_API void team_fill(CPU* c);
REC_API u32 team_first_of_its_group(CPU* c);
REC_API void team_count_death(CPU* c);
REC_API void team_count_wreck(CPU* c);
REC_API void team_count_up(CPU* c);
REC_API void team_count_order(CPU* c);
REC_API void team_give_awards(CPU* c);
REC_API void team_counts_begin(CPU* c);
REC_API void team_views_leave(CPU* c);
REC_API void team_views_step(CPU* c);
REC_API u32 team_in_the_lead(CPU* c);
REC_API void team_look_at_bonus_goals(CPU* c);
REC_API void team_gather_units(CPU* c);
REC_API void team_end_battle(CPU* c);
REC_API void team_show_winners(CPU* c);
REC_API void team_show_lost(CPU* c);
REC_API void team_play_end_music(CPU* c);
REC_API void team_see_the_winner(CPU* c);
REC_API void team_keep_progress(CPU* c);
REC_API void team_open(CPU* c);
REC_API void team_keep_result(CPU* c);
REC_API u32 team_no_player_left(CPU* c);
