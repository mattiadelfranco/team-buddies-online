// battle_program.h - the program of the battles, from an empty memory (battle_program.cpp).
#pragma once
#include "game/recompiled/rec.h"

// Fills the empty memory, then waits for a battle, plays it and waits for the next, until the process ends or the game starts
// again (SoftReset, psx.h)
[[noreturn]] void battle_program(CPU* c);

// A battle is in the memory, from its loading until it has been left: what lies there is the battle's
bool battle_is_loaded();
