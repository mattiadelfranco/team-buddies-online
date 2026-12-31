// thing_pictures.cpp - see thing_pictures.h
#include "thing_pictures.h"
#include "game/console/psx.h"
#include "picture_places.h"
#include "team_colour_rows.h"
#include <algorithm>
#include <map>
#include <vector>

namespace thing_pictures {
namespace {

std::vector<Picture> all;
std::map<std::string, Number> by_name;
std::vector<Row> rows;                               // of all of them, by their numbers
PicturePlaces places;
u32 battles = 0;

void mark_see_through(std::vector<u16>& colours, SeeThrough see_through) {
    constexpr u16 SEEN_THROUGH = 0x8000, BLACK = 0;
    if (see_through == SeeThrough::AS_IN_FILE) return;
    for (u16& colour : colours)
        if (see_through == SeeThrough::EVERY_COLOUR || colour != BLACK) colour |= SEEN_THROUGH;
}

void add_rows_of(Picture& its) {
    if (its.colours_in_row != IN_ROW) return;
    std::vector<Row> its_rows(its.colours.size() / IN_ROW);
    for (size_t i = 0; i < its_rows.size(); i++) std::copy_n(its.colours.begin() + (std::ptrdiff_t)(i * IN_ROW), IN_ROW, its_rows[i].begin());
    its.first_row = add_rows(its_rows);
    const std::vector<Row> of_port = team_colour_rows::of_port(its_rows);
    if (of_port.empty()) return;
    its.first_of_port = add_rows(of_port);
}

} // namespace

void forget_all() {
    constexpr u16 WHITE = 0x7FFF;
    all.clear();
    by_name.clear();
    places = {};
    rows.assign(WHITE_ROW + 1, Row{});
    rows[WHITE_ROW].fill(WHITE);
    battles++;
}

Number add(const InFile& file, SeeThrough see_through, const std::optional<disc_pictures::Place>& place) {
    Picture added;
    added.name = file.name;
    if (const Number there = find(added.name)) return there;
    const u32 at = file.at & RAM_MASK, bytes = std::min(file.bytes, RAM_BYTES - at);    // a level somebody made can say any length
    if (!disc_pictures::read(g_ram + at, bytes, added)) plog("thing_pictures: %s cannot be read\n", added.name.c_str());
    added.place = place ? *place : places.place_of(added);
    mark_see_through(added.colours, see_through);
    add_rows_of(added);
    all.push_back(std::move(added));
    return by_name[all.back().name] = count();
}

u32 count() { return (u32)all.size(); }
u32 battle() { return battles; }

u32 add_rows(const std::vector<Row>& added) {
    const u32 first = (u32)rows.size();
    rows.insert(rows.end(), added.begin(), added.end());
    return first;
}

const Row& row(u32 number) {
    static const Row NONE = {};
    return number < rows.size() ? rows[number] : NONE;
}

const Picture& picture(Number number) {
    static const Picture EMPTY;
    return number == NONE || number > all.size() ? EMPTY : all[number - 1];
}

u8 dot(Number number, int across, int down) {
    constexpr u32 SHEET = 256;
    const Picture& its = picture(number);
    if (its.dots.empty()) return 0;
    if (across >= 0 && down >= 0 && (u32)across < its.width && (u32)down < its.height) return its.dots[(u32)down * its.width + (u32)across];
    const auto [its_left, its_top] = its.place;
    const u32 left = its_left / SHEET * SHEET + (its_left + (u32)across) % SHEET, top = its_top / SHEET * SHEET + (its_top + (u32)down) % SHEET;
    const auto is_there = [&](const Picture& other) {
        return !other.dots.empty() && other.colours_in_row == IN_ROW && left >= other.place.left && left - other.place.left < other.width && top >= other.place.top &&
               top - other.place.top < other.height;
    };
    const auto other = std::find_if(all.rbegin(), all.rend(), is_there);    // some of the disc's have the same places: the later one is seen
    return other == all.rend() ? 0 : other->dots[(top - other->place.top) * other->width + left - other->place.left];
}

Number find(const std::string& name) {
    const auto its = by_name.find(name);
    return its == by_name.end() ? NONE : its->second;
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
