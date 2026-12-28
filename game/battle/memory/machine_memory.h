// machine_memory.h - which part of the game's memory belongs to the battle, and which to the machine it is played on.
//
// The battle's is what its rules read and write. The machine's is what the picture, the sound and the libraries need to go
// on: where the next drawing command goes, how many vblanks there were, which numbers the HUD is still counting up. When
// steps of a battle are played again (battle_replay.h) the battle goes back and the machine does not.
#pragma once
#include "game/recompiled/rec.h"
#include <vector>

struct MemoryPart { u32 from, bytes; };   // from: an offset in RAM

// The battle's part, in order
std::vector<MemoryPart> battle_memory();

// What is in neither: the space between all that was taken for the battle and the stack, which begins where it ends
MemoryPart memory_nobody_took();
