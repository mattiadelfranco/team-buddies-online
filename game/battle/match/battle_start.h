// battle_start.h - a battle begins without the game's menus (battle_start.cpp): what the battles of this PC and those of an
// online session have in common.
#pragma once
#include "battle_setup.h"
#include "game/console/psx.h"

constexpr int TEAMS_IN_RECORD = 4;                   // the record of a battle has these; six.cpp adds the others
constexpr int TEAMS_AT_MOST = tbmap::MOST_TEAMS;

int most_teams_of(int map, int type);                // the bases that map has in a battle of that type, 0: it has none
// The computer teams of a battle with so many players: of those it asks for, as many as its map has bases left.
// battle_places::TOO_MANY: the players themselves are more than its bases, and it can't start
int computers_beside(int players, const BattleSetup& battle);

// The battle that comes next, of `players` players and its computer teams. `record` are the first four, the players' first
void write_next_battle(const BattleSetup& battle, int players, const std::vector<BattleTeam>& record);

// The teams of `players` players and of `computers`, each with a colour of its own. A player has the colour of the last time
std::vector<BattleTeam> teams_of(int players, int computers, const tbmap::TeamStars& stars);

// Both wait for the next battle, then write it where its loading finds it (battle::wait_for_next, battle.h):
void session_battle_start();                         // in a session: waits for the battle of its host, then writes it
void offline_battle_start();                         // on this PC: waits for the battle asked for (game/app/offline_battle.cpp)
