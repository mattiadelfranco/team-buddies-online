// disc_files.h - the files of the game's archive (BUDDIES.DAT on the disc), by their number there: levels, models, moves,
// scripts, texts. They are read from game_data/, which converter/ made from the player's disc as the game was prepared.
// A custom level or a weapon set puts files of its own in the place of some: the game asks for them by the same numbers.
#pragma once
#include "game/battle/memory/battle_storage.h"
#include "game/recompiled/rec.h"
#include <vector>

bool disc_files_open();                               // finds what is in game_data/; false when it is not there or another version's
u64 disc_files_hash();                                // of all of them together: online, every player has to have the same

bool disc_file(u32 number, std::vector<u8>& bytes);   // a file as the disc has it, whatever takes its place; false: no such file

// What the game is given for a number until it is restored
void replace_disc_file(u32 number, std::vector<u8> bytes);
void restore_disc_file(u32 number);
u32 disc_file_size(u32 number);
u32 load_disc_file(u32 number, battle_storage::End end);   // into the game's memory -> where it is
