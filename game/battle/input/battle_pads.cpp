// battle_pads.cpp - the pads of a battle (battle_pads.h).
//
// The game asked the console's drivers for them once a turn (SYS 80041614, and 80041838 for each pad), which had read them one
// or two pictures before. Here a row is what the player holds at that moment. The game told the drivers where the
// motors' strength is written, too; now it goes to the player's pad with each reading.
#include "battle_pads.h"
#include "input_routines.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/teams/teams.h"
#include "shared/settings.h"

namespace {

// Of each pad, a byte: whether it is there, and what the battle has it for
const u32 PAD_USES = ra(0x8004A98Cu);
constexpr u8 IS_THERE = 1, IS_PLAYED = 4, IS_WAITED_FOR = 8;

// What the pause's screen, still the game's own, wants to know (ENG 800AE138). Of each pad, a byte: what the drivers made of
// it; START counts on one that is ready. And of the two ports, a byte: those with a multitap, to name a pad that is missing
const u32 PAD_STATES = ra(0x8004A994u);
constexpr u8 NO_PAD = 0, READY_WITH_ARROWS = 0x74, READY_WITH_STICKS = 0x77;
const u32 PORTS_WITH_FOUR = ra(0x8004CED0u);         // a bit for each port, and so many bits further up the same
constexpr u32 AS_IT_BEGAN = 4;                       // as it was when the battle began
constexpr u8 FIRST_PORT = 1, SECOND_PORT = 2;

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

// ---------------------------------------------------------------- who is there

u8 state_of(bool is_there) {
    if (!is_there) return NO_PAD;
    return g_settings.analog_stick ? READY_WITH_STICKS : READY_WITH_ARROWS;
}

// Notes whether the pad is there. -> whether the battle has to stop for it
bool note_pad(u32 number, bool is_there) {
    const u8 use = mem_read8(PAD_USES + number) & (u8)~IS_THERE;
    mem_write8(PAD_USES + number, is_there ? use | IS_THERE : use);
    mem_write8(PAD_STATES + number, state_of(is_there));
    if (use & IS_WAITED_FOR) return true;            // until the pause's screen has seen it
    return use & IS_PLAYED && !is_there;
}

u8 ports_with_four() {
    if (!pads_multitap()) return 0;
    const bool in_both = g_six && !six_mixed_teams();   // five and six players
    return in_both ? FIRST_PORT | SECOND_PORT : FIRST_PORT;
}

}  // namespace

void begin_battle_pads() {
    read_battle_pads();
    for (u32 i = 0; i < PAD_COUNT; i++) mem_write8(PAD_USES + i, mem_read8(PAD_USES + i) & IS_THERE);
    const u32 players = setup::players(MATCH_SETUP);
    for (u32 i = 0; i < players; i++) {
        const u32 pad = view::pad(view_link::view(view_link_at(i)));
        const u8 use = mem_read8(PAD_USES + pad);
        mem_write8(PAD_USES + pad, use | (use & IS_THERE || pad < players ? IS_PLAYED : IS_WAITED_FOR));
    }
    const u8 ports = ports_with_four();
    mem_write8(PORTS_WITH_FOUR, (u8)(ports << AS_IT_BEGAN | ports));
}

bool read_battle_pads() {
    AllPads in_rows{};
    for (u32 player = 0; player < PAD_COUNT && row_of(player) < PAD_COUNT; player++) in_rows[row_of(player)] = g_pads[player];
    if (g_six) six_test_pads(in_rows);
    bool has_to_stop = false;
    for (u32 i = 0; i < PAD_COUNT; i++) {
        if (in_rows[i].connected) fill_row(row_at(i), in_rows[i]);
        else clear_row(row_at(i));
        has_to_stop |= note_pad(i, in_rows[i].connected);
    }
    run_motors_of_pads();
    return has_to_stop;
}

void put_battle_pads(const AllPads& pads, int players) {
    for (int player = 0; player < players; player++) fill_row(row_at(row_of((u32)player)), pads[player]);
    run_motors_of_pads();
}

bool pad_is_played(u32 number) {
    constexpr u8 BOTH = IS_THERE | IS_PLAYED;
    return (mem_read8(PAD_USES + number) & BOTH) == BOTH;
}

void motors_off() {
    for (u32 i = 0; i < PAD_COUNT; i++) {
        controller::small_motor.set(row_at(i), 0);
        controller::big_motor.set(row_at(i), 0);
    }
    run_motors_of_pads();
}

// ---------------------------------------------------------------- still called by its address (recomp/battle_start.inc)
void battle_pads_begin(CPU*) { begin_battle_pads(); }                                         // SYS 80041BE4
