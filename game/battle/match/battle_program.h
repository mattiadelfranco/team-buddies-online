// battle_program.h - the program of the battles, from an empty memory (battle_program.cpp).
#pragma once
#include "game/recompiled/rec.h"
#include <vector>

// Fills the empty memory, then waits for a battle, plays it and waits for the next, until the process ends or the game starts
// again (SoftReset, psx.h). The executable is the file the disc starts with, at least its first part
[[noreturn]] void battle_program(CPU* c, const std::vector<u8>& executable);

// A battle is in the memory, from its loading until it has been left: what lies there is the battle's
bool battle_is_loaded();
