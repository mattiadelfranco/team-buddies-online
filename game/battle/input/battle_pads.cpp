// battle_pads.cpp - the pads of a battle (battle_pads.h).
//
// The game asked the console's drivers for them once a turn (SYS 80041614, and 80041838 for each pad), which had read them one
// or two pictures before. Here a row is what the player holds at that moment. The game told the drivers where the
// motors' strength is written, too; now it goes to the player's pad with each reading.
#include "battle_pads.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/teams/teams.h"
#include "shared/settings.h"

// The launcher's Offline Battle takes up to four players whatever the setting
bool pads_multitap() { return g_settings.multitap || launcher_solo() || (g_quick.on && g_quick.players > 2); }

namespace {

constexpr u8 STICK_LEAST = 0, STICK_AT_REST = 0x80, STICK_MOST = 0xFF;

u32 row_at(u32 number) { return PAD_ROWS + number * controller::SIZE; }

// Without the multitap the second player's pad is the first of port 2
u32 row_of(u32 player) {
    constexpr u32 PADS_OF_A_PORT = 4;
    return pads_multitap() ? player : player * PADS_OF_A_PORT;
}

// ---------------------------------------------------------------- a pad's row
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

// The motors' part of the row is not the pad's to say
void fill_row(u32 row, const PadState& pad) {
    const Stick stick = g_settings.analog_stick ? Stick{pad.lx, pad.ly} : Stick{STICK_AT_REST, STICK_AT_REST};
    const u16 held = pad.buttons | arrows_of(stick);
    const u16 held_before = controller::held(row);
    controller::held.set(row, held);
    controller::pressed.set(row, held & (u16)~held_before);
    controller::stick_x.set(row, pushed_by(held, PAD_LEFT, PAD_RIGHT, stick.x));
    controller::stick_y.set(row, pushed_by(held, PAD_UP, PAD_DOWN, stick.y));
}

void clear_row(u32 row) {
    for (u32 at = 0; at < controller::SIZE; at += 4) mem_write32(row + at, 0);
    controller::stick_x.set(row, STICK_AT_REST);
    controller::stick_y.set(row, STICK_AT_REST);
}

// ---------------------------------------------------------------- the motors
void run_motors_of_pads() {
    constexpr u8 FULL = 0xFF;                        // the small one only goes or stands still
    for (u32 player = 0; player < PAD_COUNT && row_of(player) < PAD_COUNT; player++) {
        const u32 row = row_at(row_of(player));
        g_pads[player].motor_small = controller::small_motor(row) ? FULL : 0;
        g_pads[player].motor_big = controller::big_motor(row);
    }
}

// ---------------------------------------------------------------- whose pad is in which row
void put_in_rows(AllPads& rows) {
    for (u32 player = 0; player < PAD_COUNT && row_of(player) < PAD_COUNT; player++) rows[row_of(player)] = g_pads[player];
}

}  // namespace

PadState pad_as_last_read(u32 player) {
    PadState pad{};
    pad.lx = pad.ly = pad.rx = pad.ry = STICK_AT_REST;
    if (row_of(player) >= PAD_COUNT) return pad;
    const u32 row = row_at(row_of(player));
    pad.buttons = controller::held(row);
    pad.lx = controller::stick_x(row);
    pad.ly = controller::stick_y(row);
    return pad;
}

u32 pad_of_player(u32 player) { return view::pad(view_link::view(view_link_at(player))); }

void read_battle_pads() {
    AllPads rows{};
    put_in_rows(rows);
    if (six_tests_play()) six_test_pads(rows);
    for (u32 i = 0; i < PAD_COUNT; i++) {
        if (rows[i].connected) fill_row(row_at(i), rows[i]);
        else clear_row(row_at(i));
    }
    run_motors_of_pads();
}

void put_battle_pads(const AllPads& pads, int players) {
    for (int player = 0; player < players; player++) fill_row(row_at(row_of((u32)player)), pads[player]);
    run_motors_of_pads();
}

int player_without_pad() {
    if (six_tests_play()) return NO_PLAYER;
    AllPads rows{};
    put_in_rows(rows);
    const u32 players = setup::players(MATCH_SETUP);
    for (u32 player = 0; player < players; player++)
        if (!rows[pad_of_player(player)].connected) return (int)player;
    return NO_PLAYER;
}

void motors_off() {
    for (u32 i = 0; i < PAD_COUNT; i++) {
        controller::small_motor.set(row_at(i), 0);
        controller::big_motor.set(row_at(i), 0);
    }
    run_motors_of_pads();
}
