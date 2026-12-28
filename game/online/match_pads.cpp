// match_pads.cpp - an online battle's pads, put where the game looks for them (match_pads.h).
//
// The game reads the console's pads once a turn (SYS 80041614, and 80041838 for each). In an online battle that is played
// by steps it does not (match_turn.cpp): a turn can come again with other pads. What follows does the same to the rows.
#include "match_pads.h"
#include "game/battle/memory/game_records.h"
#include "online_battle.h"
#include "game/platform/platform_common.h"
#include "game/console/psx.h"
#include "game/battle/teams/teams.h"
#include <algorithm>

namespace {

// What each pad is, a byte each. It stays as it was when the battle began, which is the same on every machine
const u32 PAD_STATUS = ra(0x8004A994u);
constexpr u8 KIND = 0x0F, KIND_WITH_STICKS = 7, STICK_IS_ARROWS_TOO = 0x20;

constexpr u8 STICK_LEAST = 0, STICK_AT_REST = 0x80, STICK_MOST = 0xFF;

struct Stick { u8 x, y; };

// The arrows that the left stick stands for once it is pushed far enough
u16 arrows_of(Stick stick) {
    constexpr u8 FAR_BACK = 48, FAR_ON = 209;
    u16 arrows = 0;
    if (stick.x < FAR_BACK) arrows |= PAD_LEFT;
    if (stick.x >= FAR_ON) arrows |= PAD_RIGHT;
    if (stick.y < FAR_BACK) arrows |= PAD_UP;
    if (stick.y >= FAR_ON) arrows |= PAD_DOWN;
    return arrows;
}

// Where the stick is along one line: all the way with an arrow of that line, else where it was pushed
u8 pushed_by(u16 buttons, u16 arrow_back, u16 arrow_on, u8 pushed) {
    if (buttons & arrow_back) return STICK_LEAST;
    return buttons & arrow_on ? STICK_MOST : pushed;
}

// SYS 80041838, for a pad that is there. The motors' part of the row is not the pad's to say
void fill_row(u32 number, const PadState& pad) {
    const u32 row = PAD_ROWS + number * controller::SIZE;
    const u8 status = mem_read8(PAD_STATUS + number);
    const bool has_sticks = (status & KIND) == KIND_WITH_STICKS;
    const Stick stick = has_sticks ? Stick{pad.lx, pad.ly} : Stick{STICK_AT_REST, STICK_AT_REST};
    u16 held = pad.buttons;
    if (has_sticks && status & STICK_IS_ARROWS_TOO) held |= arrows_of(stick);
    const u16 held_before = controller::held(row);
    controller::held.set(row, held);
    controller::pressed.set(row, held & (u16)~held_before);
    controller::stick_x.set(row, pushed_by(held, PAD_LEFT, PAD_RIGHT, stick.x));
    controller::stick_y.set(row, pushed_by(held, PAD_UP, PAD_DOWN, stick.y));
}

// Without the multitap the second player's pad is the first of port 2
u32 row_of(int player) {
    constexpr u32 PADS_OF_A_PORT = 4;
    return pads_multitap() ? (u32)player : (u32)player * PADS_OF_A_PORT;
}

}  // namespace

void put_match_pads(const StepPads& step) {
    AllPads pads;
    const int players = std::min<int>(setup::players(MATCH_SETUP), ROLLBACK_PLAYERS);
    for (u32 i = 0; i < PAD_COUNT; i++) {
        pads[i] = PadState{};
        pads[i].connected = (int)i < players;
        pads[i].lx = pads[i].ly = pads[i].rx = pads[i].ry = STICK_AT_REST;
    }
    for (int p = 0; p < players; p++) {
        const RollbackPad& own = step.pad[p];
        pads[p].buttons = own.buttons;
        pads[p].lx = own.left_x, pads[p].ly = own.left_y, pads[p].rx = own.right_x, pads[p].ry = own.right_y;
    }
    player_commands_apply(pads, OnlineBattle::FRAMES_A_STEP);
    for (int p = 0; p < players; p++) fill_row(row_of(p), pads[p]);
}
