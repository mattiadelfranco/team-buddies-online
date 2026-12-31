// match_pads.cpp - the pads of an online battle's turn (match_pads.h).
#include "match_pads.h"
#include "online_battle.h"
#include "game/battle/input/battle_pads.h"
#include "game/battle/teams/teams.h"
#include "game/platform/platform_common.h"
#include <algorithm>

void put_match_pads(const StepPads& step) {
    constexpr u8 STICK_AT_REST = 0x80;
    AllPads pads{};
    const int players = std::min<int>(setup::players(MATCH_SETUP), ROLLBACK_PLAYERS);
    for (PadState& pad : pads) pad.lx = pad.ly = pad.rx = pad.ry = STICK_AT_REST;
    for (int p = 0; p < players; p++) {
        const RollbackPad& own = step.pad[p];
        pads[p].connected = true;
        pads[p].buttons = own.buttons;
        pads[p].lx = own.left_x, pads[p].ly = own.left_y, pads[p].rx = own.right_x, pads[p].ry = own.right_y;
    }
    player_commands_apply(pads, OnlineBattle::FRAMES_A_STEP);
    put_battle_pads(pads, players);
}
