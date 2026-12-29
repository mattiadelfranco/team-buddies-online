// disc_files.h - the files of the game's archive (BUDDIES.DAT on the disc), by their number there: levels, models, moves,
// scripts, texts. They are read from game_data/, which converter/ made from the player's disc as the game was prepared,
// and how a level's map is laid out, its rules and when crates fall there from our own texts (level_texts.h).
// A custom level or a weapon set puts files of its own in the place of some: the game asks for them by the same numbers.
#pragma once
#include "game/battle/memory/battle_storage.h"
#include "game/recompiled/rec.h"
#include <string>
#include <vector>

bool disc_files_open();                               // finds what is in game_data/; false when it is not there or another version's
u64 disc_files_hash();                                // of those the rules read, the texts and our sounds together: online, every player has to have the same

std::vector<u8> converted_file(const std::string& name);   // what the converter made, by its name there (converter/game_data.h)
std::string path_of_converted(const std::string& name);    // where that is, for what reads it piece by piece; "" when it is not there
bool disc_file(u32 number, std::vector<u8>& bytes);   // a file as the disc has it, but for the numbers of values/ (battle_values.h),
                                                      // whatever takes its place; false: no such file

// What the game is given for a number until it is restored
void replace_disc_file(u32 number, std::vector<u8> bytes);
void restore_disc_file(u32 number);
u32 disc_file_size(u32 number);
std::vector<u8> game_file(u32 number);                // what it is given: that, or the disc's
u32 load_disc_file(u32 number, battle_storage::End end);   // into the game's memory -> where it is
