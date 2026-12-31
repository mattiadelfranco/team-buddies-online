// custom_levels.cpp - see custom_levels.h
#include "custom_levels.h"
#include "archive.h"
#include "custom_level_routines.h"
#include "disc_files.h"
#include "maps_folder.h"
#include "game/battle/crates/crate_routines.h"
#include "game/battle/weapons/weapon_set.h"
#include "game/console/psx.h"
#include "game/hd/models/hd_scene.h"
#include "game/renderer/texpack.h"
#include "shared/files.h"
#include <algorithm>
#include <atomic>
#include <deque>

namespace {

std::deque<CustomLevel> s_levels;                    // one that comes from a host leaves the others where they are
std::atomic<int> s_picked{custom_levels::NONE};      // other threads ask too
bool s_own_toys = true;
u32 s_script;                                        // the mission's file that its rules stand in for, 0: none

CustomLevel* picked_level() {
    const int which = s_picked.load(std::memory_order_relaxed);
    return which == custom_levels::NONE ? nullptr : &s_levels[(size_t)which];
}

// ---------------------------------------------------------------- what the game gets
void serve_tables(const CustomLevel& level) {
    if (level.tables.empty()) return;
    if (s_own_toys) replace_disc_file(archive::TABLES, level.tables);
    else restore_disc_file(archive::TABLES);
}

void serve_rules(const CustomLevel& level, u32 mode, u32 mission) {
    if (s_script) restore_disc_file(s_script);
    s_script = 0;
    for (const CustomLevel::Rules& rules : level.rules) {
        if (rules.mode != mode) continue;
        s_script = archive::MISSIONS + mission;
        replace_disc_file(s_script, rules.script);
    }
}

void serve(const CustomLevel& level) {
    for (const CustomLevel::File& file : level.files) replace_disc_file(file.number, file.bytes);
    serve_tables(level);
    texpack::set_level(level.map.textures, level.map.blended);
    weapon_set_level(level.map.weapons, level.map.name);
    hd_scene_level(level.map.hd, level.map.name);
}

void take_back(const CustomLevel& level) {
    for (const CustomLevel::File& file : level.files) restore_disc_file(file.number);
    if (!level.tables.empty()) restore_disc_file(archive::TABLES);
    if (s_script) restore_disc_file(s_script);
    s_script = 0;
    texpack::set_level({}, {});
    weapon_set_level({}, "");
    hd_scene_level({}, "");
}

// ---------------------------------------------------------------- the packages
bool read_package(const std::string& path, const std::vector<u8>& bytes, tbmap::Map& map, std::string& error) {
    if (!bytes.empty()) return tbmap::parse(bytes, path, map, error);
    error = "it can't be read, or it is bigger than " + std::to_string(tbmap::MAX_PACKAGE_BYTES >> 20) + " MB";
    return false;
}

void add(tbmap::Map&& map) {
    s_levels.push_back(level_from_package(std::move(map)));
    const tbmap::Map& added = s_levels.back().map;
    plog("custom levels: \"%s\" %s by %s, from %s: %zu bytes, %zu texture pictures, in the place of map %d\n", added.name.c_str(), added.version.c_str(),
         added.author.c_str(), added.file.c_str(), added.level.size(), added.textures.size(), added.base);
}

}  // namespace

void custom_levels::load() {
    for (const std::string& path : maps_folder::packages()) {
        const std::vector<u8> bytes = maps_folder::read(path);
        tbmap::Map map;
        std::string error;
        if (!read_package(path, bytes, map, error)) { plog("custom levels: %s is left out: %s\n", path.c_str(), error.c_str()); continue; }
        const int same = with_id(map.id);
        if (same == NONE) { add(std::move(map)); continue; }
        // A host's copy would be left out at every start, so it goes: the host sends it again if it is needed
        const bool copy = maps_folder::is_copy(path, bytes);
        if (copy) file_delete(path);
        plog("custom levels: %s is %s: it has the id of %s\n", path.c_str(), copy ? "removed" : "left out", level((u32)same).file.c_str());
    }
}

u32 custom_levels::count() { return (u32)s_levels.size(); }
const tbmap::Map& custom_levels::level(u32 which) { return s_levels[which].map; }

int custom_levels::with_id(const std::string& id) {
    for (u32 i = 0; i < count(); i++) if (level(i).id == id) return (int)i;
    return NONE;
}

int custom_levels::with_hash(u64 hash) {
    for (u32 i = 0; i < count(); i++) if (level(i).hash == hash) return (int)i;
    return NONE;
}

std::vector<u8> custom_levels::package(u32 which) {
    std::vector<u8> bytes = maps_folder::read(level(which).file);
    if (tbmap::fnv(bytes.data(), bytes.size()) != level(which).hash) bytes.clear();
    return bytes;
}

bool custom_levels::add_from_host(u64 hash, const std::vector<u8>& package) {
    tbmap::Map map;
    std::string error;
    if (!tbmap::parse(package, "(from the host)", map, error)) {
        plog("custom levels: the host's can't be used here: %s\n", error.c_str());
        return false;
    }
    map.file = maps_folder::path_of_copy(map.id, hash);
    if (maps_folder::keep_copy(map.file, package)) {
        std::vector<std::string> in_use;             // still read (package); an older copy of the level goes at the next start
        for (const CustomLevel& level : s_levels) in_use.push_back(level.map.file);
        maps_folder::remove_other_copies(map.id, map.file, in_use);
    } else plog("custom levels: the host's can't be kept as %s: it is there for this session alone\n", map.file.c_str());
    add(std::move(map));
    return true;
}

void custom_levels::pick(int which, u32 mode, u32 mission) {
    const CustomLevel* const before = picked_level();
    const bool other = which != s_picked.exchange(which);
    if (before && other) {
        take_back(*before);
        plog("custom levels: %s is no longer the next battle's\n", before->map.name.c_str());
    }
    const CustomLevel* const now = picked_level();
    if (!now) return;
    if (other) {
        serve(*now);
        plog("custom levels: %s is the next battle's (%s, in the place of map %d)\n", now->map.name.c_str(), now->map.file.c_str(), now->map.base);
    }
    serve_rules(*now, mode, mission);
}

void custom_levels::use_own_toys(bool own) {
    if (own == s_own_toys) return;
    s_own_toys = own;
    if (const CustomLevel* const level = picked_level()) serve_tables(*level);
}

const tbmap::Map* custom_levels::picked() {
    const CustomLevel* const level = picked_level();
    return level ? &level->map : nullptr;
}

// ---------------------------------------------------------------- the battle asks (custom_level_routines.h)
bool pack_on() { return custom_levels::picked() != nullptr; }

bool pack_fixed_starts() {
    const tbmap::Map* const level = custom_levels::picked();
    return level && level->fixed_starts;
}

u32 zones_levels(u32 map, u32 settings) {
    zones_own(false);
    const CustomLevel* const level = picked_level();
    if (!level || level->settings.empty() || map != (u32)level->map.base) return settings;
    std::copy(level->settings.begin(), level->settings.end(), g_ram + (LEVELS_COPY & RAM_MASK));
    zones_own(level->map.has_zones);
    plog("custom levels: %s: %zu crate zones and %zu timed power-ups of its own\n", level->map.name.c_str(), level->map.zones.size(), level->map.powerups.size());
    return LEVELS_COPY;
}
