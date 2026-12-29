// program_tables.cpp - the game's numbers that are inside its programs and in no file of data, as text: a file for each subject
// (game_data::numbers_name), in it a line for each table, its name and its numbers. Only what no one changes while a battle is
// played is here; the game reads the files into structures with the same names (game/data/numbers.h).
#include "disc_programs.h"
#include "game_data.h"
#include "parts.h"

namespace converter {
namespace {

enum Kind { S8, U8, S16, U16, S32, U32 };

struct Table {
    const char* name;
    uint32_t address;                             // in the console's memory, on SCES-02986
    Kind kind;
    uint32_t count;
};

struct Subject {
    const char* name;
    std::vector<Table> tables;
};

const std::vector<Subject> SUBJECTS = {
    {"minds", {
        {"senses_of_time", 0x8010E664, U16, 4},
        {"item_after", 0x800BC054, S8, 19},
        {"sounds_to_say", 0x8010E69C, U16, 18},
    }},
    {"crates", {
        {"pile_of_sides", 0x80118A84, S16, 43},
        {"sides_of_item", 0x80118ADC, U32, 19},
        {"sides_of_black", 0x80118B28, U32, 2},
        {"pile_of_black", 0x800B57F4, U8, 10},
    }},
    {"match", {
        {"beside_meeting", 0x80053470, S16, 3},
    }},
    {"models", {
        {"folders_with_dress", 0x800BD8C0, U16, 7},
        {"colour_of_flash", 0x800BCB74, U32, 5},
    }},
    {"vehicles", {
        {"frames_of_move", 0x80119858, U16, 22},
        {"walker_parts", 0x80119884, U16, 11},
        {"boss_parts", 0x801198A0, U32, 11},
        {"leg_points", 0x80119818, S16, 16},
        {"thrown_from", 0x800C7404, S16, 3},
        {"thrown_by", 0x800C740C, S16, 3},
        {"middle_of_aeroplane", 0x800C6EC4, S16, 3},
        {"middle_of_walker", 0x800C717C, S16, 3},
        {"middle_of_boss", 0x800C73FC, S16, 3},
        {"unshielded_sides", 0x800C7264, U16, 3},
        {"unshielded_middle", 0x800C726C, S16, 3},
    }},
    {"sounds", {
        {"group_of_weapon", 0x80047890, U8, 89},
        {"people_of_colour", 0x80047978, U8, 10},
    }},
    {"weapons", {
        {"sparks_from_boss", 0x800C7A58, S16, 3},
        {"sparks_to_boss", 0x800C7A60, S16, 3},
    }},
    {"buddies", {
        {"middle_of_body", 0x80051DB4, S16, 3},
        {"feet_down", 0x8005196C, U16, 9},
        {"colour_of_debris", 0x800B28F0, U32, 62},
        {"footings", 0x800BD918, U16, 44},
        {"surprises", 0x800B29F8, U8, 8},
    }},
    {"map", {
        {"sides_of_parted_body", 0x80053E24, U16, 3},
        {"middle_of_hidden_crate", 0x80053E2C, S16, 3},
        {"sun_towards", 0x800B57D8, S16, 3},
        {"sun_colour", 0x800B57D0, S16, 3},
        {"shade", 0x800B57E0, S16, 3},
    }},
    {"teams", {
        {"orders_of_four", 0x800B580C, U8, 96},
        {"orders_of_two", 0x800B586C, U8, 8},
    }},
    {"effects", {
        {"puffs", 0x800BC90C, U32, 60},
        {"flashes", 0x800BC8CC, U32, 12},
    }},
};

uint32_t bytes_of(Kind kind) { return kind <= U8 ? 1 : kind <= U16 ? 2 : 4; }

int64_t number_at(const uint8_t* at, Kind kind) {
    switch (kind) {
    case S8: return (int8_t)*at;
    case U8: return *at;
    case S16: return (int16_t)little_endian_16(at);
    case U16: return little_endian_16(at);
    case S32: return (int32_t)little_endian_32(at);
    case U32: return little_endian_32(at);
    }
    return 0;
}

std::string line_of(const DiscPrograms& programs, const Table& table) {
    const uint32_t each = bytes_of(table.kind);
    const uint8_t* const bytes = programs.bytes_at(table.address, each * table.count);
    std::string line = table.name;
    for (uint32_t i = 0; i < table.count; i++) line += " " + std::to_string(number_at(bytes + each * i, table.kind));
    return line + "\n";
}

} // namespace

void convert_program_tables(DiscImage& disc, GameFiles& files) {
    const DiscPrograms programs(disc);
    for (const Subject& subject : SUBJECTS) {
        std::string text;
        for (const Table& table : subject.tables) text += line_of(programs, table);
        files.add(game_data::numbers_name(subject.name), {text.begin(), text.end()});
    }
}

} // namespace converter
