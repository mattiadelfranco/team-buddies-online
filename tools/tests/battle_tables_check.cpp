// battle_tables_check.cpp - game/data/table_texts.*: writes what the game makes of the texts in a folder into another, a file for each table
// (test_battle_tables.py).   battle_tables_check <folder of texts> <folder>
#include "../../game/data/table_texts.h"
#include <cstdio>
#include <fstream>
#include <iterator>

static std::string s_texts, s_made;

static std::string text_of(const std::string& name) {
    std::ifstream in(s_texts + "/" + name, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
static void write(const std::string& name, const table_texts::Bytes& bytes) {
    std::ofstream(s_made + "/" + name, std::ios::binary).write((const char*)bytes.data(), (std::streamsize)bytes.size());
}
static void write_parts(const std::string& name, const Bundle& parts) {
    for (size_t i = 0; i < parts.size(); i++) write(name + "." + std::to_string(i) + "." + parts[i].first, parts[i].second);
}

int main(int count, char** words) {
    if (count != 3) return 2;
    s_texts = words[1];
    s_made = words[2];
    try {
        write("senses", table_texts::senses(text_of("senses.txt")));
        write("orders", table_texts::orders(text_of("orders.txt")));
        write("scenery", table_texts::scenery(text_of("scenery.txt")));
        write("first_units", table_texts::first_units(text_of("first_units.txt")));
        const table_texts::Minds minds = table_texts::minds(text_of("minds.txt"));
        write_parts("ball", minds.ball);
        for (const auto& [map, of_units] : minds.of_maps) write_parts("map " + std::to_string(map), of_units);
        for (const auto& [map, battles] : table_texts::battles(text_of("battles.txt")))
            for (const table_texts::Battle& battle : battles) printf("%u %u %u %u\n", map, battle.record, battle.most_teams, battle.mission);
    } catch (const text_file::Error& error) {
        printf("%s\n", error.what());
        return 1;
    }
    return 0;
}
