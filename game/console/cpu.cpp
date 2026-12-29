// cpu.cpp - what is left of the console's processor: the registers that the routines of a battle still get their arguments in when
// the tests call them as the game did, and the stack (game/battle/memory/stack_room.h).
#include "psx.h"
#include "game/online/snapshot.h"

CPU g_cpu;

void cpu_reset() { g_cpu = {}; }

// snapshot.h: the registers
void cpu_snap(Snap& s) {
    s.section("CPU ");
    s.value(g_cpu);
}
