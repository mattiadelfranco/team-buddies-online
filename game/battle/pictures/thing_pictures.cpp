// thing_pictures.cpp - see thing_pictures.h
#include "thing_pictures.h"
#include "game/battle/memory/game_records.h"
#include "game/console/psx.h"
#include "game/recompiled/game_call.h"
#include "game/recompiled/region.h"
#include <algorithm>
#include <map>
#include <unordered_map>
#include <vector>

namespace thing_pictures {
namespace {

std::vector<Picture> all;
std::map<std::string, Number> by_name;
std::unordered_map<u32, Row> rows;
u32 battles = 0;

void mark_see_through(std::vector<u16>& colours, SeeThrough see_through) {
    constexpr u16 SEEN_THROUGH = 0x8000, BLACK = 0;
    if (see_through == SeeThrough::AS_IN_FILE) return;
    for (u16& colour : colours)
        if (see_through == SeeThrough::EVERY_COLOUR || colour != BLACK) colour |= SEEN_THROUGH;
}

void add_to_ours(const InFile& file, SeeThrough see_through) {
    Picture added;
    added.name = name_at(file.name_at);
    if (by_name.count(added.name)) return;
    const u32 at = file.at & RAM_MASK, bytes = std::min(file.bytes, RAM_BYTES - at);    // a level somebody made can say any length
    if (!disc_pictures::read(g_ram + at, bytes, added)) plog("thing_pictures: %s cannot be read\n", added.name.c_str());
    mark_see_through(added.colours, see_through);
    by_name[added.name] = count();
    all.push_back(std::move(added));
}

const u32 RECORDS = ra(0x80049964u);                 // the console's list, in the same order as ours

const u32 ROUTINE_FORGET_PICTURES = ra(0x800409E0u);
// (-> its file, its name, how, -> where it must be in the video memory, SeeThrough) -> its number. It changes the colours in the file
const u32 ROUTINE_ADD_PICTURE = ra(0x80040BE4u);

// ---------------------------------------------------------------- the rows of colours
const u32 PLACES_OF_COLOURS = ra(0x8004815Cu);       // where each picture's are in the video memory (palette)
const u32 GAME_PICTURES = ra(0x80049964u);           // named_picture

// The game has just given the picture's rows a place. One that found no room has no place, and shares another picture's
void number_rows(Number number, Number in_game) {
    const Picture& its = all[number];
    if (its.colours_in_row != IN_ROW) return;
    const u32 place = PLACES_OF_COLOURS + (u32)named_picture::palette(GAME_PICTURES + in_game * named_picture::SIZE) * palette::SIZE;
    for (u32 i = 0; i < its.colours.size() / IN_ROW; i++) {
        Row colours;
        std::copy_n(its.colours.begin() + i * IN_ROW, IN_ROW, colours.begin());
        rows.emplace(palette::number(place) + i * NEXT_ROW, colours);
    }
}

} // namespace

void forget_all(CPU* c) {
    constexpr u16 WHITE = 0x7FFF;
    all.clear();
    by_name.clear();
    rows.clear();
    battles++;
    call_game(c, ROUTINE_FORGET_PICTURES);
    Row white;
    white.fill(WHITE);
    add_row(palette::number(PLACES_OF_COLOURS), white);                // for what has just been hit: the game's first one
}

Number add(CPU* c, const InFile& file, SeeThrough see_through, const InVideoMemory& where) {
    constexpr u32 SHARES_PLACE = 2;
    const u32 before = count();
    add_to_ours(file, see_through);
    const Number in_game = (u16)call_game(c, ROUTINE_ADD_PICTURE, {file.at, file.name_at, where.shares_place ? SHARES_PLACE : 0, where.place, (u32)see_through});
    if (count() > before) number_rows(before, in_game);
    return in_game;
}

u32 count() { return (u32)all.size(); }
u32 battle() { return battles; }

const Row& row(u32 number) {
    static const Row NONE = {};
    const auto its = rows.find(number);
    return its == rows.end() ? NONE : its->second;
}
void add_row(u32 number, const Row& colours) { rows[number] = colours; }

const Picture* find(const std::string& name) {
    const auto its = by_name.find(name);
    return its == by_name.end() ? nullptr : &all[its->second];
}

u32 record_of(const std::string& name) {
    const auto its = by_name.find(name);
    return its == by_name.end() ? 0 : RECORDS + its->second * named_picture::SIZE;
}

// "GFX\TREE1.TIM" -> "TREE1"
std::string name_at(u32 address) {
    constexpr size_t LETTERS = 8;
    std::string name;
    for (u32 at = address; mem_read8(at); at++) name += (char)mem_read8(at);
    name.erase(0, name.rfind('\\') + 1);             // the whole of it when it has no folder
    name.erase(std::min({name.find('.'), LETTERS, name.size()}));
    for (char& letter : name)
        if (letter >= 'a' && letter <= 'z') letter = (char)(letter - 'a' + 'A');
    return name;
}

} // namespace thing_pictures
