// team_table.h - where the battle keeps the record of each team (namespace team, game_records.h). The one place that
// knows: every other file asks team_at for a team by its number. The game had eight records of 228 bytes at
// 800BD14C; no routine a battle runs reads them any more.
#pragma once
#include "game_records.h"
#include "region.h"
#include "tbmap.h"

inline constexpr u32 TEAM_TABLE = PORT_RAM + 0xFC000;   // in memory of the port's own: up to 8 KB
inline constexpr u32 TEAMS_BY_GAME = 4, MOST_TEAMS = 6;   // in a battle: the game's own four, or with the port's (six.cpp)
// The teams first, then the level's groups of units: a place for all that a level is let through with
inline constexpr u32 TEAM_PLACES = MOST_TEAMS + tbmap::MOST_GROUPS;

static_assert(TEAM_PLACES * team::SIZE <= 0x2000);
static_assert(team::ALLY_PLACES >= TEAM_PLACES, "a team cannot know all the others: the game's lists do not look whether they are full");

// The level's groups of units come after the teams; in a battle of more than four teams they begin further on
inline u32 first_group() { return g_six ? MOST_TEAMS : TEAMS_BY_GAME; }

inline constexpr u32 team_at(u32 number) { return TEAM_TABLE + number * team::SIZE; }

// The place of a team in the table, which is its number
inline constexpr u32 place_of_team(u32 a_team) { return (a_team - TEAM_TABLE) / team::SIZE; }

inline constexpr bool is_a_team(u32 address) {
    return address >= TEAM_TABLE && place_of_team(address) < TEAM_PLACES && address == team_at(place_of_team(address));
}
