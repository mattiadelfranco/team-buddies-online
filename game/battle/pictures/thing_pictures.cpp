// thing_pictures.cpp - see thing_pictures.h
#include "thing_pictures.h"
#include "game/console/psx.h"
#include "game/recompiled/game_call.h"
#include "game/recompiled/region.h"
#include <algorithm>
#include <map>
#include <vector>

namespace thing_pictures {
namespace {

std::vector<Picture> all;
std::map<std::string, Number> by_name;

// "GFX\TREE1.TIM" -> "TREE1"
std::string name_of(u32 name_at) {
    constexpr size_t LETTERS = 8;
    std::string name;
    for (u32 at = name_at; mem_read8(at); at++) name += (char)mem_read8(at);
    name.erase(0, name.rfind('\\') + 1);             // the whole of it when it has no folder
    name.erase(std::min({name.find('.'), LETTERS, name.size()}));
    for (char& letter : name)
        if (letter >= 'a' && letter <= 'z') letter = (char)(letter - 'a' + 'A');
    return name;
}

void mark_see_through(std::vector<u16>& colours, SeeThrough see_through) {
    constexpr u16 SEEN_THROUGH = 0x8000, BLACK = 0;
    if (see_through == SeeThrough::AS_IN_FILE) return;
    for (u16& colour : colours)
        if (see_through == SeeThrough::EVERY_COLOUR || colour != BLACK) colour |= SEEN_THROUGH;
}

void add_to_ours(const InFile& file, SeeThrough see_through) {
    Picture added;
    added.name = name_of(file.name_at);
    if (by_name.count(added.name)) return;
    const u32 at = file.at & RAM_MASK, bytes = std::min(file.bytes, RAM_BYTES - at);    // a level somebody made can say any length
    if (!disc_pictures::read(g_ram + at, bytes, added)) plog("thing_pictures: %s cannot be read\n", added.name.c_str());
    mark_see_through(added.colours, see_through);
    by_name[added.name] = count();
    all.push_back(std::move(added));
}

const u32 ROUTINE_FORGET_PICTURES = ra(0x800409E0u);
// (-> its file, its name, how, -> where it must be in the video memory, SeeThrough) -> its number. It changes the colours in the file
const u32 ROUTINE_ADD_PICTURE = ra(0x80040BE4u);

} // namespace

void forget_all(CPU* c) {
    all.clear();
    by_name.clear();
    call_game(c, ROUTINE_FORGET_PICTURES);
}

Number add(CPU* c, const InFile& file, SeeThrough see_through, const InVideoMemory& where) {
    constexpr u32 SHARES_PLACE = 2;
    add_to_ours(file, see_through);
    return (u16)call_game(c, ROUTINE_ADD_PICTURE, {file.at, file.name_at, where.shares_place ? SHARES_PLACE : 0, where.place, (u32)see_through});
}

u32 count() { return (u32)all.size(); }

const Picture* find(const std::string& name) {
    const auto its = by_name.find(name);
    return its == by_name.end() ? nullptr : &all[its->second];
}

} // namespace thing_pictures
