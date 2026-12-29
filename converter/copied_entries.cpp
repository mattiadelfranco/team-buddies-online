// copied_entries.cpp - the files of BUDDIES.DAT that the battles still read in the disc's own shape (levels, moves, tables, scripts,
// words), each as it is but for the models and the pictures in it: thing_measures.h. Of a level only a part: level_pictures.h.
#include "game_data.h"
#include "level_pictures.h"
#include "parts.h"
#include "thing_measures.h"

namespace converter {

void copy_entries(BuddiesDat& archive, GameFiles& files) {
    for (uint32_t number = 0; number < archive.count(); number++) {
        const std::vector<uint8_t> entry = archive.entry(number);
        files.add(game_data::entry_name(number), with_measures(game_data::is_level(number) ? level_pictures(entry) : entry));
    }
}

} // namespace converter
