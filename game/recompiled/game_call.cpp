// game_call.cpp - calling a routine of the game by its address (game_call.h), as the console's compiler did it: the first four
// arguments in registers, the others on the stack.
#include "game_call.h"

namespace {
constexpr u32 FIRST_ARGUMENT = 4, IN_REGISTERS = 4;   // the first of the registers for arguments, and how many they are
constexpr u32 ANSWER = 2, STACK = 29;                 // registers
constexpr u32 FRAME = 96;                             // what the routine called finds between the caller's stack and its own:
                                                      // room for twelve arguments, and for what the caller writes under its own
}

u32 call_game(CPU* c, u32 routine, std::initializer_list<u32> arguments) {
    const CPU before = *c;
    c->r[STACK] -= FRAME;
    for (u32 i = 0; i < IN_REGISTERS; i++) c->r[FIRST_ARGUMENT + i] = 0;
    u32 number = 0;
    for (const u32 argument : arguments) {
        if (number < IN_REGISTERS) c->r[FIRST_ARGUMENT + number] = argument;
        else mem_write32(c->r[STACK] + number * 4, argument);
        number++;
    }
    rt_call(c, routine);
    const u32 answer = c->r[ANSWER];
    *c = before;
    return answer;
}

u32 call_game(CPU* c, u32 routine, u32 first, u32 second, u32 third, u32 fourth) {
    return call_game(c, routine, {first, second, third, fourth});
}

u32 call_method(CPU* c, u32 routines, u32 number, u32 record, u32 first, u32 second, u32 third) {
    const u32 routine = routine_in(routines, number);
    if (!routine) return 0;
    const s32 begins = (s16)mem_read16(routines + number * 8);
    return call_game(c, routine, record + begins, first, second, third);
}
