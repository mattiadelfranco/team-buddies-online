// battle_list.h - the battles there are to choose from, as the disc and the custom levels have them.
#pragma once
#include "game/recompiled/rec.h"
#include <string>
#include <vector>

struct BattleOffered {
    u32 most_teams;     // the bases its map has
    u32 record;         // its type, by the number the game has for it (tbmap::BattleType)
    u32 mission;        // the script with its rules, by its number on the disc
};

// The battles of the map with this number among the maps to choose from, the custom levels' after the game's; empty: none
std::vector<BattleOffered> battles_offered(u32 map);

// All of them as the launcher reads them (launcher/services/online.cpp), a line each: TBMAPS, TBTEXT, TBPACKS, TBBUDDIES, TBARMED.
// Empty when the disc does not read as expected
std::string battle_list_lines();
