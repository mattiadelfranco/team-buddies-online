// tutorial_step.cpp - the rewrite's tutorial family: a step of the lesson. The text and the ring are drawn, and the script goes
// on until a command has to wait.
#include "tutorial.h"

namespace tutorial {

u32 call_with(CPU* c, u32 routine, std::initializer_list<u32> arguments) {
    constexpr u32 IN_REGISTERS = 4, FIRST_REGISTER = 4;
    const u32 bytes = (u32)arguments.size() * 4;
    const StackRoom room(c, bytes > STACK_FOR_CALL ? bytes : STACK_FOR_CALL);
    u32 which = 0;
    for (const u32 argument : arguments) {
        if (which < IN_REGISTERS) c->r[FIRST_REGISTER + which] = argument;
        else mem_write32(room.address() + which * 4, argument);
        which++;
    }
    rt_call(c, routine);
    return c->r[2];
}

namespace {

const u32 PLAYING_TEAMS = ra(0x800BE814u);           // how many teams have points
const u32 ROUTINE_STAND_STILL = ra(0x8011B1BCu), ROUTINE_RUN_ON = ra(0x8011B1FCu);   // (): the battle does, its sounds too

// The player's side cannot be hurt
void protect_side(u32 buddy) {
    for_each_unit([buddy](u32 one) {
        const u32 flags = unit::state_flags(one);
        unit::state_flags.set(one, unit::team(one) == unit::team(buddy) ? flags | unit::UNHARMED : flags & ~unit::UNHARMED);
    });
}

void run_clock() {
    const s32 left = lesson::steps_left(LESSON);
    if (left > 0) lesson::steps_left.set(LESSON, left - 1);
}

// -> false: the lesson is over
bool carry_on(CPU* c, Turn& turn) {
    while (!turn.stands_still && !turn.waits) {
        const Outcome outcome = carry_out(c, turn);
        if (outcome == LESSON_OVER) return false;
        if (!turn.waits) next_command(c);
        if (outcome == ENOUGH) break;
    }
    return true;
}

void take_step(CPU* c, bool stood_still) {
    constexpr u32 TEAMS_OF_LESSON = 2;
    mem_write32(PLAYING_TEAMS, TEAMS_OF_LESSON);
    const u32 buddy = player_buddy();
    if (!buddy || kind_of(c, buddy) != KIND_UNIT) return;
    protect_side(buddy);
    if (!stood_still) run_clock();
    const bool goes_on = show_text(c, stood_still);
    draw_ring(c, buddy);
    Turn turn{buddy, stood_still && !goes_on};
    if (carry_on(c, turn) && turn.stands_still != stood_still) call_game(c, turn.stands_still ? ROUTINE_STAND_STILL : ROUTINE_RUN_ON);
}

}  // namespace

// TUTO 8011C468 (1: the battle stands still for the player to read): a step of the lesson
void step(CPU* c) {
    const bool stands_still = c->r[4] != 0;
    hd_word_place(HD_AT_SCREEN, 0);                  // the port's: the words drawn from here on belong to the whole screen
    take_step(c, stands_still);
    hd_word_screen_end(c);
}

}  // namespace tutorial
