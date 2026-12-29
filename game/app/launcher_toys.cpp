// launcher_toys.cpp - see launcher_toys in launcher_files.h
#include "launcher_files.h"
#include "game/console/psx.h"
#include "game/data/archive.h"
#include "game/data/battle_maps.h"
#include "game/data/bundles.h"
#include "game/data/disc_files.h"

namespace {

constexpr size_t CHOICES = 25, TOYS = 180;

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

// The names are a line each, "_C<name>", '#' a comment; TOYS.BIN has a record for each toy, its kind first
std::string names_in(const std::vector<u8>& text, const std::vector<u8>& toys) {
    constexpr size_t HEAD = 4, RECORD = 12;
    std::string line, name;
    size_t count = 0;
    for (size_t i = 0; i <= text.size() && count < TOYS; i++) {
        const char letter = i < text.size() ? (char)text[i] : '\n';
        if (letter != '\n') {
            if (letter >= ' ' && letter <= '~' && letter != '|') name += letter;
            continue;
        }
        if (name.compare(0, 2, "_C") == 0) name.erase(0, 2);
        if (!name.empty() && name[0] != '#' && toys.size() >= HEAD + RECORD * (count + 1)) {
            line += (count ? "|" : "") + std::to_string(toys[HEAD + RECORD * count]) + name;
            count++;
        }
        name.clear();
    }
    return count == TOYS ? line : "";
}

Lines read_lines() {
    std::vector<u8> text;
    Bundle tables;
    if (!disc_bundle(archive::TABLES, "TOYS.BIN", tables) || !disc_file(archive::TOY_NAMES, text)) return {};
    const Lines lines = {choices_in(tables), names_in(text, tables[0].second)};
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
    return line + "\nTBNAMES 1 " + disc.names;
}
