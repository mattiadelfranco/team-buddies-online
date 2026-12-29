// battle_memory.h - which part of the game's memory a battle is in: what is kept before each step, to play it again
// (battle_replay.h).
#pragma once
#include "game/recompiled/rec.h"
#include <array>

struct MemoryPart { u32 from, bytes; };   // from: an offset in RAM

// The program with all that was taken for the battle; then the stack and the port's own memory
std::array<MemoryPart, 2> battle_memory();

// What is in neither: the space between the two, which ends where the stack's begins
MemoryPart memory_nobody_took();
