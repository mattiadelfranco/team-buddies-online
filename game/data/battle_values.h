// battle_values.h - the numbers a battle is balanced with, as text that is written by hand: in the folder values/ a file for each of the
// weapons, their shots, the vehicles, the units, the toys, the power-ups, the crates' recipes and the maps.
//
// Of a file:
//   # a remark, to the end of the line
//   [12]                      the record's number, from 0 on
//   ammunition 30             one of its numbers by its name; every one of them has to be there
// What the numbers are called and where the game reads them: battle_value_tables.cpp. The files of the game they go in: table_files.h.
#pragma once
#include "game/recompiled/rec.h"
#include <string>
#include <vector>

namespace battle_values {

void open();                                      // reads values/; a file that is missing or not as it should be ends the game
u64 hash();                                       // of the numbers, whatever the remarks: online, every player has to have the same

// Of a table by the name of its file, without its ending
size_t count(const std::string& table);
std::vector<u8> record(const std::string& table, size_t number);   // as the game reads it
std::vector<u8> records(const std::string& table);                 // all of them, one after the other

} // namespace battle_values
