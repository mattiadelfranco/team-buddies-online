// made_maps.cpp - see made_maps.h
#include "made_maps.h"
#include "archive.h"
#include "disc_files.h"
#include "game/battle/map/level_gen.h"
#include "game/battle/map/map48.inc"
#include "game/battle/map/fourfords.inc"
#include "game/console/psx.h"
#include "shared/tbmap.h"
#include <atomic>
#include <chrono>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace {

constexpr u32 LEVEL_FILE = archive::LEVELS + made_maps::MADE_FROM;   // the Quarry's
const char* const DESIGNS[] = {k_fourfords_design, k_map48_design};

std::vector<std::vector<u8>> s_levels;               // each as long as the Quarry's
u64 s_hash;
std::atomic<made_maps::Map> s_picked;

// The designs count the disc's levels from 213, where the USA disc had them
bool file_of_design(u32 number, std::vector<u8>& bytes) {
    constexpr u32 DESIGNS_LEVELS = 213, HOW_MANY = 48;
    const bool is_level = number >= DESIGNS_LEVELS && number < DESIGNS_LEVELS + HOW_MANY;
    return disc_file(is_level ? number - DESIGNS_LEVELS + archive::LEVELS : number, bytes);
}

std::vector<u8> level_in(const std::string& path, std::string& error) {
    std::ifstream file(path, std::ios::binary);
    std::vector<u8> bytes{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    if (bytes.empty()) error = "cannot read " + path;
    return bytes;
}

std::vector<u8> level_to(const char* design, std::string& error) {
    std::vector<u8> quarry, made;
    if (!disc_file(LEVEL_FILE, quarry)) { error = "the disc has no level to make it from"; return {}; }
    try {
        level_gen(design, quarry, file_of_design, made, error);
    } catch (const std::exception& damaged) {        // the disc's data: no such map then, never an end at the start
        error = std::string("disc data: ") + damaged.what();
    }
    return made;
}

}  // namespace

void made_maps::make() {
    // Test harness: TB_EXTRA_LEVEL is a level's file to have in the place of Four Fords
    const char* const other = getenv("TB_EXTRA_LEVEL");
    const u32 room = disc_file_size(LEVEL_FILE);
    for (const char* design : DESIGNS) {
        const u32 which = count();
        const auto began = std::chrono::steady_clock::now();
        std::string error;
        std::vector<u8> made = which == 0 && other && *other ? level_in(other, error) : level_to(design, error);
        if (error.empty() && (made.empty() || made.size() > room)) error = std::to_string(made.size()) + " bytes, there is room for " + std::to_string(room);
        if (!error.empty()) { plog("made maps: %s is left out: %s\n", name(which).c_str(), error.c_str()); return; }
        s_hash = which ? tbmap::fnv(made.data(), made.size(), s_hash) : tbmap::fnv(made.data(), made.size());
        plog("made maps: %s: %zu bytes, fnv of all so far %016llx, %lld ms\n", name(which).c_str(), made.size(), (unsigned long long)s_hash,
             (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - began).count());
        made.resize(room, 0);
        s_levels.push_back(std::move(made));
    }
}

u32 made_maps::count() { return (u32)s_levels.size(); }
const std::vector<u8>& made_maps::level(u32 which) { return s_levels[which]; }
std::string made_maps::name(u32 which) { return which ? std::string(k_map48_name[0]) + " " + k_map48_name[1] : "Four Fords"; }
u64 made_maps::hash() { return s_hash; }
made_maps::Map made_maps::picked() { return s_picked.load(std::memory_order_relaxed); }

void made_maps::pick(Map map) {
    const Map before = s_picked.exchange(map);
    if (before == map) return;
    if (map == NONE) restore_disc_file(LEVEL_FILE);
    else replace_disc_file(LEVEL_FILE, s_levels[map - 1]);
    plog("made maps: %s is%s the next battle's\n", name((map ? map : before) - 1).c_str(), map ? "" : " no longer");
}
