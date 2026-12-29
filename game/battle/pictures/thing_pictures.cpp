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
std::map<u32, Number> by_game;                       // by the number the game has for it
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
    all.push_back(std::move(added));
    by_name[all.back().name] = count();
}

const u32 ROUTINE_FORGET_PICTURES = ra(0x800409E0u);
// (-> its file, its name, how, -> where it must be in the video memory, SeeThrough) -> its number. It changes the colours in the file
const u32 ROUTINE_ADD_PICTURE = ra(0x80040BE4u);

// ---------------------------------------------------------------- where the game has put it
const u32 PLACES_OF_COLOURS = ra(0x8004815Cu);       // where each picture's are in the video memory (palette)
const u32 GAME_PICTURES = ra(0x80049964u);           // named_picture

void place_on_sheets(Picture& its, u32 record) {
    constexpr u32 DOTS_IN_WORD = 4;                  // of a picture with sixteen colours
    its.left = (u32)named_picture::x(record) * DOTS_IN_WORD;
    its.top = (u32)named_picture::y(record);
    its.page = named_picture::page(record);
}

// The game has just given the picture's rows a place. One that found no room has no place, and shares another picture's
void number_rows(Picture& its, u32 record) {
    if (its.colours_in_row != IN_ROW) return;
    its.first_row = palette::number(PLACES_OF_COLOURS + (u32)named_picture::palette(record) * palette::SIZE);
    for (u32 i = 0; i < its.colours.size() / IN_ROW; i++) {
        Row colours;
        std::copy_n(its.colours.begin() + i * IN_ROW, IN_ROW, colours.begin());
        rows.emplace(its.first_row + i * NEXT_ROW, colours);
    }
}

} // namespace

void forget_all(CPU* c) {
    constexpr u16 WHITE = 0x7FFF;
    all.clear();
    by_name.clear();
    by_game.clear();
    rows.clear();
    battles++;
    call_game(c, ROUTINE_FORGET_PICTURES);
    Row white;
    white.fill(WHITE);
    add_row(palette::number(PLACES_OF_COLOURS), white);                // for what has just been hit: the game's first one
}

u32 add(CPU* c, const InFile& file, SeeThrough see_through, const InVideoMemory& where) {
    constexpr u32 SHARES_PLACE = 2;
    const u32 before = count();
    add_to_ours(file, see_through);
    const u32 in_game = (u16)call_game(c, ROUTINE_ADD_PICTURE, {file.at, file.name_at, where.shares_place ? SHARES_PLACE : 0, where.place, (u32)see_through});
    if (count() > before) {
        const u32 record = GAME_PICTURES + in_game * named_picture::SIZE;
        by_game.emplace(in_game, count());
        all.back().record = record;
        place_on_sheets(all.back(), record);
        number_rows(all.back(), record);
    }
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

Number number_of(u32 in_game) {
    const auto its = in_game ? by_game.find((in_game - GAME_PICTURES) / named_picture::SIZE) : by_game.end();
    return its == by_game.end() ? NONE : its->second;
}

const Picture& picture(Number number) {
    static const Picture EMPTY;
    return number == NONE || number > all.size() ? EMPTY : all[number - 1];
}

u8 dot(Number number, int across, int down) {
    constexpr u32 SHEET = 256;
    const Picture& its = picture(number);
    if (across >= 0 && down >= 0 && (u32)across < its.width && (u32)down < its.height) return its.dots[(u32)down * its.width + (u32)across];
    const u32 left = its.left / SHEET * SHEET + (its.left + (u32)across) % SHEET, top = its.top / SHEET * SHEET + (its.top + (u32)down) % SHEET;
    const auto is_there = [&](const Picture& other) {
        return other.colours_in_row == IN_ROW && left >= other.left && left - other.left < other.width && top >= other.top && top - other.top < other.height;
    };
    const auto other = std::find_if(all.rbegin(), all.rend(), is_there);    // some of the disc's have the same places: the later one is seen
    return other == all.rend() ? 0 : other->dots[(top - other->top) * other->width + left - other->left];
}

Number find(const std::string& name) {
    const auto its = by_name.find(name);
    return its == by_name.end() ? NONE : its->second;
}

u32 record_of(const std::string& name) { return picture(find(name)).record; }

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
