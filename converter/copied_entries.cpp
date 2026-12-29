// copied_entries.cpp - the files of BUDDIES.DAT that the battles still read in the disc's own shape (models, moves, tables, words),
// each as it is. What our texts have (levels/) is left out: how a level's map is laid out, the rules, when crates fall.
#include "game_data.h"
#include "level_pictures.h"
#include "level_settings.h"
#include "parts.h"

namespace converter {
namespace {

std::vector<uint8_t> kept_of(uint32_t number, std::vector<uint8_t> entry) {
    if (game_data::is_level(number)) return level_pictures(entry);
    if (game_data::is_rules(number)) return {};
    if (game_data::has_settings_of_maps(number)) return settings_without_times(std::move(entry));
    return entry;
}

} // namespace

void copy_entries(BuddiesDat& archive, GameFiles& files) {
    for (uint32_t number = 0; number < archive.count(); number++)
        files.add(game_data::entry_name(number), kept_of(number, archive.entry(number)));
}

} // namespace converter
