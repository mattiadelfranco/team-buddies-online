// table_files.h - the files of the game's archive (disc_files.h) with the tables of the battles: what things there are, how the computer
// decides, who begins where. They are put together from texts of ours, those of values/ and the times of levels/.
#pragma once
#include "game/recompiled/rec.h"
#include "table_texts.h"
#include <vector>

namespace table_files {

void open();                                          // reads the texts; one that is missing or wrong ends the program
bool are_in(u32 number);                              // is it one of those files?
const std::vector<u8>& file(u32 number);
const table_texts::Battles& battles();                // which battles each map has

} // namespace table_files
