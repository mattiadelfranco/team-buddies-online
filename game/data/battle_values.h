// battle_values.h - the numbers a battle is balanced with, as text that is written by hand: the folder values/, which goes beside the game,
// a file for each of the weapons, their shots, the vehicles, the units, the toys, the power-ups and the crates' recipes.
//
// Where a file is there its numbers take the place of the disc's; where it is not the disc's stay. Of a file:
//   # a remark, to the end of the line
//   [12]                      the record's number, from 0 on
//   ammunition 30             one of its numbers by its name; every one of them has to be there
// The first are written from the player's own disc with TB_WRITE_VALUES=folder, with a remark for what each number means.
// What the numbers are called and where the disc has them: battle_value_tables.cpp.
#pragma once
#include "game/recompiled/rec.h"
#include <string>
#include <vector>

namespace battle_values {

void open();                                      // reads what is in values/; one that is not as it should be ends the game
u64 hash();                                       // of all that was read, 0 nothing: online, every player has to have the same
void put_in(u32 file_number, std::vector<u8>& file);   // its numbers over those of a file of the disc that has some of them
bool write(const std::string& folder);            // the numbers the game has now, a file for each table

} // namespace battle_values
