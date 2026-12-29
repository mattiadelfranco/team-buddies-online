// battle_program.h - the program of the battles, from the console switched on (battle_program.cpp).
#pragma once
#include "game/recompiled/rec.h"

// Makes the machine ready, then waits for a battle, plays it and waits for the next, until the process ends or the machine
// starts again (SoftReset, psx.h). The game's executable is in the memory already (bios_boot)
[[noreturn]] void battle_program(CPU* c);

// A battle is in the memory, from its loading until it has been left: what lies there is the battle's
bool battle_is_loaded();
