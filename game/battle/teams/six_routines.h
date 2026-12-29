// six_routines.h - more teams, more players and more Buddies than the game had.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

REC_API bool unit_pools_full(u32 type);   // ENG 8006D3C8: no place for one more placed unit of this type (it is left out, as when a pool is full)
bool placed_units_full(u32 type);   // the same, for one that a rule sends

// more than four players (six.cpp); called from the recompiler's patches (recomp.cpp: k_patches), only with g_six on
REC_API extern bool g_six;
REC_API void six_session(int players);
REC_API bool six_hill_level();   // Battle Hill online with 3 or 4 teams (s_small): the added bases' hooks run with these too
REC_API bool six_hill();
void six_more_land(CPU* c);   // the grids of a level with more land, or laid out anew, and what the game works out of them
REC_API void six_objects(u32 names, u32 models);
u32 six_added_scenery(u32 number);
REC_API void six_ground();
struct BaseThings { u32 house, sign; };
BaseThings six_house(u32 base, BaseThings found);   // the house and the flag pole of a base that was added or laid out anew; else those found
u32 six_bases(u32 map_list);             // the map's list of bases -> one with a base for every team
REC_API void six_house(CPU* c);
REC_API void six_bases(CPU* c);
REC_API u32 six_zones(u32 list);
struct CrateRows { u32 count, first, table; };   // so many rows of a table from that one on, one for each drop zone
CrateRows six_crate_rows(CrateRows of_map);   // the battle type's crate settings, with rows for the added zones
REC_API void six_crates(CPU* c);
REC_API void six_before_spawn();         // the setup says how many teams there are, and their colours
u32 six_first_units(u32 of_level, u32 row);   // the level's first units for so many teams -> a table whose only row has a slot for every team
REC_API void six_spawn(CPU* c);
REC_API void six_humans();               // the match is one of all the session's players
void six_pad_index();                    // which pad each player reads
REC_API void six_pad_index(CPU* c);
REC_API void six_pads();
REC_API u32 six_options(u32 player);
REC_API void six_options_init();
REC_API void six_camera_all(u32 mode);
REC_API void six_motors_off();
// the most buddies a team can have in this battle, 4 as in the game to 12 (tbmap.h, MOST_MEMBERS; six.cpp)
REC_API extern s32 g_team_max;
REC_API void team_max_battle(u32 begins);
inline bool team_has_room(u32 members) { return members < (u32)g_team_max; }
// what the minds of a team's buddies (a computer's, and a player's own that build by themselves) are told of its size. The
// game's weights are for 4: from 3 on building comes last, who guards in a vehicle never returns to it, and a weapon nobody
// finishes stays ordered; at 4 it ends. So with a larger limit a team of 3 or more hears 1, the size that builds most, until it
// is full. With 4 it is the game's own number
// ENG 8005B54C: the strength stars of the team whose buddy is hit. The game keeps those of four teams, with other things
// after them (own: what it read there); the others have theirs here (battle_start.cpp)
const u32 TEAMS_WITH_STARS = 4, TEAMS_BESIDE_THOSE = 8;   // in the battle's record, and after them (tbmap.h, MOST_TEAMS)
REC_API extern u8 g_more_stars[TEAMS_BESIDE_THOSE];
inline u32 team_stars(u32 team, u32 own) {
    return team < TEAMS_WITH_STARS ? own : team < TEAMS_WITH_STARS + TEAMS_BESIDE_THOSE ? g_more_stars[team - TEAMS_WITH_STARS] : 0;
}
inline u32 team_known(u32 n) { return g_team_max == 4 || n < 3 ? n : n < (u32)g_team_max ? 1 : 4; }
// the battle has the extended limits (BattleSetup.more): the lists below are the long ones on any map. Set in the menus on every
// machine in the same frame, and by nothing until the next menus: never in the story
REC_API extern s32 g_battle_more;

bool six_not_over(CPU* c, u32 objective);   // a Death Match goes on: more than one team is left
REC_API bool six_not_over(CPU* c);

REC_API bool six_match_step();
REC_API u32 six_view();

// online, every battle: the teams' bases in a drawn order (six.cpp); called from the recompiler's patches only while
// netplay_active() or pack_fixed_starts()
REC_API u32 bases_online(u32 of_game);   // the order the game drew, 0 none -> the one that counts: a byte for each team, or 0
REC_API void bases_online_end();
