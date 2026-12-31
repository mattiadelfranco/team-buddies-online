// battle_list.h - the battles there are to choose from, the game's and the custom levels'.
#pragma once
#include "game/data/table_texts.h"
#include "game/recompiled/rec.h"
#include <string>
#include <vector>

using BattleOffered = table_texts::Battle;

// The battles of the map with this number among the maps to choose from, the custom levels' after the game's; empty: none
std::vector<BattleOffered> battles_offered(u32 map);

// All of them as the launcher reads them (launcher/services/online.cpp), a line each: TBMAPS, TBTEXT, TBPACKS, TBBUDDIES, TBARMED.
std::string battle_list_lines();
