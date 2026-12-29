// level_settings.cpp - see level_settings.h. The entry is a "BIND", files put together (level_pictures.cpp), and the settings are the first:
// how many maps, a record for each, then three tables that they share: the times of power-ups, their toys, the times of crates.
// A record says how many rows of a table are its own, and which is the first.
#include "level_settings.h"
#include "bytes.h"
#include "disc_image.h"
#include "game_data.h"
#include <algorithm>
#include <cstring>

namespace converter {
namespace {

constexpr size_t FIRST_FILE_BEGINS = 8 + 32, FIRST_FILE_BYTES = 8 + 36;   // in the row of the first file
constexpr size_t RECORDS = 4, RECORD = 128, POWERUPS = 100, CRATES = 116;   // of a record: how many, and then which is the first
constexpr size_t POWERUP_ROW = 28, TOY = 4, CRATE_ROW = 40;
constexpr size_t FIRST_TOY = 20, TOY_COUNT = 24;       // of a power-up's row

class Settings {
public:
    Settings(std::vector<uint8_t>& entry, size_t begins, size_t bytes) : entry_(entry), begins_(begins), ends_(begins + bytes) {}

    uint32_t number(size_t at) const { return number_at(entry_, place(at, 4)); }
    void clear(size_t at, size_t bytes) {
        const auto first = entry_.begin() + (std::ptrdiff_t)place(at, bytes);
        std::fill(first, first + (std::ptrdiff_t)bytes, (uint8_t)0);
    }

private:
    size_t place(size_t at, size_t bytes) const {
        if (at > ends_ - begins_ || bytes > ends_ - begins_ - at) throw DiscError("the settings of the maps are not all there");
        return begins_ + at;
    }
    std::vector<uint8_t>& entry_;
    size_t begins_, ends_;
};

} // namespace

std::vector<uint8_t> settings_without_times(std::vector<uint8_t> entry) {
    if (entry.size() < FIRST_FILE_BYTES + 4 || memcmp(entry.data(), "BIND", 4) != 0) throw DiscError("the settings of the maps are not as they have to be");
    const size_t begins = number_at(entry, FIRST_FILE_BEGINS), bytes = number_at(entry, FIRST_FILE_BYTES);
    if (begins > entry.size() || bytes > entry.size() - begins) throw DiscError("the settings of the maps are not all there");
    Settings settings(entry, begins, bytes);

    const uint32_t maps = settings.number(0) & 0xFFFF;
    const size_t counts = RECORDS + maps * RECORD, powerups = counts + 8;
    const size_t toys = powerups + settings.number(counts) * POWERUP_ROW, crates = toys + settings.number(counts + 4) * TOY + 4;
    for (uint32_t map = 0; map < maps; map++) {
        if (!game_data::is_laid_out_by_text(map)) continue;
        const size_t record = RECORDS + map * RECORD;
        const size_t first_powerup = powerups + settings.number(record + POWERUPS + 4) * POWERUP_ROW;
        for (uint32_t i = 0; i < settings.number(record + POWERUPS); i++) {
            const size_t row = first_powerup + i * POWERUP_ROW;
            settings.clear(toys + settings.number(row + FIRST_TOY) * TOY, settings.number(row + TOY_COUNT) * TOY);
            settings.clear(row, POWERUP_ROW);
        }
        settings.clear(crates + settings.number(record + CRATES + 4) * CRATE_ROW, settings.number(record + CRATES) * CRATE_ROW);
    }
    return entry;
}

} // namespace converter
