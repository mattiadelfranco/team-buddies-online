// battle_options.h - what the players chose in the battle's menu (BattleOptions), where the rules, the sounds and the cameras
// look for it: the record `options` of the game's memory.
#pragma once
#include "shared/settings.h"

void put_usual_options_in_memory();                   // as they are where the players have chosen nothing yet
void put_options_in_memory(const BattleOptions& chosen);
