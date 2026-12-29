// level_texts.h - our texts of the game's maps and rules (levels/), beside the program: how a map is laid out, when crates fall there, what
// the rules of a battle are.
#pragma once
#include "game/recompiled/rec.h"
#include <vector>

namespace level_texts {

void open();                                          // reads all of the texts; one that is missing or wrong ends the program
u64 hash();                                           // of all of them: online, every player has to have the same

std::vector<u8> with_times(const std::vector<u8>& settings);   // the settings of the maps (table_files.h) with when crates and power-ups fall

// A file by its number in the disc's archive: whether it is a level or the rules of one, and what the texts make of it, a level with its
// things (model_texts.h)
bool are_in(u32 number);
std::vector<u8> whole_file(u32 number);

} // namespace level_texts
