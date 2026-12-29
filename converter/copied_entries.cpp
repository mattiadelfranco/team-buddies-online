// copied_entries.cpp - the files of BUDDIES.DAT that the battles still read in the disc's own shape (levels, moves, tables, words),
// each as it is but for the models and the pictures in it: thing_measures.h. What our texts have (levels/) is left out: how a
// level's map is laid out, the rules, when crates fall. So are the banks of sounds: converted_sounds.cpp.
#include "game_data.h"
#include "level_pictures.h"
#include "level_settings.h"
#include "parts.h"
#include "thing_measures.h"

namespace converter {
namespace {

// What the battles have of one
std::vector<uint8_t> kept_of(uint32_t number, std::vector<uint8_t> entry) {
    constexpr uint32_t BALL = 3, TURNING_DISC = 1256;    // that of a Bomb Ball battle, and one that no battle shows
    if (number == BALL || number == TURNING_DISC) return measures_of_model(entry);
    if (game_data::is_level(number)) return with_measures(level_pictures(entry));
    if (game_data::is_rules(number) || game_data::is_bank_of_sounds(number)) return {};
    if (game_data::has_settings_of_maps(number)) entry = settings_without_times(std::move(entry));
    return with_measures(entry);
}

} // namespace

void copy_entries(BuddiesDat& archive, GameFiles& files) {
    for (uint32_t number = 0; number < archive.count(); number++)
        files.add(game_data::entry_name(number), kept_of(number, archive.entry(number)));
}

} // namespace converter
