// level_files.cpp - see level_files.h
#include "level_files.h"
#include "archive.h"
#include "bundles.h"
#include "custom_level_routines.h"
#include "game/console/psx.h"
#include <cstring>

namespace {

// ---------------------------------------------------------------- the crates
// What each choice of toys builds is a file of the tables, <name>_BT_<name>.BIN: how many piles, then for each the toy of its
// red crates and of its blue ones. Whatever is chosen, it is the level's.
std::vector<u8> recipe_of(const tbmap::Map& map) {
    constexpr u32 PILES = 6;           // a level with big pads has six more, which big_pad.cpp reads
    std::vector<u16> numbers = {PILES, 0};
    for (u32 pile = 0; pile < PILES; pile++) {
        numbers.push_back((u16)map.crates[pile].first);
        numbers.push_back((u16)map.crates[pile].second);
    }
    std::vector<u8> bytes(numbers.size() * sizeof(u16));
    memcpy(bytes.data(), numbers.data(), bytes.size());
    return bytes;
}

std::vector<u8> tables_with_crates(const tbmap::Map& map) {
    Bundle tables;
    if (map.crates.empty() || !disc_bundle(archive::TABLES, "TOYS.BIN", tables)) return {};
    for (auto& table : tables) if (table.first.find("_BT_") != std::string::npos) table.second = recipe_of(map);
    return tbmap::make_bind(tables);
}

// ---------------------------------------------------------------- the units
void add_unit_numbers(CustomLevel& level) {
    const u32 number = archive::UNIT_NUMBERS + (u32)level.map.base;
    Bundle files;
    if (level.map.units.empty() || !disc_bundle(number, "STCOMMANDO.BIN", files)) return;
    size_t used = 0;
    for (auto& file : files)
        for (const auto& own : level.map.units)
            if (file.first == own.first) { file.second = own.second; used++; }
    if (used < level.map.units.size())
        plog("custom levels: %s: %zu of units/ are not files of the game's\n", level.map.name.c_str(), level.map.units.size() - used);
    level.files.push_back({number, tbmap::make_bind(files)});
}

// ---------------------------------------------------------------- the settings of the maps
// LEVELS.BIN: how many maps (16 bits), a row of 128 bytes for each from byte 4, then how many timers and how many toys, the
// timers, their toys, a word, and the rows of the crate zones to the end. A map's row says how many timers and zones are its
// own and which is the first. A number past a table's end reaches what is behind it, so a level's own rows go to the end of
// the file, as the level editor writes them (tb_pld.py, editor_server.py).
class MapSettings {
public:
    explicit MapSettings(std::vector<u8> bytes) : bytes_(std::move(bytes)) {}

    bool reads_as_such(u32 map) const {
        constexpr u32 MOST = 4096;
        return bytes_.size() >= ROWS && bytes_.size() >= counts() + 12 && map < maps() && word(counts()) <= MOST && word(counts() + 4) <= MOST &&
               zones() <= bytes_.size();
    }

    // The two below are false when there is no room for them where the battle has the settings (LEVELS_COPY)
    bool give_zones(u32 map, const std::vector<std::array<s32, 10>>& own) {
        const size_t first = place_behind(zones(), ZONE), at = zones() + first * ZONE;
        if (own.size() > 255 || at + own.size() * ZONE > LEVELS_COPY_BYTES) return false;
        bytes_.resize(at + own.size() * ZONE);
        for (size_t i = 0; i < own.size(); i++) memcpy(&bytes_[at + i * ZONE], own[i].data(), ZONE);
        set_word(row(map) + ROW_ZONES, (u32)own.size());
        set_word(row(map) + ROW_FIRST_ZONE, own.empty() ? 0 : (u32)first);
        return true;
    }

    bool give_timers(u32 map, const std::vector<tbmap::Map::Powerup>& own) {
        size_t first = 0;
        if (!own.empty()) {
            first = place_behind(timers(), TIMER);
            const size_t at = timers() + first * TIMER;
            size_t toy_at = at + own.size() * TIMER, ends = toy_at;
            for (const auto& timer : own) ends += timer.items.size() * 4;
            if (ends > LEVELS_COPY_BYTES) return false;
            bytes_.resize(ends);
            for (size_t i = 0; i < own.size(); i++) {
                const auto& timer = own[i];
                const u32 toy = (u32)((toy_at - toys()) / 4);
                const u32 words[TIMER / 4] = {timer.once, timer.every, timer.start, timer.end, 1, toy, (u32)timer.items.size()};
                memcpy(&bytes_[at + i * TIMER], words, TIMER);
                for (const u32 item : timer.items) { set_word(toy_at, item); toy_at += 4; }
            }
        }
        set_word(row(map) + ROW_TIMERS, (u32)own.size());
        set_word(row(map) + ROW_FIRST_TIMER, (u32)first);
        return true;
    }

    std::vector<u8> bytes() && { return std::move(bytes_); }

private:
    static constexpr size_t ROWS = 4, ROW = 128, TIMER = 28, ZONE = 40;
    static constexpr size_t ROW_TIMERS = 100, ROW_FIRST_TIMER = 104, ROW_ZONES = 116, ROW_FIRST_ZONE = 120;
    std::vector<u8> bytes_;

    u32 word(size_t at) const { u32 value; memcpy(&value, &bytes_[at], 4); return value; }
    void set_word(size_t at, u32 value) { memcpy(&bytes_[at], &value, 4); }
    u32 maps() const { return word(0) & 0xFFFF; }
    size_t row(u32 map) const { return ROWS + map * ROW; }
    size_t counts() const { return row(maps()); }
    size_t timers() const { return counts() + 8; }
    size_t toys() const { return timers() + word(counts()) * TIMER; }
    size_t zones() const { return toys() + word(counts() + 4) * 4 + 4; }
    // the first place of a table with items this big that is past the end of the file
    size_t place_behind(size_t table, size_t item) const { return (bytes_.size() - table + item - 1) / item; }
};

std::vector<u8> settings_with_zones_and_timers(const tbmap::Map& map) {
    if (!map.has_zones && !map.has_powerups) return {};
    const u32 base = (u32)map.base;
    Bundle files;
    if (disc_bundle(archive::MAP_SETTINGS, "LEVELS.BIN", files)) {
        MapSettings settings(std::move(files[0].second));
        if (settings.reads_as_such(base) && (!map.has_zones || settings.give_zones(base, map.zones)) &&
            (!map.has_powerups || settings.give_timers(base, map.powerups)))
            return std::move(settings).bytes();
    }
    plog("custom levels: %s: its crate zones and power-ups are left out: there is no room, or the disc's are not as expected\n", map.name.c_str());
    return {};
}

}  // namespace

CustomLevel level_from_package(tbmap::Map&& map) {
    CustomLevel level;
    level.map = std::move(map);
    level.files.push_back({archive::LEVELS + (u32)level.map.base, level.map.level});
    add_unit_numbers(level);
    level.tables = tables_with_crates(level.map);
    level.settings = settings_with_zones_and_timers(level.map);
    for (const auto& [mode, script] : level.map.rules) {
        level.rules.push_back({mode, script});
        tbmap::split_script(level.rules.back().script);   // the lists longer than the game has room for
    }
    return level;
}
