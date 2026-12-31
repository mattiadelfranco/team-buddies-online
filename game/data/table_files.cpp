// table_files.cpp - see table_files.h
#include "table_files.h"
#include "archive.h"
#include "battle_values.h"
#include "level_texts.h"
#include "values_folder.h"
#include "game/battle/memory/game_records.h"
#include "shared/tbmap.h"
#include <map>

namespace table_files {
namespace {

std::map<u32, std::vector<u8>> s_files;               // by their numbers in the archive
table_texts::Battles s_battles;

// How many there are, then all of them
std::vector<u8> counted(const char* table) {
    text_file::File part;
    part.u32((u32)battle_values::count(table));
    part.add(battle_values::records(table));
    return std::move(part.bytes);
}

// The settings of all the maps: the records, then three tables of times which the maps' own texts fill
std::vector<u8> settings_of_maps() {
    text_file::File part = {counted("maps")};
    constexpr size_t TABLES = 3;
    part.nothing(TABLES * sizeof(u32));
    return level_texts::with_times(part.bytes);
}

// ---------------------------------------------------------------- the file that all battles share
// What the crates build on each of the maps, and then for each of the choices of toys, which the launcher tells from those by their names
void add_recipes(Bundle& parts) {
    constexpr u32 SHAPES = 6;
    for (u32 number = 0; number < battle_values::count("recipes"); number++) {
        text_file::File recipe;
        recipe.u32(SHAPES);
        recipe.add(battle_values::record("recipes", number));
        const bool is_choice = number >= setup::FIRST_TOYS;
        parts.push_back({(is_choice ? "TOYS_BT_" : "MAP_") + std::to_string(number) + ".BIN", std::move(recipe.bytes)});
    }
}

std::vector<u8> common_file() {
    using namespace values_folder;
    Bundle parts = {
        {"TOYS.BIN", counted("toys")},
        {"POWERUP.BIN", counted("powerups")},
        {"PERCEPT.BIN", made_of("senses.txt", table_texts::senses)},
        {"ATTITUDE.BIN", made_of("senses_of_time.txt", table_texts::senses)},
        {"ACTION.BIN", made_of("orders.txt", table_texts::orders)},
        {"STATICS.BIN", made_of("scenery.txt", table_texts::scenery)},
        {"WEAPONS.BIN", counted("weapons")},
    };
    parts.resize(archive::FIRST_RECIPE);              // the battle finds the recipes by their place
    add_recipes(parts);
    return tbmap::make_bind(parts);
}

void add_minds() {
    table_texts::Minds minds = values_folder::made_of("minds.txt", table_texts::minds);
    s_files[archive::BALL_MINDS] = tbmap::make_bind(minds.ball);
    for (const auto& [map, of_units] : minds.of_maps) s_files[archive::UNIT_NUMBERS + map] = tbmap::make_bind(of_units);
}

} // namespace

void open() {
    s_files.clear();
    s_files[archive::TABLES] = common_file();
    const std::vector<u8> maps = settings_of_maps();
    s_files[archive::MAP_SETTINGS] = tbmap::make_bind({{"LEVELS.BIN", maps}});
    s_files[archive::TYPES] = tbmap::make_bind({{"LEVELS.BIN", maps}, {"UNITS.BIN", counted("units")}, {"VEHICLES.BIN", counted("vehicles")},
                                                {"WEAPONS.BIN", counted("weapons")}, {"SHOTS.BIN", counted("shots")}});
    s_files[archive::FIRST_UNITS] = values_folder::made_of("first_units.txt", table_texts::first_units);
    add_minds();
    s_battles = values_folder::made_of("battles.txt", table_texts::battles);
}

bool are_in(u32 number) { return s_files.count(number) != 0; }
const std::vector<u8>& file(u32 number) { return s_files.at(number); }
const table_texts::Battles& battles() { return s_battles; }

} // namespace table_files
