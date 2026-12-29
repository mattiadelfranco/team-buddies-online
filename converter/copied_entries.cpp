// copied_entries.cpp - the files of BUDDIES.DAT that the battles still read in the disc's own shape (levels, moves, tables, words),
// each as it is but for the models and the pictures in it: thing_measures.h. What our texts have (levels/, values/) is left out: how a
// level's map is laid out and what its ground shows, the rules, the tables. So is what only the story and the disc's menus show.
#include "game_data.h"
#include "level_things.h"
#include "parts.h"
#include "thing_measures.h"
#include <algorithm>
#include <iterator>

namespace converter {
namespace {

// The story's screens and those of the loading, in three languages, and what the menus have: pictures, words, sounds. A battle opens
// none of them. The launcher shows the English loading pictures as the maps' covers, so those stay
bool is_of_menus(uint32_t number) {
    constexpr struct { uint32_t first, last; } THEIRS[] = {{10, 10}, {12, 12}, {613, 663}, {684, 953}, {1254, 1268}};
    return std::any_of(std::begin(THEIRS), std::end(THEIRS), [number](const auto& row) { return row.first <= number && number <= row.last; });
}

// What things there are, how the computer decides, who begins where: texts of ours, in values/
bool is_of_tables(uint32_t number) { return number == 4 || (954 <= number && number <= 1004); }

// What the battles have of one
std::vector<uint8_t> kept_of(uint32_t number, std::vector<uint8_t> entry) {
    constexpr uint32_t BALL = 3;                         // that of a Bomb Ball battle: a model with no others around it
    if (number == BALL) return measures_of_model(entry);
    if (game_data::is_level(number)) return with_measures(level_things(entry));
    if (game_data::is_rules(number) || is_of_tables(number) || is_of_menus(number)) return {};
    return with_measures(entry);
}

} // namespace

void copy_entries(BuddiesDat& archive, GameFiles& files) {
    for (uint32_t number = 0; number < archive.count(); number++)
        files.add(game_data::entry_name(number), kept_of(number, archive.entry(number)));
}

} // namespace converter
