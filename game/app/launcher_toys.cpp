// launcher_toys.cpp - see launcher_toys in launcher_files.h
#include "launcher_files.h"
#include "toy_facts.h"
#include "game/battle/buddies/species.h"
#include "game/battle/items/toy_names.h"
#include "game/battle/memory/game_records.h"
#include "game/console/psx.h"
#include "game/data/archive.h"
#include "game/data/battle_maps.h"
#include "game/data/bundles.h"
#include <iterator>

namespace {

constexpr size_t CHOICES = 25;

struct Lines { std::string choices, names; };        // of the disc's, without what stands before them; empty: not read

std::string choices_in(const Bundle& tables) {
    constexpr size_t PILES = 6, HEAD = 4;            // then 16 bits for each toy
    std::string line;
    size_t count = 0;
    for (const auto& [name, bytes] : tables) {
        if (name.find("_BT_") == std::string::npos || bytes.size() < HEAD + PILES * 4) continue;
        if (count++) line += "|";
        for (size_t i = 0; i < PILES * 2; i++)
            line += (i ? "," : "") + std::to_string(bytes[HEAD + 2 * i] | bytes[HEAD + 1 + 2 * i] << 8);
    }
    return count == CHOICES ? line : "";
}

// TOYS.BIN has a record for each toy: its kind, then which one of that kind. A Buddy that no crate can give goes as a
// power-up, which the launcher offers for no pile
char kind_to_offer(const std::vector<u8>& table, size_t at) {
    constexpr size_t NUMBER = 4;
    const bool gives_nobody = table[at] == toy::BUDDY && !species::is_buddy(table[at + NUMBER]);
    return (char)('0' + (gives_nobody ? toy::POWERUP : table[at]));
}

std::string names_with_kinds(const std::vector<u8>& table) {
    constexpr size_t HEAD = 4, RECORD = 12, TOYS = std::size(toys::NAMES);
    if (table.size() < HEAD + RECORD * TOYS) return "";
    std::string line;
    for (size_t toy = 0; toy < TOYS; toy++) line += (toy ? "|" : "") + std::string(1, kind_to_offer(table, HEAD + RECORD * toy)) + toys::NAMES[toy];
    return line;
}

Lines read_lines() {
    Bundle tables;
    if (!disc_bundle(archive::TABLES, "TOYS.BIN", tables)) return {};
    const Lines lines = {choices_in(tables), names_with_kinds(tables[0].second)};
    if (!lines.choices.empty() && !lines.names.empty()) return lines;
    plog("launcher: the toys do not read as it shows them\n");
    return {};
}

std::string toys_of_map(u32 row) {
    const tbmap::Map* const level = battle_maps::custom_level(row);
    if (!level || level->crates.empty()) return std::to_string(battle_maps::world_toys(row));
    std::string toys;
    for (const auto& [red, blue] : level->crates) toys += (toys.empty() ? "" : ",") + std::to_string(red) + "," + std::to_string(blue);
    return toys;
}

}  // namespace

std::string launcher_toys() {
    static const Lines disc = read_lines();
    if (disc.choices.empty()) return "";
    constexpr u32 ROWS_MOST = 64;                    // the launcher takes as many
    std::string line = "TBTOYS 1 " + disc.choices;
    for (u32 row = 0; row < ROWS_MOST && (row < battle_maps::first_custom_row() || battle_maps::custom_level(row)); row++)
        line += ";" + std::to_string(row) + ":" + toys_of_map(row);
    static const std::string facts = launcher_toy_facts();
    return line + "\nTBNAMES 1 " + disc.names + "\n" + facts;
}
