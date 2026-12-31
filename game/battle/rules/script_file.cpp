// script_file.cpp - see script_file.h
#include "script_file.h"
#include "game/data/archive.h"
#include "game/data/disc_files.h"

namespace {
const size_t COUNTS = 0x28;                  // u16 how many records, u16 how many start actions
const size_t START_ACTIONS = 0x38;           // a word each, and the records after them
const size_t RULE_HEAD = 0x1C;
enum RecordKind : u32 { RULE = 1, SENSOR = 3 };
}  // namespace

ScriptFile ScriptFile::of_mission(u32 mission) {
    const u32 file = archive::MISSIONS + mission;
    return ScriptFile(disc_file_size(file) ? game_file(file) : std::vector<u8>());
}

u32 ScriptFile::byte(size_t at) const { return at < bytes_.size() ? bytes_[at] : 0; }

u32 ScriptFile::word(size_t at) const {
    if (!has(at, 4)) return 0;
    return bytes_[at] | bytes_[at + 1] << 8 | bytes_[at + 2] << 16 | (u32)bytes_[at + 3] << 24;
}

u32 ScriptFile::short_count(size_t at) const {
    const u32 count = byte(at);
    return count == 0xFFu ? 0 : count;
}

u32 ScriptFile::long_count(size_t at) const {
    const u32 count = word(at);
    return count == 0xFFFFFFFFu ? 0 : count;
}

ScriptFile::List ScriptFile::units_anywhere(size_t record) const {
    const size_t after_crate_zones = record + RULE_HEAD + 8 * short_count(record + 8);
    return {after_crate_zones, short_count(record + 11)};
}

ScriptFile::List ScriptFile::units_at_place(size_t record) const {
    const List before = units_anywhere(record);
    return {before.at + 8 * before.count, short_count(record + 10)};
}

ScriptFile::List ScriptFile::crates(size_t record) const {
    const List before = units_at_place(record);
    const u32 conditions = short_count(record + 12), objects = short_count(record + 13), vehicles = short_count(record + 14);
    return {before.at + 16 * before.count + 4 * conditions + 8 * (objects + vehicles), short_count(record + 15)};
}

ScriptFile::List ScriptFile::vehicles_brought(size_t record) const {
    const List before = crates(record);
    const u32 animations = short_count(record + 16), rules = short_count(record + 17), strengths = short_count(record + 18);
    const u32 unknown = short_count(record + 19);
    return {before.at + 16 * (size_t)before.count + 4 * (animations + rules + unknown) + 8 * strengths, long_count(record + 0x18)};
}

u64 ScriptFile::record_size(size_t record) const {
    const auto few = [&](size_t offset) -> u64 { return short_count(record + offset); };
    const auto many = [&](size_t offset) -> u64 { return long_count(record + offset); };
    switch (word(record)) {
    case RULE: {
        const List last = vehicles_brought(record);
        return last.at - record + 16 * (u64)last.count;
    }
    case SENSOR: return 48 + 8 * (many(0x10) + many(0x14) + many(0x24)) + 16 * many(0x18) + 4 * many(0x2C);
    case 2: case 9: return 16;
    case 4: case 11: return 20;
    case 5: case 6: case 13: case 14: case 15: return 16 + 4 * (few(4) + few(5) + few(6) + many(0xC));   // endings
    case 7: return 8 + 16 * many(4);
    case 8: return 28 + 4 * (many(4) + many(8));
    case 10: return 36;
    case 12: return 12 + 8 * (u64)(word(record + 4) >> 16) + 4 * many(8);
    default: return 0;
    }
}

bool ScriptFile::each_rule(const std::function<void(size_t record)>& rule) const {
    if (bytes_.size() < START_ACTIONS) return false;
    const u32 records = word(COUNTS) & 0xFFFFu, start_actions = word(COUNTS) >> 16;
    size_t record = START_ACTIONS + 4 * (size_t)start_actions;
    for (u32 i = 0; i < records; i++) {
        const u64 size = has(record, 4) ? record_size(record) : 0;
        if (!size || size > bytes_.size() - record) return false;
        if (word(record) == RULE) rule(record);
        record += (size_t)size;
    }
    return true;
}
