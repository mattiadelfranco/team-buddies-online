// match_pads.h - the pads of an online battle's turn, which the port gives the battle in the place of this machine's own
// (online_battle.h). In such a battle a turn can come again with other pads.
#pragma once
#include "rollback.h"

// At the fixed point (snapshot.h): the match's next turn is played with these. What they carry for the port is done first
// (player_commands_apply).
void put_match_pads(const StepPads& pads);
