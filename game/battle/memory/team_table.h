// team_table.h - where the battle keeps the record of each team (namespace team, game_records.h). The one place that
// knows: every other file asks team_at for a team by its number. The game had eight records of 228 bytes at
// 800BD14C; no routine a battle runs reads them any more.
#pragma once
#include "game_records.h"
#include "game/recompiled/region.h"
#include "shared/tbmap.h"

inline constexpr u32 TEAM_TABLE = PORT_RAM + 0xFC000;   // in memory of the port's own: up to 8 KB
inline constexpr u32 TEAMS_BY_GAME = 4, MOST_TEAMS = tbmap::MOST_TEAMS;   // in a battle: the game's own four, or the port's
inline constexpr u32 MOST_PLAYERS = 6;                  // of those, the ones a person can play, with a view and a pad
// The teams have the first places. Behind them, whatever their number, are the level's groups of units (farmers,
// animals, Capture's prisoners ...), each of which is a team too: a place for all that a level is let through with
inline constexpr u32 FIRST_GROUP = MOST_TEAMS, TEAM_PLACES = FIRST_GROUP + tbmap::MOST_GROUPS;

// What is counted for each team (namespace team_count). The game had four of these records, for four teams, at 800BC060
inline constexpr u32 TEAM_COUNTS = PORT_RAM + 0xFB000;
inline constexpr u32 counts_of(u32 number) { return TEAM_COUNTS + number * team_count::SIZE; }

static_assert(team_count::TEAMS == MOST_TEAMS, "a team counts the Buddies it killed of each team");
static_assert(counts_of(MOST_TEAMS) <= TEAM_TABLE);
static_assert(TEAM_PLACES * team::SIZE <= 0x2000);
static_assert(team::ALLY_PLACES >= TEAM_PLACES, "a team cannot know all the others: the game's lists do not look whether they are full");

inline constexpr u32 team_at(u32 number) { return TEAM_TABLE + number * team::SIZE; }

// The place of a team in the table, which is its number
inline constexpr u32 place_of_team(u32 a_team) { return (a_team - TEAM_TABLE) / team::SIZE; }

inline constexpr bool is_a_team(u32 address) {
    return address >= TEAM_TABLE && place_of_team(address) < TEAM_PLACES && address == team_at(place_of_team(address));
}
