// disc_files.h - the files that a battle is loaded from, by the numbers that they had in the disc's archive (BUDDIES.DAT): levels, the
// models and pictures of the things, tables, rules. All of them are made of texts of ours: level_texts.h, model_texts.h, table_files.h.
// A custom level or a weapon set puts files of its own in the place of some: the game asks for them by the same numbers.
#pragma once
#include "game/battle/memory/battle_storage.h"
#include "game/recompiled/rec.h"
#include <vector>

void disc_files_open();                               // reads the texts; one that is missing or wrong ends the program
u64 disc_files_hash();                                // of all of them and our sounds together: online, every player has to have the same

bool disc_file(u32 number, std::vector<u8>& bytes);   // as our texts have it, whatever takes its place; false: no battle has such a file

// What the game is given for a number until it is restored
void replace_disc_file(u32 number, std::vector<u8> bytes);
void restore_disc_file(u32 number);
u32 disc_file_size(u32 number);                       // of what it is given, 0: there is none
std::vector<u8> game_file(u32 number);                // what it is given: that, or ours
u32 load_disc_file(u32 number, battle_storage::End end);   // into the game's memory -> where it is
