// battle_maps.cpp - see battle_maps.h
#include "battle_maps.h"
#include "archive.h"
#include "custom_level_routines.h"
#include "custom_levels.h"
#include "made_maps.h"
#include "game/battle/weapons/weapon_set.h"
#include "game/console/psx.h"
#include "game/menus/map_names.h"
#include <algorithm>

namespace {

constexpr u32 OF_DISC = archive::LEVEL_COUNT;        // rows; the port's own maps come after them, then the custom levels
std::vector<u32> s_offered;                          // the custom levels of the list, by their numbers in custom_levels

// Which of the port's own maps a row has, made_maps::NONE: none of them
made_maps::Map made_map(u32 row) {
    return row >= OF_DISC && row < OF_DISC + made_maps::count() ? (made_maps::Map)(row - OF_DISC + 1) : made_maps::NONE;
}

int level_of_row(u32 row) {
    const u32 first = battle_maps::first_custom_row();
    return row >= first && row - first < s_offered.size() ? (int)s_offered[row - first] : custom_levels::NONE;
}

// The number that the game is told for a row
u32 map_of_disc(u32 row) {
    if (const tbmap::Map* const level = battle_maps::custom_level(row)) return (u32)level->base;
    return made_map(row) ? made_maps::MADE_FROM : row;
}

std::string shown(std::string name) {
    for (char& letter : name) if (letter >= 'a' && letter <= 'z') letter = (char)(letter - 'a' + 'A');
    return in_two_lines(std::move(name));
}

}  // namespace

void battle_maps::open() {
    made_maps::make();
    custom_levels::load();
    offer_all();
}

u32 battle_maps::first_custom_row() { return OF_DISC + made_maps::count(); }
int battle_maps::made_from(u32 row) { return made_map(row) ? (int)made_maps::MADE_FROM : NONE; }

const tbmap::Map* battle_maps::custom_level(u32 row) {
    const int which = level_of_row(row);
    return which == custom_levels::NONE ? nullptr : &custom_levels::level((u32)which);
}

int battle_maps::row_of_level_file(u64 hash) {
    for (u32 i = 0; i < s_offered.size(); i++)
        if (custom_levels::level(s_offered[i]).hash == hash) return (int)(first_custom_row() + i);
    return NONE;
}

int battle_maps::row_of_level(const std::string& id) {
    for (u32 i = 0; i < s_offered.size(); i++)
        if (custom_levels::level(s_offered[i]).id == id) return (int)(first_custom_row() + i);
    return NONE;
}

int battle_maps::most_teams() {
    int most = 4;                                    // on the disc's
    for (u32 i = 0; i < custom_levels::count(); i++)
        for (const tbmap::Battle& battle : custom_levels::level(i).battles) most = std::max(most, battle.players);
    return most;
}

// A level may stand in for the map that the port's own are made from: what gives its files back goes first
u32 battle_maps::pick(u32 row, u32 mode, u32 mission) {
    const int level = level_of_row(row);
    if (level == custom_levels::NONE) custom_levels::pick(custom_levels::NONE);
    made_maps::pick(made_map(row));
    if (level != custom_levels::NONE) custom_levels::pick(level, mode, mission);
    return map_of_disc(row);
}

void battle_maps::pick_none() {
    custom_levels::pick(custom_levels::NONE);
    made_maps::pick(made_maps::NONE);
}

bool battle_maps::added_map_picked(std::string& name) {
    name.clear();
    if (const tbmap::Map* const level = custom_levels::picked()) name = shown(level->name);
    else if (const made_maps::Map made = made_maps::picked()) name = shown(made_maps::name(made - 1));
    return !name.empty();
}

// The first eight choices are the worlds', in their order
u32 battle_maps::world_toys(u32 row) {
    static constexpr u8 WORLD_OF[OF_DISC] = {1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 6, 6, 6, 6,
                                             7, 7, 7, 7, 1, 8, 8, 8, 8, 1, 1, 3, 7, 3, 6, 4, 5, 1, 2, 3, 5, 8, 1};
    const u32 map = map_of_disc(row);
    return map < OF_DISC ? WORLD_OF[map] - 1u : 0;
}

u32 battle_maps::toys_of(u32 row, u32 toys) {
    weapon_set_crates_picked(toys == (u32)TOYS_SET);              // they are put over the world's (weapon_set_crates)
    custom_levels::use_own_toys(toys == (u32)TOYS_MAP);
    return toys >= (u32)TOYS_MAP ? world_toys(row) : toys;
}

void battle_maps::offer_all() {
    pick_none();
    custom_levels::use_own_toys(true);
    s_offered.clear();
    for (u32 i = 0; i < custom_levels::count(); i++) s_offered.push_back(i);
}

void battle_maps::offer_for_session(u64 hash, const std::vector<u8>& package) {
    pick_none();
    custom_levels::use_own_toys(true);
    s_offered.clear();
    if (!package.empty() && custom_levels::with_hash(hash) == custom_levels::NONE) custom_levels::add_from_host(hash, package);
    const int level = custom_levels::with_hash(hash);
    if (level == custom_levels::NONE) return;
    s_offered.push_back((u32)level);
    plog("battle maps: the session's custom level is \"%s\", row %u\n", custom_levels::level((u32)level).name.c_str(), first_custom_row());
}

