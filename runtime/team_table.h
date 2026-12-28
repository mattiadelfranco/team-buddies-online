// team_table.h - where the battle keeps the record of each team (namespace team, game_records.h). The one place that
// knows: every other file asks team_at for a team by its number.
#pragma once
#include "game_records.h"
#include "region.h"

inline constexpr u32 TEAM_TABLE = ra(0x800BAC58u);
inline constexpr u32 TEAM_PLACES = 8;                // the teams first, then the level's groups of units
inline constexpr u32 TEAMS_BY_GAME = 4, MOST_TEAMS = 6;   // in a battle: the game's own four, or with the port's (six.cpp)

inline constexpr u32 team_at(u32 number) { return TEAM_TABLE + number * team::SIZE; }

// The place of a team in the table, which is its number
inline constexpr u32 place_of_team(u32 a_team) { return (a_team - TEAM_TABLE) / team::SIZE; }

inline constexpr bool is_a_team(u32 address) {
    return address >= TEAM_TABLE && place_of_team(address) < TEAM_PLACES && address == team_at(place_of_team(address));
}
