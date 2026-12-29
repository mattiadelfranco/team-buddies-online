// level_times.cpp - see level_times.h. The file has a record a map (level_settings and level_row, game_records.h), then three tables that
// all the maps share: the times of power-ups, their toys, the times of crates. A record says how many rows are its own and which is the
// first. The tables are put together anew, map after map, as the disc has them.
#include "level_times.h"
#include <cstring>

namespace level_times {
namespace {

using text_file::Bytes;
using text_file::File;

constexpr size_t RECORDS = 4, RECORD = 128;
constexpr size_t POWERUP_COUNT = 100, FIRST_POWERUP = 104, CRATE_COUNT = 116, FIRST_CRATE = 120;   // of a record
constexpr size_t POWERUP_ROW = 28, TOY = 4, CRATE_ROW = 40;
constexpr uint32_t PLACES_OF_A_POWERUP = 1;

struct TooShort {};
uint32_t number_at(const Bytes& bytes, size_t at) {
    uint32_t number;
    if (at > bytes.size() || bytes.size() - at < sizeof number) throw TooShort();
    memcpy(&number, &bytes[at], sizeof number);
    return number;
}
void put_number(Bytes& bytes, size_t at, size_t number) {
    const uint32_t word = (uint32_t)number;
    memcpy(&bytes[at], &word, sizeof word);
}

struct Settings {
    const Bytes& bytes;
    size_t maps = number_at(bytes, 0) & 0xFFFF;
    size_t counts = RECORDS + maps * RECORD;           // how many rows the first two tables have
    size_t powerups = counts + 8;
    size_t toys = powerups + number_at(bytes, counts) * POWERUP_ROW;
    size_t crate_count = toys + number_at(bytes, counts + 4) * TOY;
    size_t crates = crate_count + 4;

    size_t record(size_t map) const { return RECORDS + map * RECORD; }
    level_text::Times times_of(size_t map) const {
        level_text::Times times;
        for (uint32_t i = 0; i < number_at(bytes, record(map) + CRATE_COUNT); i++) {
            std::array<int, 10>& row = times.crates.emplace_back();
            const size_t at = crates + (number_at(bytes, record(map) + FIRST_CRATE) + i) * CRATE_ROW;
            for (size_t word = 0; word < row.size(); word++) row[word] = (int)number_at(bytes, at + word * 4);
        }
        for (uint32_t i = 0; i < number_at(bytes, record(map) + POWERUP_COUNT); i++) {
            const size_t at = powerups + (number_at(bytes, record(map) + FIRST_POWERUP) + i) * POWERUP_ROW;
            const auto word = [&](size_t which) { return number_at(bytes, at + which * 4); };
            level_text::PowerupTimes& one = times.powerups.emplace_back();
            one = {word(0) != 0, (int)word(1), (int)word(2), (int)word(3), {}};
            for (uint32_t toy = 0; toy < word(6); toy++) one.toys.push_back((int)number_at(bytes, toys + (word(5) + toy) * TOY));
        }
        return times;
    }
};

Bytes put_together(const Settings& settings, const std::map<uint32_t, level_text::Times>& texts) {
    Bytes records(settings.bytes.begin(), settings.bytes.begin() + (std::ptrdiff_t)settings.counts);
    File powerups, toys, crates;
    for (size_t map = 0; map < settings.maps; map++) {
        const auto text = texts.find((uint32_t)map);
        const level_text::Times times = text == texts.end() ? settings.times_of(map) : text->second;
        put_number(records, settings.record(map) + POWERUP_COUNT, times.powerups.size());
        put_number(records, settings.record(map) + FIRST_POWERUP, powerups.bytes.size() / POWERUP_ROW);
        put_number(records, settings.record(map) + CRATE_COUNT, times.crates.size());
        put_number(records, settings.record(map) + FIRST_CRATE, crates.bytes.size() / CRATE_ROW);
        for (const level_text::PowerupTimes& one : times.powerups) {
            const size_t first_toy = toys.bytes.size() / TOY;
            for (const int word : {(int)one.once, one.every, one.from, one.to}) powerups.u32((uint32_t)word);
            for (const size_t word : {(size_t)PLACES_OF_A_POWERUP, first_toy, one.toys.size()}) powerups.u32((uint32_t)word);
            for (const int toy : one.toys) toys.u32((uint32_t)toy);
        }
        for (const std::array<int, 10>& row : times.crates)
            for (const int word : row) crates.u32((uint32_t)word);
    }
    File file = {std::move(records)};
    file.u32((uint32_t)(powerups.bytes.size() / POWERUP_ROW));
    file.u32((uint32_t)(toys.bytes.size() / TOY));
    file.add(powerups.bytes);
    file.add(toys.bytes);
    file.u32((uint32_t)(crates.bytes.size() / CRATE_ROW));
    file.add(crates.bytes);
    return std::move(file.bytes);
}

} // namespace

std::vector<uint8_t> with_times(const std::vector<uint8_t>& settings, const std::map<uint32_t, level_text::Times>& texts) {
    try {
        return put_together(Settings{settings}, texts);
    } catch (const TooShort&) {
        return {};
    }
}

} // namespace level_times
