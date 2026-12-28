// copied_entries.cpp - the files of BUDDIES.DAT that the battles still read in the disc's own shape (levels, models, moves, tables,
// scripts, words), each as it is.
#include "game_data.h"
#include "parts.h"

namespace converter {

void copy_entries(BuddiesDat& archive, GameFiles& files) {
    for (uint32_t number = 0; number < archive.count(); number++) files.add(game_data::entry_name(number), archive.entry(number));
}

} // namespace converter
